// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/titledb_flow.hpp"

#include <aurore.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sys/statvfs.h>

#include "action/download_job.hpp"
#include "install/split_stream.hpp"
#include "library/titles.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/http.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace titledb_flow
{
namespace
{
constexpr long   PACK_TIMEOUT = 3 * 3600;   // a pack's transfer at most (126 MB on a slow link)
constexpr double TARGET_AGE = 120;         // seconds a signed address is used for

std::mutex                                   s_lock;   // s_db
std::shared_ptr<const titledb::Database>     s_db;
std::set<uint64_t>                           s_ready;  // keep_ready()'s ids, read at each opening (s_lock)
Status                                       s_status;
std::atomic<bool>                            s_stop{ false };
Listeners                                    s_listeners;

std::string root()
{
    return paths::data_dir() + "/titledb";
}

std::vector<std::string> dirs_of(const std::vector<std::string>& sources)
{
    std::vector<std::string> out;
    out.reserve(sources.size());
    for (const std::string& url : sources) out.push_back(titledb::source_dir(root(), url));
    return out;
}

std::shared_ptr<const titledb::Database> current()
{
    const std::lock_guard<std::mutex> g(s_lock);
    return s_db;
}

// On a worker: `ids` read into the database's memory.
void warm(const titledb::Database& db, const std::vector<uint64_t>& ids)
{
    const auto t0 = std::chrono::steady_clock::now();
    for (const uint64_t id : ids) {
        if (ui::quitting()) return;
        (void)db.title(id);
    }
    klog::debug("titledb", "{} title(s) made ready in {} ms, {} in memory", ids.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(), db.kept());
}

void tell()
{
    s_listeners.notify();
}

// On a worker: the folders tidied and opened, the old database dropped.
void reopen(const std::vector<std::string>& sources)
{
    const std::vector<std::string> dirs = dirs_of(sources);
    for (const std::string& d : paths::list_dirs(root())) {
        const std::string dir = root() + "/" + d;
        if (!std::ranges::contains(dirs, dir)) {
            if (!titledb::remove_source(dir)) aurore::Logger::warning("titledb: {} not removed (in use)", dir);
        } else
            titledb::prune(dir, false);
    }
    klog::debug("titledb", "opening {} source folder(s) under {}", dirs.size(), root());
    const auto opened_at = std::chrono::steady_clock::now();
    auto db = std::make_shared<titledb::Database>();
    db->open(dirs);
    klog::debug("titledb", "opened {} source(s) in {} ms, {} skipped", db->sources().size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - opened_at).count(),
                db->skipped.size());
    for (const std::string& s : db->skipped) aurore::Logger::warning("titledb: {}", s);
    std::vector<titledb::State> states;
    for (const auto& s : db->sources()) {
        states.push_back(s.state);
        klog::verbose("titledb", "source {}: {}, titles {}, icons {}", states.size(), "state",
                      s.titles ? "open" : "none", s.icons ? "open" : "none");
    }
    // Each title asked for read before the screens ask it, those keep_ready() adds meanwhile too.
    for (std::set<uint64_t> read;;) {
        std::vector<uint64_t> due;
        {
            const std::lock_guard<std::mutex> g(s_lock);
            std::ranges::set_difference(s_ready, read, std::back_inserter(due));
            if (due.empty()) {
                s_db = std::move(db);
                break;
            }
        }
        warm(*db, due);
        read.insert(due.begin(), due.end());
    }
    aurore::sync([states]() {
        s_status.open = true;
        s_status.opened++;
        s_status.sources = states;
        tell();
    });
}

// A download's outcome as titledb::Net gives it: false, with why.
bool saved(const http::Result<void>& r, std::string* why)
{
    if (!r && why) *why = r.error().error;
    return r.has_value();
}

// A pack fetched as the downloads are (install/split_stream): over the
// connections Downloads › Connections per download sets, each taking the
// next 4 MB piece, the bytes appended in order to the part that a cut left.
// A server that serves no ranges: one request (http::download).
bool fetch_pack(const std::string& url, const std::string& path, uint64_t size, uint64_t from,
                const std::function<void(uint64_t)>& progress, std::string* why)
{
    klog::debug("titledb", "pack {} -> {}: {} byte(s), from {}, {} connection(s)", klog::url_label(url), path, size, from,
                download_job::connections_here());
    auto whole = [&]() {
        klog::debug("titledb", "pack in one request: {}", klog::url_label(url));
        return saved(http::download(url, path, (size_t)size, PACK_TIMEOUT,
                                    [from, progress](uint64_t done, uint64_t) { progress(done > from ? done - from : 0); },
                                    from, &s_stop),
                     why);
    };
    const int connections = download_job::connections_here();
    if (connections < 2 || size - from < 2 * install::SPLIT_CHUNK) return whole();
    // A release's asset redirects to a signed address, which expires after
    // a few minutes: asked again every TARGET_AGE, not for every piece.
    std::mutex  target_lock;
    std::string target;
    double      target_at = -TARGET_AGE;
    auto        target_now = [&]() {
        const std::lock_guard<std::mutex> g(target_lock);
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (now - target_at >= TARGET_AGE) {
            const auto to = http::redirect(url);
            target = to && to->starts_with("https://") ? *to : url;
            target_at = now;
            klog::verbose("titledb", "signed address renewed for {} ({})", klog::url_label(url), to ? "redirected" : "no redirect");
        }
        return target;
    };
    FILE* f = std::fopen(path.c_str(), from ? "ab" : "wb");
    if (!f) {
        if (why) *why = "cannot create " + path;
        return false;
    }
    uint64_t   got = 0;
    bool       write_failed = false;
    const auto range = [&target_now](uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink,
                                     const std::atomic<bool>* stop) -> install::Done {
        const auto r = http::range(target_now(), offset, length, sink, {}, stop);
        if (!r) return install::fail(r.error().error);
        return {};
    };
    const install::Done streamed = install::split_stream(
        from, size - from, connections, range,
        [&](const uint8_t* data, size_t n) {
            if (std::fwrite(data, 1, n, f) != n) return !(write_failed = true);
            got += n;
            progress(got);
            return true;
        },
        &s_stop);
    bool ok = streamed.has_value();
    if (!ok && why) *why = streamed.error();
    if (std::fclose(f) != 0 && ok) write_failed = true, ok = false;
    klog::debug("titledb", "pack {}: {} byte(s) written, {}", klog::url_label(url), got, ok ? "ok" : streamed.has_value() ? "write failed" : "stream failed");
    if (write_failed && why) *why = "cannot write the file";
    if (s_stop) {
        if (why) *why = "cancelled";
        return false;
    }
    // Nothing came: no ranges there, the whole file in one request.
    if (!ok && !got && !write_failed) {
        aurore::Logger::info("titledb: {} in one request ({})", klog::url_label(url), why ? *why : "");
        return whole();
    }
    return ok;
}

titledb::Net console_net()
{
    titledb::Net n;
    // A manifest, or a title list of tens of MB.
    n.save = [](const std::string& url, const std::string& path, uint64_t max, const std::function<void(uint64_t, uint64_t)>& progress,
                std::string* why) {
        return saved(http::download(url, path, (size_t)max, PACK_TIMEOUT,
                                    [progress](uint64_t done, uint64_t total) {
                                        if (progress && total) progress(done, total);
                                    },
                                    0, &s_stop),
                     why);
    };
    n.file = fetch_pack;
    n.free_space = []() -> uint64_t {
        paths::ensure_dir(root());
        struct statvfs fs;
        return statvfs(root().c_str(), &fs) == 0 ? (uint64_t)fs.f_bavail * fs.f_frsize : 0;
    };
    return n;
}
}   // namespace

