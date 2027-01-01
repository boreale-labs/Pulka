// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/download_job.hpp"

#include <algorithm>
#include <aurore.hpp>
#include <chrono>
#include <cstdio>
#include <format>
#include <mutex>
#include <optional>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include "action/give_flow.hpp"
#include "core/local_time.h"
#include "core/net_link.h"
#include "core/platform.h"
#include "core/sim_env.h"
#include "core/sysinfo.h"
#include "download/recovery.hpp"
#include "install/console_core.hpp"
#include "install/prefix_source.hpp"
#include "lantern_app/without_server.hpp"
#include "install/unpack.hpp"
#include "lantern_app/convert_place.hpp"
#include "lantern_app/nup_place.hpp"
#include "lantern_app/package.hpp"
#include "library/titles.hpp"
#include "util/paths.hpp"
#include "lantern_app/range_source.hpp"
#include "lantern_kit/platform.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/crypto_backend.hpp"
#include "util/klog.hpp"

namespace download_job
{
bool gave_wrong(const std::string& why, uint64_t before)
{
    return why == install::Source::WRONG_BYTES || (!before && download::cause_of(why) == download::Cause::Corrupt);
}

uint64_t file_size(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 ? (uint64_t)st.st_size : 0;
}

int connections_here()
{
    constexpr int APPLET_CONNECTIONS = 2;
    SysInfo       info;
    sysinfo_get(&info);
    return info.applet_mode ? std::min(config::get().connections, APPLET_CONNECTIONS) : config::get().connections;
}

uint64_t piece_here(int connections)
{
    uint64_t   used = 0, total = 0;
    const bool known = platform_memory(&used, &total);   // not on the desktop: plenty there
    const uint64_t piece = known ? lantern_app::piece_for(used, total, connections) : lantern_app::RangeSource::PIECE;
    klog::info("download", "{} connection(s) of {} KiB at most; {} of {} MiB of memory in use", connections, piece >> 10, used >> 20, total >> 20);
    return piece;
}

namespace
{
// A package's source whose transfer, cut short (the network, a busy
// server), pauses the install instead of failing it: its journal kept, it
// is tried again from there. On the worker thread.
class CutSource : public install::Source
{
  public:
    CutSource(install::Source& src, Control& ctl, std::string* why) : inner(src), control(ctl), reason(why) {}
    uint64_t      size() const override { return inner.size(); }
    install::Done read(uint64_t offset, uint8_t* out, size_t n) override { return watch(inner.read(offset, out, n)); }
    install::Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        return watch(inner.stream(offset, length, sink));
    }
    bool again(uint64_t offset, uint64_t length, bool blame) override { return inner.again(offset, length, blame); }
    void compared(bool same) override { inner.compared(same); }

  private:
    install::Done watch(install::Done done)
    {
        if (done || control.stop) return done;
        const download::Cause c = download::cause_of(done.error());
        klog::debug("download", "package read failed ({}): {}", download::cause_name(c), done.error());
        if (download::no_answer(c) || c == download::Cause::Maintenance || c == download::Cause::Queued || c == download::Cause::Terms) {
            if (c == download::Cause::Queued) klog::info("download", "the server has this console wait for its turn: the job stops where it stands");
            else if (c == download::Cause::Maintenance) klog::info("download", "the server is in maintenance: the job stops where it stands");
            else if (c == download::Cause::Terms) klog::info("download", "the server waits for an agreement: the job stops where it stands");
            else klog::warn("download", "transfer cut, job paused to be tried again");
            *reason = done.error();
            control.cut = true;
            control.pause = true;
        }
        return done;
    }
    install::Source& inner;
    Control&         control;
    std::string*     reason;
};

// The CPU's boost of an install, let go while it waits for the end of a maintenance, which may last hours. Any thread.
class Boost
{
  public:
    explicit Boost(bool wanted) : on(wanted) { this->set(true); }
    void set(bool run)
    {
        const std::lock_guard hold(lock);
        if (run && !guard) guard.emplace(on);
        else if (!run) guard.reset();
    }

