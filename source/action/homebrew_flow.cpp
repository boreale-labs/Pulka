// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/homebrew_flow.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <map>
#include <vector>

#include <aurore.hpp>

#include "action/homebrew_console.hpp"
#include "action/library_flow.hpp"
#include "action/peer_flow.hpp"
#include "action/source_flow.hpp"
#include "core/sysinfo.h"
#include "lantern_app/delta.hpp"
#include "lantern_app/package.hpp"
#include "lantern_kit/platform.hpp"
#include "library/catalog.hpp"
#include "library/server_reason.hpp"
#include "ui/ui.hpp"
#include "util/services.hpp"
#include "util/free_comm.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace homebrew_flow
{

namespace
{
std::map<std::string, std::shared_ptr<const Loaded>> s_read;   // by server
// Several servers' together, by their ids: as last made, until one is read.
std::map<std::string, std::shared_ptr<const Loaded>> s_joined;
homebrew::Book                s_book;
bool                          s_book_read = false;
bool                          s_loading = false, s_busy = false;
std::string                   s_origin;   // where the last install's package came from
free_comm::State              s_comm = free_comm::State::open;   // whether other consoles could be asked for it

std::function<void()>         s_changed;
// Asked while a read ran: told with its answer when it is the same server's, else read after it.
using Done = std::function<void(std::shared_ptr<const Loaded>, std::string)>;
std::vector<std::pair<lantern_kit::Server, Done>> s_waiting;

void changed()
{
    if (s_changed) s_changed();
}

std::string book_file() { return paths::data_dir() + "/homebrew.json"; }
std::string package_file() { return paths::data_dir() + "/homebrew.pkg"; }
std::string staging_dir() { return paths::data_dir() + "/homebrew-staging"; }

void read_book()
{
    if (s_book_read) return;
    s_book_read = true;
    const bool ok = s_book.load(book_file());
    klog::debug("homebrew", "book read from {}: {}", book_file(), ok ? "ok" : "absent or unreadable");
}
}   // namespace

std::vector<lantern_kit::Server> paired()
{
    std::vector<lantern_kit::Server> out = lantern_kit::load_servers();
    std::erase_if(out, [](const lantern_kit::Server& s) { return s.uid.empty() || !services::on(s.uid, services::Extra::HOMEBREW); });
    return out;
}

std::shared_ptr<const Loaded> loaded(const std::vector<lantern_kit::Server>& servers)
{
    std::vector<std::shared_ptr<const Loaded>> read;
    std::string                                key;
    for (const lantern_kit::Server& s : servers)
        if (const auto it = s_read.find(s.id); it != s_read.end()) {
            read.push_back(it->second);
            key += s.id + "\n";
        }
    if (read.empty()) return nullptr;
    if (read.size() == 1) return read.front();
    std::shared_ptr<const Loaded>& joined = s_joined[key];
    if (!joined) {
        std::vector<const lantern_app::HomebrewList*> lists;
        for (const auto& one : read) lists.push_back(&one->list);
        lantern_app::HomebrewTogether all = lantern_app::together(lists);
        auto                          made = std::make_shared<Loaded>();
        made->list = std::move(all.list);
        made->from = std::move(all.from);
        made->servers = std::move(read);
        joined = std::move(made);
    }
    return joined;
}

const lantern_kit::Server& server_of(const Loaded& data, size_t index)
{
    return data.servers.empty() ? data.server : data.servers[data.from[index].list]->server;
}

void forget(const std::vector<lantern_kit::Server>& servers)
{
    for (const lantern_kit::Server& s : servers) s_read.erase(s.id);
    s_joined.clear();
}

const homebrew::Book& book()
{
    read_book();
    return s_book;
}

bool busy() { return s_busy; }

void on_change(std::function<void()> fn) { s_changed = std::move(fn); }

void tell_changed() { changed(); }

bool take_turn()
{
    if (s_busy) return false;
    read_book();
    return s_busy = true;
}

void end_turn() { s_busy = false; }

std::string package_path() { return package_file(); }
std::string staging_path() { return staging_dir(); }

bool note_pending(const homebrew::Record& pending)
{
    // The book on disk only: the screen's copy changes when it ends.
    homebrew::Book b;
    (void)b.load(book_file());   // unreadable: started afresh, as the end does
    if (b.newer) return true;
    b.put(pending);
    return b.save(book_file());
}

void placed(const homebrew::Record& record)
{
    read_book();
    s_book.put(record);
    s_book.claim(record);
    if (!s_book.newer) s_book.save(book_file());
    klog::debug("homebrew", "book saved: {}", !s_book.newer);
    changed();
}

void source_moved(const std::string& from, const std::string& to)
{
    read_book();
    s_book.source_moved(from, to);
    if (!s_book.newer) s_book.save(book_file());
}

size_t updates_count()
{
    const auto all = loaded(paired());
    size_t     n = source_flow::updates().size();
    if (!all) return n;
    for (const auto& item : all->list.items) n += standing(item) == Standing::Update;
    return n;
}

void preload()
{
    // Startup, nothing installing: clear what a cut install left behind.
    static bool swept = false;
    if (!swept && !s_busy) {
        swept = true;
        klog::debug("homebrew", "startup sweep of leftovers");
        homebrew::sweep_leftovers(book(), paths::sd_root(), staging_dir(), package_file());
    }
    for (const lantern_kit::Server& s : paired()) {
        if (s_read.contains(s.id)) {
            klog::verbose("homebrew", "preload: already loaded");
            continue;
        }
        klog::debug("homebrew", "preload: reading the catalogue of a paired server");
        load(s, [](std::shared_ptr<const Loaded>, std::string) {});
    }
    source_flow::preload();
}

Standing standing(const lantern_app::HomebrewItem& item)
{
    const homebrew::Record* r = book().find(std::string(item.entry.id));
    if (!r) return Standing::New;
    return r->pending || item.entry.build > r->build ? Standing::Update : Standing::Installed;
}

void load(const lantern_kit::Server& server, const std::function<void(std::shared_ptr<const Loaded>, std::string)>& done)
{
    if (s_loading) {
        s_waiting.emplace_back(server, done);
        klog::debug("homebrew", "load: a read is under way, {} waiting", s_waiting.size());
        return;
    }
    s_loading = true;
    klog::info("homebrew", "catalogue read starts");
    // Which of an entry's packages is taken, and what is shown apart.
    const homebrew::Console on = homebrew_console::here();
    const std::string       console = on == homebrew::Console::Switch2 ? "switch2" : on == homebrew::Console::Switch1 ? "switch1" : "";
    ui::in_background("homebrew", [server, done, console]() {
        const auto t_start = std::chrono::steady_clock::now();
        lantern_kit::Platform platform;
        auto                  data = std::make_shared<Loaded>();
        data->server = server;
        std::string why;
        auto        c = lantern_kit::connect(server, platform.env(), platform.store());
        if (c.status != lantern_kit::Status::Ok) {
            why = c.why.empty() ? "not paired" : c.why;
            klog::warn("homebrew", "server not connected: {}", why);
        } else {
            // The server's grant key, for serving its files to peers (SPEC.md 19.4).
            const std::string server_uid = c.uid, grant_key = c.grant_key;
            aurore::sync([server_uid, grant_key]() { if (!grant_key.empty()) peer_flow::note_server(server_uid, grant_key); });
            why = lantern_app::fetch_homebrew(*c.client, platform.env().platform, c.endpoint, "", console, data->list);
        }
        klog::debug("homebrew", "catalogue fetched in {} ms: {} item(s), {}",
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count(),
                    data->list.items.size(), why.empty() ? "ok" : why);
        aurore::sync([data, why, done]() {
            s_loading = false;
            if (why.empty()) klog::info("homebrew", "catalogue read: {} item(s)", data->list.items.size());
            else if (library::in_maintenance(why)) klog::info("homebrew", "catalogue not read: its server is in maintenance");
            else klog::warn("homebrew", "catalogue read failed: {}", why);
            if (why.empty()) {
                s_read[data->server.id] = data;
                s_joined.clear();
            }
            const std::shared_ptr<const Loaded> got = why.empty() ? data : nullptr;
            done(got, why);
            auto waiting = std::move(s_waiting);
            s_waiting.clear();
            klog::debug("homebrew", "{} waiting caller(s)", waiting.size());
            for (const auto& [asked, then] : waiting) {
                if (asked.id == data->server.id) then(got, why);
                else load(asked, then);
            }
            changed();
        });
    });
}

const std::string& origin()
{
    return s_origin;
}

std::string exchange_note()
{
    if (free_comm::allows(s_comm)) return {};
    return s_comm == free_comm::State::unreadable ? "pulka/homebrew/comm_unreadable"_i18n : "pulka/homebrew/comm_restricted"_i18n;
}

namespace
{
// Nothing was installed, and the user knows why.
void end_declined(const std::function<void(std::string)>& done)
{
    s_busy = false;
    done(DECLINED);
}

// The install itself, on the UI thread, once the entry was checked against
// `console`; `built` is Unknown when that is still to be read.
void fetch_and_place(const std::shared_ptr<const Loaded>& data, size_t index, homebrew::Console console, homebrew::Built built,
                     const std::function<void(std::string)>& done)
{
    const lantern_app::HomebrewItem item = data->list.items[index];
    const lantern_kit::Server           server = data->server;
    const homebrew::Record*         old = s_book.find(std::string(item.entry.id));
    const std::optional<homebrew::Record> old_copy = old ? std::optional<homebrew::Record>(*old) : std::nullopt;

    klog::info("homebrew", "install of {} starts (build {}, {} byte(s), {})", std::string(item.entry.id),
               item.entry.build, item.size,
               old_copy ? "an update" : "new");
    // The paths that need consent are asked on the screen first.
    std::vector<std::string> asks;
    if (const auto package = lantern::pick_package(item.entry, ""))
        if (const auto plan = lantern::plan_install(item.entry, **package))
            for (const auto& f : plan->files)
                if (f.needs_consent) asks.emplace_back(f.path);
    klog::debug("homebrew", "{} path(s) need consent", asks.size());
    const auto go = [item, server, old_copy, console, built, done]() {
        ui::in_background("homebrew install", [item, server, old_copy, console, built, done]() {
            const auto t_start = std::chrono::steady_clock::now();
            lantern_kit::Platform platform;
            lantern_app::PackageRequest request;
            request.url = item.url;
            request.size = item.size;
            request.sha256 = lantern::to_hex((*lantern::pick_package(item.entry, ""))->sha256).data();
            request.sha256.resize(64);
            // Another console is another person: none is looked for when the
            // parental controls refuse it. The server is the user's own.
            const free_comm::State comm = free_comm::now();
            if (free_comm::allows(comm)) request.peers = lantern_app::peers_of(server.uid);
            else klog::info("homebrew", "other consoles not asked: parental controls {}", free_comm::name(comm));
            // Which of them may give it: the pinned ones, else as the user says.
            lantern_app::PeerSession trust(peer_flow::pins(), peer_flow::ask, free_comm::allowed);
            request.trust = &trust;
            std::remove(package_file().c_str());
            std::string why;
            // An update of a single file reads the chunks the old copy
            // already holds (SPEC.md 22.3) and asks for the rest.
            lantern_app::DeltaResult got;
            const auto package = lantern::pick_package(item.entry, "");
            std::vector<std::string> seeds;
            if (old_copy && package && !(*package)->path.empty() && (*package)->chunks) {
                const std::string path((*package)->path);
                for (const std::string& f : old_copy->files)
                    if (f == path) seeds.push_back(paths::sd_root() + path);
            }
            klog::debug("homebrew", "{} seed file(s) for a delta, {} peer(s)", seeds.size(), request.peers.size());
            if (!seeds.empty()) {
                const auto& ch = *(*package)->chunks;
                std::string sha(lantern::to_hex(ch.sha256).data(), 64);
                got = lantern_app::fetch_package_delta(platform, server, request, item.chunks_url, ch.size, sha, seeds,
                                                       package_file(), nullptr, nullptr);
            } else {
                static_cast<lantern_app::PackageResult&>(got) =
                    lantern_app::fetch_package(platform, server, request, package_file(), nullptr, nullptr);
            }
            // What the transfer says of where the package came from.
            const std::string from_peer = got.from_peer;
            const uint64_t    taken_here = got.from_seeds, read_remote = got.from_ranges;
            const bool        was_delta = !got.whole && got.from_seeds > 0;
            klog::debug("homebrew", "package fetched: {}, whole {}, {} byte(s) from seeds, {} from ranges, peer {}",
                        got.ok ? "ok" : got.why, got.whole, got.from_seeds, got.from_ranges, from_peer.empty() ? "none" : "yes");
            homebrew::Outcome out;
            bool              unsaid = false;   // nothing told which console it is for
            // Its programs again, from the checked bytes: an archive's are only known now.
            const auto suits = [&](const std::vector<homebrew::Built>& programs) {
                const homebrew::Built best = homebrew::best_of(programs, console);
                const homebrew::Fit   fit = homebrew::fit(best, console);
                // Asked already, and the bytes that came are no worse.
                if (built != homebrew::Built::Unknown && fit >= homebrew::fit(built, console)) return true;
                unsaid = best == homebrew::Built::Unknown;
                if (fit == homebrew::Fit::Ok || fit == homebrew::Fit::Unsaid) return true;
                return homebrew_console::ask(item.name, best, console) == homebrew_console::Answer::Anyway;
            };
            if (!got.ok) why = got.why;
            else {
                out = homebrew::install(item.entry, package_file(), paths::sd_root(), staging_dir(),
                                        old_copy ? &*old_copy : nullptr, [](const std::vector<std::string>&) { return true; },
                                        [uid = server.uid](const homebrew::Record& pending) {
                                            homebrew::Record r = pending;
                                            r.server_uid = uid;
                                            return note_pending(r);
                                        },
                                        suits);
                if (out.declined) why = DECLINED;
                else if (!out.ok) why = out.why;
                klog::debug("homebrew", "files written: {}", out.ok ? "ok" : out.why);
            }
            std::remove(package_file().c_str());
            klog::debug("homebrew", "install took {} ms",
                        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
            // A single file written whole, whose size and SHA-256 were checked,
            // is one the console can give to its peers.
            std::string held_sha, held_path;
            uint64_t    held_size = 0;
            if (const auto held = lantern::pick_package(item.entry, ""); why.empty() && held && !(*held)->path.empty()) {
                held_sha  = std::string(lantern::to_hex((*held)->sha256).data(), 64);
                held_path = std::string((*held)->path);
                held_size = (*held)->size;
            }
            aurore::sync([out, why, done, uid = server.uid, held_sha, held_path, held_size, from_peer, taken_here, read_remote,
                          was_delta, unsaid, comm]() {
                s_busy = false;
                if (why.empty()) klog::info("homebrew", "install done");
                else if (why == DECLINED) klog::info("homebrew", "install declined: not for this console");
                else klog::error("homebrew", "install failed: {}", why);
                s_origin.clear();
                if (why.empty() && !from_peer.empty()) s_origin = aurore::getStr("pulka/homebrew/origin_peer", from_peer);
                else if (why.empty() && was_delta)
                    s_origin = aurore::getStr("pulka/homebrew/origin_delta", library_flow::size_text(read_remote),
                                              library_flow::size_text(taken_here + read_remote));
                if (why.empty() && unsaid) s_origin += (s_origin.empty() ? "" : "\n") + "pulka/homebrew/console/unsaid"_i18n;
                s_comm = comm;
                if (why.empty()) {
                    homebrew::Record record = out.record;
                    record.server_uid = uid;
                    placed(record);
                    klog::debug("homebrew", "held for peers {}", !held_sha.empty());
                    if (!held_sha.empty()) peer_flow::hold(held_sha, held_size, held_path);
                }
                done(why);
                changed();
            });
        });
    };
    if (asks.empty()) {
        go();
        return;
    }
    std::string body = aurore::getStr("pulka/homebrew/consent_body", item.name);
    for (const std::string& p : asks) body += "\n" + p;
    ui::confirm(body, "pulka/homebrew/consent_yes"_i18n, go, [done]() {
        klog::info("homebrew", "install declined at the consent");
        end_declined(done);
    });
}
// On the UI thread. A version that says it needs a newer firmware than this
// console's is said before it is downloaded; the user decides.
void check_firmware(const std::shared_ptr<const Loaded>& data, size_t index, homebrew::Console console, homebrew::Built built,
                    const std::function<void(std::string)>& done)
{
    const lantern_app::HomebrewItem& item = data->list.items[index];
    const std::string                here = ui::hos_text(sysinfo_hos_version());
    const std::string                need = lantern_app::firmware_needed(item.entry, here);
    if (need.empty()) return fetch_and_place(data, index, console, built, done);
    klog::info("homebrew", "{} needs firmware {}, this console has {}: asked", std::string(item.entry.id), need, here);
    std::string body = aurore::getStr("pulka/homebrew/firmware/older", item.name, need, here);
    if (const std::string text = library::display_text(std::string(item.entry.requires_->text), 256); !text.empty())
        body += "\n\n" + aurore::getStr("pulka/homebrew/firmware/says", text);
    body += "\n\n" + "pulka/homebrew/firmware/every_console"_i18n;
    ui::confirm(body, "pulka/homebrew/consent_yes"_i18n, [data, index, console, built, done]() { fetch_and_place(data, index, console, built, done); },
                [done]() {
                    klog::info("homebrew", "install declined at the firmware warning");
                    end_declined(done);
                });
}
}   // namespace

void install(const std::shared_ptr<const Loaded>& data, size_t index, const std::function<void(std::string)>& done)
{
    if (s_busy || !data || index >= data->list.items.size()) {
        klog::warn("homebrew", "install refused: busy {}, data {}, index {}", s_busy, data != nullptr, index);
        return;
    }
    if (!data->servers.empty()) {
        // Its own server's: that one's account, and the versions it has for the other console
        const lantern_app::HomebrewOrigin& from = data->from[index];
        return install(data->servers[from.list], from.item, done);
    }
    read_book();
    s_busy = true;
    // Is it for this console? Asked before a byte of it is kept.
    const homebrew::Console console = homebrew_console::here();
    ui::in_background("homebrew console", [data, index, console, done]() {
        const auto&                     items = data->list.items;
        const homebrew_console::Checked checked = homebrew_console::check(data->server, data->list, index, console);
        size_t                          chosen = index;
        homebrew::Built                 built = checked.built;
        bool                            stop = false;
        // One not read yet is asked about once it is here, if it has to be.
        if (built != homebrew::Built::Unknown && homebrew::fit(built, console) != homebrew::Fit::Ok) {
            std::string other;
            if (checked.other) {
                const auto& o = items[*checked.other];
                other = o.version.empty() ? std::string(o.entry.id) : o.version + " (" + std::string(o.entry.id) + ")";
            }
            switch (homebrew_console::ask(items[index].name, built, console, other)) {
            case homebrew_console::Answer::No: stop = true; break;
            case homebrew_console::Answer::Anyway: break;
            case homebrew_console::Answer::Other:
                chosen = *checked.other;
                built = homebrew::Built::Unknown;   // read again from the bytes that arrive
                break;
            }
        }
        aurore::sync([data, chosen, console, built, stop, done]() {
            if (stop) end_declined(done);
            else check_firmware(data, chosen, console, built, done);
        });
    });
}

std::string remove(const std::string& key)
{
    read_book();
    const homebrew::Record* r = s_book.find(key);
    if (!r) {
        klog::debug("homebrew", "remove: {} not in the book", key);
        return {};
    }
    klog::info("homebrew", "remove {}: {} file(s)", key, r->files.size());
    const homebrew::Record copy = *r;
    peer_flow::release(copy.files);
    (void)homebrew::uninstall(copy, paths::sd_root());
    const auto left = std::ranges::count_if(copy.files, [](const std::string& f) { return paths::file_exists(paths::sd_root() + f); });
    s_book.erase(key);
    changed();
    klog::debug("homebrew", "remove: {} file(s) could not be removed", left);
    if (!s_book.newer && !s_book.save(book_file())) {
        klog::warn("homebrew", "remove: book not written");
        return "homebrew.json could not be written";
    }
    return !left ? std::string() : "some files could not be removed";
}

void check_data(const lantern_app::HomebrewItem& item, const std::function<void(lantern_app::PortData)>& done)
{
    const lantern::Homebrew entry = item.entry;
    klog::debug("homebrew", "port data check asked for {}", std::string(entry.id));
    ui::in_background("port data", [entry, done]() {
        const lantern_app::PortData data = lantern_app::check_port_data(entry, paths::sd_root());
        klog::debug("homebrew", "port data of {} checked", std::string(entry.id));
        aurore::sync([data, done]() { done(data); });
    });
}

}   // namespace homebrew_flow