void start()
{
    const std::vector<std::string> sources = config::get().title_sources;
    klog::info("titledb", "start: {} source(s)", sources.size());
    ui::in_background("titledb", [sources]() { reopen(sources); });
}

std::optional<titledb::Title> title(uint64_t id)
{
    const auto db = current();
    return db ? db->title(id) : std::nullopt;
}

void keep_ready(const std::vector<uint64_t>& ids)
{
    std::shared_ptr<const titledb::Database> db;
    {
        const std::lock_guard<std::mutex> g(s_lock);
        s_ready.insert(ids.begin(), ids.end());
        db = s_db;
    }
    if (db) warm(*db, ids);
}

std::vector<uint64_t> released(uint32_t from, uint32_t to, size_t max)
{
    const auto db = current();
    return db ? db->released(from, to, max) : std::vector<uint64_t>{};
}

bool icon(uint64_t id, std::vector<uint8_t>* bytes, std::string* ext)
{
    const auto db = current();
    return db && db->icon(id, bytes, ext);
}

std::vector<std::pair<uint64_t, std::string>> search(const std::string& query, size_t max)
{
    std::vector<std::pair<uint64_t, std::string>> out;
    const std::string                             q = library::fold(query);
    const auto                                    db = current();
    if (!db || q.empty() || !max) return out;
    std::map<uint64_t, std::string> found;   // a source before the next ones
    for (const titledb::Database::Source& s : db->sources()) {
        if (!s.titles) continue;
        s.titles->each_base_name([&](uint64_t id, const std::string& name) {
            if (!found.contains(id) && library::fold(name).find(q) != std::string::npos) found.emplace(id, name);
            return found.size() < max * 4;   // enough to sort and cut
        });
    }
    for (auto& [id, name] : found) out.emplace_back(id, name);
    library::sort_folded(out, [](const auto& r) -> const std::string& { return r.second; });
    if (out.size() > max) out.resize(max);
    return out;
}