  private:
    const bool                           on;
    std::mutex                           lock;
    std::optional<aurore::CpuBoostGuard> guard;
};

// The console's link while a download runs, asked of it every few seconds at
// most: a call to the system each time. On the worker thread.
class LinkWatch
{
  public:
    void look()
    {
        const auto now = std::chrono::steady_clock::now();
        if (looked && now - last < std::chrono::seconds(5)) return;
        CoreNetLink link;
        core_net_link_read(&link);
        if (!link.known && (!looked || before.known))
            klog::warn("download", "the console does not say how it is connected (0x{:08X})", (unsigned)link.rc);
        else if (link.known && (!looked || !before.known || before.wired != link.wired))
            klog::info("download", "connected by {}{}", link.wired ? "cable" : "Wi-Fi, bars: ", link.wired ? "" : std::to_string(link.bars));
        else if (link.known && before.bars != link.bars)
            klog::debug("download", "Wi-Fi bars: {} -> {}", before.bars, link.bars);
        if (link.known) seen.saw(link.wired ? download::Link::Wired : download::Link::Wifi, link.bars);
        looked = true;
        last = now;
        before = link;
    }
    download::LinkSeen seen;

  private:
    bool                                  looked = false;
    std::chrono::steady_clock::time_point last;
    CoreNetLink                           before{};
};

// The simulators' downloads are small and none is slow: PULKA_SIM_SPENT gives
// what a console could have measured ("MB,answer,arriving,processing,writing",
// seconds but the first), and PULKA_SIM_PACE what the server said of its bytes,
// as in Lantern-Pace. Never set on the console.
download::TimeSpent simulated(download::TimeSpent spent)
{
    const char* text = sim_env("PULKA_SIM_SPENT");
    double      mb = 0;
    download::TimeSpent out;
    if (!text || std::sscanf(text, "%lf,%lf,%lf,%lf,%lf", &mb, &out.answer, &out.arriving, &out.processing, &out.writing) != 5) return spent;
    out.bytes = (uint64_t)(std::max(0.0, mb) * 1e6);
    if (const char* word = sim_env("PULKA_SIM_PACE"))
        if (const auto pace = lantern::read_pace(word))
            (pace->word == lantern::PaceWord::limited ? out.limited : pace->word == lantern::PaceWord::busy ? out.busy : out.cold) = out.network();
    return out;
}

download::Said said_of(const lantern_app::RangeStats& net)
{
    std::optional<lantern::Pace> pace = net.said;
    if (const char* word = sim_env("PULKA_SIM_PACE")) pace = lantern::read_pace(word);
    download::Said out;
    if (!pace || pace->word != lantern::PaceWord::limited) return out;
    out.limited = true;
    if (pace->on) out.on = *pace->on == lantern::PaceOn::account ? download::Said::On::Account : download::Said::On::Console;
    if (!pace->ends_in) return out;
    const auto ago = net.said ? std::chrono::system_clock::now() - net.said_at : std::chrono::system_clock::duration::zero();
    u64        now = 0;
    time_local_now(&now, nullptr);
    out.ends = (int64_t)now - std::chrono::duration_cast<std::chrono::seconds>(ago).count() + *pace->ends_in;
    return out;
}
}   // namespace