const Status& status()
{
    return s_status;
}

void update()
{
    if (s_status.running) {
        klog::debug("titledb", "update asked while one runs: ignored");
        return;
    }
    const std::vector<std::string> sources = config::get().title_sources;
    klog::info("titledb", "update of {} source(s) starts", sources.size());
    s_status.running = true;
    s_status.error.clear();
    s_status.changed = false;
    s_status.source = 0;
    s_status.done = s_status.total = 0;
    s_stop = false;
    tell();
    ui::in_background("titledb update", [sources]() {
        const titledb::Net net = console_net();
        std::string        first;
        bool               changed = false;
        for (size_t i = 0; i < sources.size() && !s_stop && !ui::quitting(); i++) {
            aurore::sync([i]() {
                s_status.source = i;
                s_status.done = s_status.total = 0;
                tell();
            });
            std::string why;
            klog::debug("titledb", "source {}/{}: {}", i + 1, sources.size(), klog::url_label(sources[i]));
            const auto  out = titledb::update(sources[i], titledb::source_dir(root(), sources[i]), net,
                                              [last = 0.0](uint64_t done, uint64_t total) mutable {
                                                  // At most twice a second.
                                                  const double now = (double)aurore::getCPUTimeUsec() / 1e6;
                                                  if (now - last < 0.5 && done < total) return;
                                                  last = now;
                                                  aurore::sync([done, total]() {
                                                      s_status.done = done;
                                                      s_status.total = total;
                                                      tell();
                                                  });
                                              },
                                              &why);
            if (out == titledb::Outcome::Failed) {
                aurore::Logger::warning("titledb: {}: {}", klog::url_label(sources[i]), why);
                if (first.empty()) first = s_stop ? "cancelled" : why;
            }
            klog::info("titledb", "source {}/{}: {}", i + 1, sources.size(),
                       out == titledb::Outcome::Updated ? "updated" : out == titledb::Outcome::Failed ? "failed" : "current");
            changed |= out == titledb::Outcome::Updated;
        }
        if (changed) reopen(sources);
        aurore::sync([first, changed]() {
            s_status.running = false;
            s_status.error = first;
            s_status.changed = changed;
            if (!first.empty()) ui::notify(aurore::getStr("pulka/titledb/failed_toast", first), ui::Toast::Info);
            else ui::notify(changed ? "pulka/titledb/updated"_i18n : "pulka/titledb/current"_i18n, ui::Toast::Done);
            tell();
        });
    });
}

void stop()
{
    klog::info("titledb", "update cancelled");
    s_stop = true;
}

void sources_changed()
{
    const std::vector<std::string> sources = config::get().title_sources;
    klog::info("titledb", "sources changed: {} source(s)", sources.size());
    ui::in_background("titledb", [sources]() { reopen(sources); });
}

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

}   // namespace titledb_flow