// On the worker thread.
Outcome run(const download::Job& job, const lantern_kit::Server& server, const std::vector<download::Job>& snapshot,
            const std::shared_ptr<Control>& ctl, const std::string& fetched, const Hooks& hooks)
{
    using namespace install;
    Outcome o;
    const auto t_start = std::chrono::steady_clock::now();
    klog::debug("download", "run: {} byte(s), internal {}, journal {}, {} job(s) in the snapshot", job.size,
                job.internal,
                job.journal.has_value(), snapshot.size());
    auto    stopped = [&]() {
        o.paused = ctl->pause.load() && !ctl->cancel.load();
        o.cancelled = ctl->cancel.load();
        klog::info("download", "run stopped: {}", o.cancelled ? "cancelled" : o.paused ? "paused" : "stopped");
        return o;
    };
    std::string cut_why;
    // What a fetch ahead left on the SD card (checked by the Lantern client as
    // it was written) is read from the file; the rest of the package is read
    // from the server where the installer asks, a signed range at a time.
    const std::string& path = fetched;
    if (job.size == 0 || job.sha256.empty()) {
        klog::warn("download", "no size or checksum from the catalogue (size {}, checksum {})", job.size,
                   job.sha256.empty() ? "missing" : "present");
        o.why = "the catalogue gave no size or checksum for this package: read the server again";
        return o;
    }
    const uint64_t        have = std::min(file_size(path), job.size);
    std::atomic<Boost*>   boosted{nullptr};   // that of the install, once it runs
    o.ahead = have > 0;
    klog::debug("download", "on the SD card: {} of {} byte(s), {} to read from the server", have, job.size,
                job.size - have);
    // The servers that have the file, opened when the first byte is asked of them.
    download_sources::Options from;
    from.request = lantern_app::PackageRequest{ .url = job.url, .size = job.size, .sha256 = job.sha256, .peers = {}, .in_turn = true };
    from.own = { server.id, server.name, job.url, job.chunks };
    from.others = &ctl->others;
    from.stop = &ctl->stop;
    from.connections = connections_here();
    from.piece = piece_here(from.connections);
    from.waits = { .later = [hooks](std::chrono::seconds wait) { aurore::sync([hooks, wait]() { hooks.later((double)wait.count()); }); },
                   .stay  = [ctl]() { return !ctl->leave && !ui::quitting(); },
                   .held  = [hooks, &boosted](bool on) {
                       if (Boost* b = boosted.load()) b->set(!on);
                       aurore::sync([hooks, on]() { hooks.held(on); });
                   } };
    from.moved = [hooks](const download_sources::Move& m) { aurore::sync([hooks, m]() { hooks.moved(m); }); };
    from.without = lantern_app::without_wanted(config::get().without_server);
    from.away = [hooks](const std::string& id, bool on) { aurore::sync([hooks, id, on]() { hooks.away(id, on); }); };
    from.beside = [hooks](const download_sources::Beside& b) { aurore::sync([hooks, b]() { hooks.beside(b); }); };
    if (const char* servers = sim_env("PULKA_SIM_SERVERS"); servers && std::string_view(servers) == "together") {   // the simulators' packages are small; never set on the console
        from.two.least_file = from.two.least_left = 0;
        from.two.settle = 1;
        from.two.pieces = 3;
    }
    download_sources::Supplies supplies(std::move(from));
    install::RelaySource       remote(job.size, [&supplies](const install::RelaySource::Failure* failed) { return supplies.next(failed); });
    const auto   t_read = std::chrono::steady_clock::now();
    PrefixSource prefixed(path, have, remote);
    CutSource    cut(prefixed, *ctl, &cut_why);
    // What passes of the tables and of each content's first bytes is remembered: the game may be given to a console
    // nearby later (action/give_flow), from its installed contents and these few bytes.
    install::HeadsSource src(cut);
    const auto pkg = package_open(src);
    if (!pkg) {
        const download::Cause c = download::cause_of(pkg.error());
        if (c == download::Cause::Queued) klog::info("download", "package not opened: this console waits for its turn");
        else if (c == download::Cause::Maintenance) klog::info("download", "package not opened: its server is in maintenance");
        else if (c == download::Cause::Terms) klog::info("download", "package not opened: its server waits for an agreement");
        else klog::warn("download", "package not opened: {}", pkg.error());
        o.served = supplies.served(remote);
        o.why = pkg.error();
        return ctl->stop ? stopped() : o;
    }
    klog::debug("download", "package opened, storage {}", job.internal ? "NAND" : "SD");
    CoreConsole console(job.internal ? CoreStorage_Nand : CoreStorage_Sd);
    if (!console.ok()) {
        klog::warn("download", "console storage not available: {}", console.error());
        o.why = console.error();
        return o;
    }
    // What an install cut short and given up (or another installer) left.
    size_t orphaned = 0;
    for (const ContentId& id : download::orphans(console.placeholders(), snapshot)) {
        orphaned++;
        aurore::Logger::info("downloads: an orphan placeholder deleted ({})", content_id_hex(id));
        console.delete_placeholder(id);
    }
    klog::debug("download", "{} orphan placeholder(s) deleted", orphaned);
    const auto keys = core_keys();
    if (!keys) {
        klog::warn("download", "keys not available: {}", keys.error());
        o.why = keys.error();
        return o;
    }

    auto              last = std::chrono::steady_clock::now();
    InstallCallbacks  cb;
    // Where the time goes (download/time_spent): from the package's first read to
    // now, by what each part of the install measured.
    LinkWatch         link;
    const Installer*  running = nullptr;
    const auto        spent = [&]() {
        const auto          net = supplies.stats();
        const InstallTimes  times = running ? running->times() : InstallTimes{};
        download::TimeSpent s;
        s.bytes = net.bytes;
        s.answer = std::min(net.answer_seconds, net.network_seconds);
        s.arriving = net.network_seconds - s.answer;
        s.limited = net.said_seconds[(size_t)lantern::PaceWord::limited];
        s.busy = net.said_seconds[(size_t)lantern::PaceWord::busy];
        s.cold = net.said_seconds[(size_t)lantern::PaceWord::cold];
        s.processing = times.processing;
        s.writing = times.writing;
        const double all = std::chrono::duration<double>(std::chrono::steady_clock::now() - t_read).count();
        s.other = std::max(0.0, all - net.held_seconds - s.total());
        return simulated(s);
    };
    auto              told = last;   // the last time the log said it
    cb.cancel = &ctl->cancel;
    cb.pause = &ctl->pause;
    cb.progress = [&](uint64_t done, uint64_t total, const std::string&) {
        // Pulka quitting: the job pauses, to go on at the next start.
        if (ui::quitting()) {
            ctl->pause = true;
            ctl->stop = true;
            klog::info("download", "app quitting: job pauses");
        }
        const auto t = std::chrono::steady_clock::now();
        if (t - last < std::chrono::milliseconds(500) && done < total) return;
        last = t;
        klog::verbose("download", "progress {} / {} byte(s)", done, total);
        link.look();
        const download::TimeSpent s = spent();
        if (t - told >= std::chrono::seconds(10)) {
            told = t;
            klog::debug("download", "so far {:.0f} s: {}; slowed by: {}", s.total(), download::shares_text(s),
                        download::slow_name(download::slowed_by(s, link.seen)));
        }
        aurore::sync([hooks, done, total, s, seen = link.seen, said = said_of(supplies.stats()), served = supplies.served(remote)]() {
            hooks.spent(s, seen, said);
            hooks.served(served);
            hooks.progress(done, total);
        });
    };
    cb.journal = [hooks](const Journal& jn) {
        klog::verbose("download", "journal saved");
        aurore::sync([hooks, jn]() { hooks.journal(jn); });
    };
    // The simulators' packages are signed with the host tests' key: with
    // PULKA_SIM_SIGNED (the web simulator's demo server), taken as
    // Nintendo's. Never set on the console.
    const bool unsigned_ok = job.accept_unsigned || sim_env_flag("PULKA_SIM_SIGNED");
    Installer  inst(src, *pkg, console, *keys,
                    InstallOptions{unsigned_ok ? SignaturePolicy::Off : SignaturePolicy::Require, false}, cb);
    running = &inst;
    klog::debug("download", "signature policy: {}", unsigned_ok ? "off" : "required");
    if (job.journal) {
        klog::info("download", "resuming from a saved journal");
        inst.resume_from(*job.journal);
    }
    if (const Done prepared = inst.prepare(); !prepared) {
        klog::warn("download", "install not prepared: {}", prepared.error());
        o.why = prepared.error();
        return ctl->stop ? stopped() : o;
    }
    o.total = inst.bytes_to_write();
    klog::info("download", "install starts: {} byte(s) to write", o.total);
    const auto  began = std::chrono::steady_clock::now();
    Boost       boost(config::get().cpu_boost);   // let go on every way out of the scope
    boosted = &boost;
    klog::debug("download", "cpu boost {}, {} holder(s)", config::get().cpu_boost ? "on" : "off (setting)",
                aurore::Application::getCpuBoostHolders());
    const Done ran = inst.run();
    boosted = nullptr;   // the source's threads are done
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
    // The pace of the install, with what it ran on (Developer › Encryption), to compare settings.
    if (ran.has_value() && seconds > 0.5)
        aurore::Logger::info("downloads: {} written: {} bytes in {:.1f} s, {:.1f} MB/s; {}", job.name, o.total, seconds,
                             (double)o.total / seconds / 1e6, crypto::status());
    link.look();
    o.spent = spent();
    o.link = link.seen;
    o.said = said_of(supplies.stats());
    o.served = supplies.served(remote);
    // Where the time went, to know what an install waits for. The size of a write tells whether larger ones would help.
    if (const auto net = supplies.stats(); net.bytes > 0) {
        const InstallTimes&      times = inst.times();
        const std::optional<int> bars = o.link.bars();
        aurore::Logger::info("downloads: {}: {} bytes read in {:.1f} s, {}; slowed by: {}; link {}{}, writes of {} KiB to the {}", job.name,
                             net.bytes, o.spent.total(), download::shares_text(o.spent), download::slow_name(download::slowed_by(o.spent, o.link)),
                             download::link_name(o.link.link()), bars ? std::format(" ({} of {} bars)", *bars, download::LinkSeen::MOST_BARS) : "",
                             times.writes ? (times.written / times.writes) >> 10 : 0, job.internal ? "internal memory" : "SD card");
        if (net.from_mirrors || net.checked)
            klog::info("download", "chunks: {} bytes from the server's mirrors; {} of its own checked here in {:.2f} s, {:.0f} MB/s", net.from_mirrors,
                       net.checked, net.check_seconds, net.check_seconds > 0 ? (double)net.checked / net.check_seconds / 1e6 : 0.0);
        klog::debug("download", "{} connection(s), {} at the fewest, {} request(s) of {} KiB at most, {} made again; {} write(s); {:.1f} s held back",
                    net.connections, net.fewest, net.requests, net.largest >> 10, net.retries, times.writes, net.held_seconds);
    }
    o.ok = ran.has_value();
    if (!ran) o.why = ran.error();
    if (o.ok) o.programs = inst.programs();
    if (o.ok && !ui::quitting()) give_flow::note(job, src, *pkg, console, supplies.chunks());
    klog::debug("download", "install ran for {:.1f} s: {}, paused {}, cut {}", seconds, o.ok ? "ok" : o.why,
                inst.paused(),
                ctl->cut.load());
    klog::debug("download", "run took {} ms",
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    // The transfer cut, the user not pausing: a failure to try again, the
    // journal kept.
    if (!o.ok && inst.paused() && ctl->cut && !ctl->stop) {
        const download::Cause c = download::cause_of(cut_why);
        if (c == download::Cause::Queued) klog::info("download", "stopped where it stands: this console waits for its turn");
        else if (c == download::Cause::Maintenance) klog::info("download", "stopped where it stands: its server is in maintenance");
        else if (c == download::Cause::Terms) klog::info("download", "stopped where it stands: its server waits for an agreement");
        else klog::warn("download", "transfer cut, to try again: {}", cut_why);
        o.why = cut_why;
        return o;
    }
    if (!o.ok && (inst.paused() || ctl->cancel)) return stopped();
    o.undone = !o.ok;
    if (!o.ok) klog::warn("download", "install failed and undone: {}", o.why);
    o.unsigned_content = !o.ok && o.why.contains("not signed by Nintendo");
    o.compressed_content = o.unsigned_content && inst.stopped_at_compressed();
    return o;
}

std::string placed_book_file()
{
    return paths::data_dir() + "/placed.json";
}

std::vector<lantern_app::PlaceFile> place_plan(const download::Job& job)
{
    char id[17];
    std::snprintf(id, sizeof id, "%016llX", (unsigned long long)job.title_id);
    const std::string title = job.game.empty() ? library::clean_name(job.name) : job.game;
    return lantern_app::place_files({ .title = title, .app_id = id, .version_code = (int64_t)job.version.value_or(0),
                                      .format = job.place_format, .size = job.size, .split = job.place_split,
                                      .folder_parts = job.place_folder });
}

lantern_app::Placement converted_placement(const download::Job& job)
{
    char id[17];
    std::snprintf(id, sizeof id, "%016llX", (unsigned long long)job.title_id);
    return { .title = job.game.empty() ? library::clean_name(job.name) : job.game, .app_id = id,
             .version_code = (int64_t)job.version.value_or(0), .format = install::unpacked_format(job.place_format),
             .size = 0, .split = job.place_split, .folder_parts = job.place_folder };
}

// On the worker thread.
Outcome run_place(const download::Job& job, const lantern_kit::Server& server, const std::shared_ptr<Control>& ctl,
                  const Hooks& hooks)
{
    Outcome o;
    const auto t_start = std::chrono::steady_clock::now();
    klog::info("place", "job: {} byte(s), parts {}", job.size, job.place_split ? "over 4 GiB" : "never");
    if (job.size == 0 || job.sha256.empty()) {
        klog::warn("place", "no size or checksum from the catalogue (size {}, checksum {})", job.size,
                   job.sha256.empty() ? "missing" : "present");
        o.why = "the catalogue gave no size or checksum for this package: read the server again";
        return o;
    }
    const std::vector<lantern_app::PlaceFile> plan = place_plan(job);
    const std::string                         root = paths::sd_root();
    // What a conversion cut short left goes first: it is made again from the start, and takes room meanwhile.
    if (job.place_convert) lantern_app::drop_converted(converted_placement(job), root);
    // Room for what is still to write (a resume keeps what is there), with 64 MiB to spare.
    uint64_t have = 0;
    for (const auto& p : plan) have += std::min(file_size(root + lantern_app::part_path(p)), p.size);
    struct statvfs fs;
    if (::statvfs(root.c_str(), &fs) == 0) {
        const uint64_t room = (uint64_t)fs.f_bavail * fs.f_frsize, need = job.size - std::min(have, job.size);
        // A conversion needs the result beside the downloaded file: what the catalogue says, else at least as much again.
        const uint64_t result = job.place_convert ? std::max(job.unpacked_size, job.size) : 0;
        klog::debug("place", "SD card: {} byte(s) free, {} to write, {} to convert to", room, need, result);
        if (room < need + result + (64ull << 20)) {
            klog::warn("place", "no room: {} free, {} needed", room, need);
            o.why = "the SD card has no room for this package: " + std::to_string((need + result + (64ull << 20) - room) >> 20) +
                    " MiB more are needed";
            return o;
        }
    }
    // What placed.json lists is ours to write over; any other file of the same name is not.
    lantern_app::PlacedBook listed;
    const std::set<std::string> ours = listed.load(placed_book_file()) ? listed.files() : std::set<std::string>();
    auto last = std::chrono::steady_clock::now();
    const int                 connections = connections_here();
    const uint64_t            piece = piece_here(connections);
    download_sources::Chooser chooser({ server.id, server.name, job.url, job.chunks }, &ctl->others);
    lantern_app::SharedIndex  index;
    std::string               used = server.id;   // the last one asked
    lantern_app::PlaceResult  got;
    const auto                on_card = [&]() {
        uint64_t n = 0;
        for (const auto& p : plan) n += std::min(file_size(root + lantern_app::part_path(p)), p.size);
        return n;
    };
    // Pulka quitting: the job pauses where it is, as an install does.
    const auto leaving = [ctl]() {
        if (!ui::quitting() || ctl->stop) return;
        ctl->pause = true;
        ctl->stop = true;
        klog::info("place", "app quitting: job pauses");
    };
    const auto fetched = download_sources::fetch_from_any(chooser, [&](const download::Place& place) -> download_sources::Fetched {
        used = place.server_id;
        const auto                 servers = lantern_kit::load_servers();
        const lantern_kit::Server* from = lantern_kit::find_server(servers, place.server_id);
        if (!from) return { .why = download::SERVER_GONE };
        const uint64_t        before = on_card();
        lantern_kit::Platform platform;
        lantern_app::PackageRequest request{ .url = place.url, .size = job.size, .sha256 = job.sha256, .peers = {}, .in_turn = true, .chunks = place.chunks, .index = &index };
        const auto permit = download_sources::permit_for(*from, job.sha256, lantern_app::without_wanted(config::get().without_server));
        uint64_t   mirrors = 0;
        const auto part = download_sources::fetch_or_without(*from, permit, [&](const lantern_app::Permit& without) -> download_sources::Fetched {
            request.without = without;
            got = lantern_app::place_package(platform, *from, request, plan, root, connections, piece, &ctl->stop, [&](uint64_t n) {
                leaving();
                const auto t = std::chrono::steady_clock::now();
                if (t - last < std::chrono::milliseconds(500) && n < job.size) return;
                last = t;
                klog::verbose("place", "progress {} / {} byte(s)", n, job.size);
                aurore::sync([hooks, n, total = job.size]() { hooks.progress(n, total); });
            }, ours, job.place_convert);
            mirrors += got.from_mirrors;
            return { .ok = got.ok, .stopped = got.stopped, .why = got.why };
        }, [hooks](const std::string& id, bool on) { aurore::sync([hooks, id, on]() { hooks.away(id, on); }); });
        const uint64_t after = got.ok ? job.size : on_card();
        download::add_served(o.served, { { from->id, from->name, after > before ? after - before : 0,
                                           !got.ok && gave_wrong(got.why, before), std::min(mirrors, after > before ? after - before : 0) } });
        return part;
    }, [&]() { lantern_app::drop_parts(plan, root); }, have > 0,
       [hooks](const download_sources::Move& m) { aurore::sync([hooks, m]() { hooks.moved(m); }); });
    got.ok = fetched.ok;
    got.stopped = fetched.stopped;
    got.why = fetched.why;
    o.total = job.size;
    if (got.stopped) {
        o.paused = ctl->pause.load() && !ctl->cancel.load();
        o.cancelled = ctl->cancel.load();
        klog::info("place", "stopped: {}", o.cancelled ? "cancelled" : "paused");
        if (o.cancelled) lantern_app::drop_parts(plan, root);
        if (o.cancelled && job.place_convert) lantern_app::drop_converted(converted_placement(job), root);
        return o;
    }
    if (!got.ok) {
        o.why = got.why;
        klog::warn("place", "job failed: {}", o.why);
        return o;
    }
    if (job.place_convert) {
        const auto free = [&]() -> uint64_t {
            struct statvfs now;
            return ::statvfs(root.c_str(), &now) == 0 ? (uint64_t)now.f_bavail * now.f_frsize : UINT64_MAX;
        };
        got = lantern_app::convert_placed(plan, converted_placement(job), root, ours, &ctl->stop, [&](uint64_t done, uint64_t total) {
            leaving();
            aurore::sync([hooks, done, total]() {
                if (hooks.converting) hooks.converting(done, total);
            });
        }, free);
        if (got.stopped) {
            o.paused = ctl->pause.load() && !ctl->cancel.load();
            o.cancelled = ctl->cancel.load();
            if (o.cancelled) lantern_app::drop_parts(plan, root);
            return o;
        }
        if (!got.ok) {
            o.why = got.why;
            klog::warn("place", "job failed: {}", o.why);
            return o;
        }
    }
    // Placed and checked: the book, then the older version of the game goes (L-A.1-5).
    lantern_app::PlacedRecord rec;
    char id[17];
    std::snprintf(id, sizeof id, "%016llX", (unsigned long long)job.title_id);
    rec.app_id = id;
    rec.version_code = (int64_t)job.version.value_or(0);
    rec.name = job.game.empty() ? library::clean_name(job.name) : job.game;
    const auto servers = lantern_kit::load_servers();
    const lantern_kit::Server* gave = lantern_kit::find_server(servers, used);
    rec.server_uid = gave ? gave->uid : server.uid;
    rec.size = 0;
    for (const auto& f : got.files) {
        rec.size += f.size;
        rec.files.push_back(f.path);
    }
    if (const std::string why = lantern_app::commit_placed(placed_book_file(), root, rec); !why.empty()) {
        // The files are in place: the game is there, only the list is not.
        klog::warn("place", "placed, but not listed: {}", why);
        aurore::Logger::warning("downloads: {} placed, but placed.json says nothing of it: {}", job.name, why);
    }
    // The downloaded NSZ or XCZ goes once what was made of it is in place.
    if (job.place_convert) lantern_app::drop_parts(plan, root);
    o.ok = true;
    klog::info("place", "job done in {} ms: {} file(s)",
               std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count(),
               got.files.size());
    return o;
}

}   // namespace download_job
