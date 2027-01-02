// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/library_icons.hpp"

#include <aurore.hpp>
#include <algorithm>
#include <cstring>
#include <deque>
#include <format>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <utility>

#include <webp/decode.h>

#include "action/info_prefs.hpp"
#include "action/titledb_flow.hpp"
#include "library/catalog.hpp"
#include "lantern_kit/servers.hpp"
#include "titledb/nlib.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/http.hpp"
#include "util/icon_cache.hpp"
#include "util/icon_decode.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace library_icons
{
namespace
{
constexpr size_t MAX_ICON = 1024 * 1024;
constexpr int    MAX_WEBP = 2048;   // a WebP with a longer side is not decoded

struct Job
{
    int                                         fit_w = 0, fit_h = 0;   // a cover (local()): its bounds, 0 for the picture as it is
    std::string                                 url;
    Done                                        done;
    uint64_t                                    title_id = 0;   // the game's: the title database's icon, then Nlib API's
    bool                                        online = false; // config nlib_api when it was asked
    std::vector<info_order::Source>             sources;        // where the icon is looked for, when it was asked
    std::string                                 server_url;     // a server's icon of the game ("" for none)
    std::shared_ptr<const std::vector<uint8_t>> own;            // the console's
    int                                         max_w = 0, max_h = 0;   // a picture (picture()): its bounds
};

// Pixels as the screens hold them; nullptr when there are none.
Picture held(Pixels pixels)
{
    if (pixels.empty()) return nullptr;
    return std::make_shared<const Pixels>(std::move(pixels));
}

// A WebP of MAX_WEBP a side at most (a title database's icons, a homebrew
// source's pictures: the kit decodes JPEG and PNG only), empty when it does
// not decode. Its size is read before its pixels.
Pixels webp(const uint8_t* data, size_t size)
{
    int w = 0, h = 0;
    if (!WebPGetInfo(data, size, &w, &h) || w <= 0 || h <= 0 || w > MAX_WEBP || h > MAX_WEBP) {
        klog::debug("icons", "not decoded: WebP of {} byte(s), {}x{}", size, w, h);
        return {};
    }
    const std::unique_ptr<uint8_t, decltype(&WebPFree)> rgba(WebPDecodeRGBA(data, size, &w, &h), &WebPFree);
    if (!rgba) {
        klog::debug("icons", "decode failed: WebP of {} byte(s), {}x{}", size, w, h);
        return {};
    }
    klog::verbose("icons", "decoded {} byte(s) (webp) to {}x{}", size, w, h);
    return { { rgba.get(), rgba.get() + (size_t)w * (size_t)h * 4 }, w, h };
}

// Off the UI thread: a JPEG, a PNG or a WebP (`ext` "webp", or its first
// bytes) decoded and made at most max_w × max_h (0: as it is), nullptr when it
// does not decode. The
// pixels held for a cover are the ones its view shows, not the file's: a
// 1024-pixel icon in a 144-pixel tile weighs 4 MB for nothing.
Picture decoded(const uint8_t* data, size_t size, int max_w, int max_h, const std::string& ext = "")
{
    if (!data || !size) return nullptr;
    const auto says = [&](size_t at, const char* four) { return std::memcmp(data + at, four, 4) == 0; };
    if (ext == "webp" || (size > 12 && says(0, "RIFF") && says(8, "WEBP"))) return held(icon_decode::fitted(webp(data, size), max_w, max_h));
    return held(icon_decode::decode(data, size, max_w, max_h));
}

Picture decoded(const std::string& bytes, int max_w, int max_h)
{
    return decoded((const uint8_t*)bytes.data(), bytes.size(), max_w, max_h);
}

// Decoded pictures kept (about 4 MB of pixels, 32 pictures at most): a cover
// shown again is not read, decoded and reduced again. Keys: the url and the
// bounds it was made at, or the title's id for local().
constexpr size_t MEMORY_ENTRIES = 32;
constexpr size_t MEMORY_BYTES = 4 * 1024 * 1024;
// The folder of fetched icons is brought under this size once per start.
constexpr size_t DISK_BYTES = 32 * 1024 * 1024;

icon_cache::Lru<Pixels>& memory()
{
    static icon_cache::Lru<Pixels> lru(MEMORY_ENTRIES, MEMORY_BYTES);
    return lru;
}

Picture remembered(const std::string& key)
{
    Picture hit = memory().get(key);
    klog::verbose("icons", "memory {}", hit ? "hit" : "miss");
    return hit;
}

Picture remember(const std::string& key, Picture picture)
{
    if (picture) memory().put(key, picture, picture->rgba.size());
    klog::verbose("icons", "memory put: {}",
                  picture ? std::format("{} byte(s)", picture->rgba.size()) : std::string("nothing"));
    return picture;
}

std::string key_of(const std::string& url, int max_w, int max_h)
{
    return url + "|" + std::to_string(max_w) + "x" + std::to_string(max_h);
}

std::mutex         s_lock;
std::deque<Job>    s_jobs;
bool               s_running = false;
std::set<uint64_t> s_unknown;   // the games Nlib API had no icon for (s_lock)

std::string dir()
{
    return paths::cache_dir() + "/library_icons";
}

std::string file_of(const std::string& url)
{
    Sha256 h;
    h.update(url);
    return dir() + "/" + h.hex().substr(0, 32) + ".img";
}

// Once a run, and only when it added icons to the folder: the oldest files go
// when it outgrew its bound. Looking at each file takes the console some 15 s
// for 800 of them: well after the start, and never in front of an icon.
constexpr long PRUNE_AFTER_MS = 60000;
std::once_flag s_prune_asked;

void prune_later()
{
    std::call_once(s_prune_asked, []() {
        aurore::sync([]() {
            aurore::delay(PRUNE_AFTER_MS, []() {
                ui::in_background("icon cache", []() {
                    const size_t gone = icon_cache::prune_dir(dir(), DISK_BYTES);
                    if (gone) aurore::Logger::debug("library: {} old icons removed from the cache", gone);
                    klog::debug("icons", "cache pruned to {} MB: {} old file(s) removed", DISK_BYTES / (1024 * 1024), gone);
                });
            });
        });
    });
}

// On the worker: the bytes at `url`, from the cache, else fetched (1 MB
// at most) and kept there; "" when none came.
std::string fetched(const std::string& url, const http::Headers& headers, const std::string& pin, int timeout)
{
    const std::string file = file_of(url);
    std::string       data;
    if (paths::read_file(file, data) && !data.empty()) {
        klog::verbose("icons", "disk cache hit: {} byte(s)", data.size());
        return data;
    }
    klog::verbose("icons", "disk cache miss, fetching (timeout {} s)", timeout);
    http::Response r;
    std::string    why;
    if (!http::request(url, headers, pin, &r, &why, MAX_ICON, timeout) || r.status != 200 || r.body.empty()) {
        aurore::Logger::debug("library: no icon from {} ({} {})", klog::url_label(url), r.status, why);
        klog::debug("icons", "no icon fetched: status {}, {}, {} byte(s)", r.status, why, r.body.size());
        return "";
    }
    klog::debug("icons", "icon fetched: {} byte(s)", r.body.size());
    ui::keep_copy("library icon", file, r.body);
    prune_later();
    return r.body;
}

// On the worker: the game's icon from Nlib API (a game it did not know left
// alone), nullptr when there is none.
Picture nlib_picture(const Job& job)
{
    const uint64_t    base = library::base_of(job.title_id);
    const std::string url = job.online ? titledb::nlib_icon_url(base) : "";
    if (url.empty()) {
        klog::verbose("icons", "{:016X}: Nlib API {}", job.title_id, job.online ? "has no url" : "off");
        return nullptr;
    }
    {
        std::lock_guard<std::mutex> hold(s_lock);
        if (s_unknown.contains(base)) {
            klog::verbose("icons", "{:016X}: known to have no Nlib icon", base);
            return nullptr;
        }
    }
    klog::verbose("icons", "{:016X}: asking Nlib API {}", base, klog::url_label(url));
    std::string data = fetched(url, {}, "", 10);
    if (data.empty()) {
        klog::debug("icons", "{:016X}: no Nlib icon, remembered", base);
        std::lock_guard<std::mutex> hold(s_lock);
        s_unknown.insert(base);
    }
    return decoded(data, job.fit_w, job.fit_h);
}

Picture own_picture(const Job& job)
{
    return job.own ? decoded(job.own->data(), job.own->size(), job.fit_w, job.fit_h) : nullptr;
}

// On the worker: the game's icon from the first of its sources that has one.
Picture local_picture_uncached(const Job& job)
{
    for (const info_order::Source source : job.sources) {
        Picture picture;
        switch (source) {
            case info_order::Source::Console: picture = own_picture(job); break;
            case info_order::Source::Database: {
                std::vector<uint8_t> bytes;
                std::string          ext;
                if (titledb_flow::icon(job.title_id, &bytes, &ext)) picture = decoded(bytes.data(), bytes.size(), job.fit_w, job.fit_h, ext);
                break;
            }
            case info_order::Source::Nlib: picture = nlib_picture(job); break;
            case info_order::Source::Server:
                if (!job.server_url.empty()) picture = decoded(fetched(job.server_url, {}, "", 15), job.fit_w, job.fit_h);
                break;
            case info_order::Source::Atlas: break;   // its covers: Home's last resort (tab/home_tab)
        }
        if (picture) {
            klog::verbose("icons", "{:016X}: icon from {}", job.title_id, info_order::word(source));
            return picture;
        }
    }
    // Turned off, the console still shows a game nothing else does.
    return own_picture(job);
}

// The same, kept in memory once decoded (a game with no icon is not: the
// title database may have it later, and s_unknown already spares Nlib API).
Picture local_picture(const Job& job)
{
    std::string from;
    for (const info_order::Source source : job.sources) from += std::string(info_order::word(source)) + ",";
    const std::string key = std::format("title:{:016X}:{}:{}:{}:{}x{}", job.title_id, from, job.server_url, job.own ? job.own->size() : 0,
                                        job.fit_w, job.fit_h);
    if (Picture hit = remembered(key)) return hit;
    return remember(key, local_picture_uncached(job));
}

// The servers' icons, by base title id: each server's, and all of them in the
// servers' order (UI thread).
std::map<std::string, std::map<uint64_t, std::string>> s_by_server;
std::map<uint64_t, std::string>                        s_served;

void ask(uint64_t title_id, std::shared_ptr<const std::vector<uint8_t>> own, Done done, int max_w, int max_h);

void drain()
{
    for (;;) {
        Job job;
        {
            std::lock_guard<std::mutex> hold(s_lock);
            if (s_jobs.empty() || ui::quitting()) {
                klog::verbose("icons", "worker ends: {} job(s) left, quitting {}", s_jobs.size(), ui::quitting());
                s_running = false;
                return;
            }
            job = std::move(s_jobs.front());
            s_jobs.pop_front();
        }
        Picture picture;
        klog::verbose("icons", "job: {}", job.max_w ? "picture" : "game icon");
        if (job.max_w) {
            const std::string key = key_of(job.url, job.max_w, job.max_h);
            picture = remembered(key);
            if (!picture) picture = remember(key, decoded(fetched(job.url, {}, "", 15), job.max_w, job.max_h));
        } else {
            picture = job.title_id ? local_picture(job) : nullptr;
        }
        aurore::sync([picture, done = std::move(job.done)]() { done(picture); });
    }
}

void queue(Job job)
{
    bool start = false;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        s_jobs.push_back(std::move(job));
        if (!s_running) start = s_running = true;
        klog::verbose("icons", "queued: {} job(s), worker {}", s_jobs.size(), start ? "started" : "running");
    }
    if (start) ui::in_background("library icons", drain);
}

void ask(uint64_t title_id, std::shared_ptr<const std::vector<uint8_t>> own, Done done, int max_w, int max_h)
{
    Job job;
    job.title_id = title_id;
    job.online = config::get().nlib_api;
    job.sources = info_order::of(info_order::Kind::Identity, info_prefs::now());
    if (const auto it = s_served.find(library::base_of(title_id)); it != s_served.end() && config::get().info_server) job.server_url = it->second;
    job.own = std::move(own);
    job.fit_w = max_w;
    job.fit_h = max_h;
    job.done = std::move(done);
    queue(std::move(job));
}
}   // namespace

bool show(aurore::Image* image, const Picture& picture)
{
    if (!image || !picture) return false;
    image->setImageFromRGBA(picture->rgba.data(), picture->width, picture->height);
    return true;
}

void local(uint64_t title_id, Done done, int max_w, int max_h)
{
    if (!title_id) return;
    klog::verbose("icons", "local icon asked: {:016X}", title_id);
    ask(title_id, nullptr, std::move(done), max_w, max_h);
}

void cover(uint64_t title_id, std::shared_ptr<const std::vector<uint8_t>> own, Done done, int max_w, int max_h)
{
    if (!own) return local(title_id, std::move(done), max_w, max_h);
    const auto sources = info_order::of(info_order::Kind::Identity, info_prefs::now());
    // The console first: at once, without waiting behind the fetches.
    if (!sources.empty() && sources.front() == info_order::Source::Console)
        return decode(own, [title_id, done = std::move(done), max_w, max_h](const Picture& p) {
            if (p) done(p);
            else local(title_id, done, max_w, max_h);
        }, max_w, max_h);
    ask(title_id, std::move(own), std::move(done), max_w, max_h);
}

void offer(const std::string& server_id, const std::vector<library::Item>& items)
{
    std::map<uint64_t, std::string>& theirs = s_by_server[server_id];
    theirs.clear();
    for (const library::Item& item : items)
        if (item.title_id && !item.icon_url.empty()) theirs.emplace(library::base_of(item.title_id), item.icon_url);
    std::map<uint64_t, std::string> all;
    for (const lantern_kit::Server& server : lantern_kit::load_servers()) {
        const auto it = s_by_server.find(server.id);
        if (it != s_by_server.end()) all.insert(it->second.begin(), it->second.end());   // the first server's stays
    }
    s_served = std::move(all);
    klog::debug("icons", "{} server icon(s) known", s_served.size());
}

void picture(const std::string& url, int max_w, int max_h, Done done)
{
    if (url.empty() || max_w <= 0 || max_h <= 0) {
        klog::verbose("icons", "picture refused: url {}, bounds {}x{}", url.empty() ? "empty" : "set", max_w, max_h);
        return;
    }
    klog::verbose("icons", "picture asked, bounds {}x{}", max_w, max_h);
    Job job;
    job.url = url;
    job.max_w = max_w;
    job.max_h = max_h;
    job.done = std::move(done);
    queue(std::move(job));
}

void cached(const std::string& url, const Done& done, int max_w, int max_h)
{
    if (url.empty()) {
        klog::verbose("icons", "cached: empty url");
        done(nullptr);
        return;
    }
    const std::string file = file_of(url);
    const std::string key = key_of(url, max_w, max_h);
    ui::in_background("cached icon", [file, key, done, max_w, max_h]() {
        Picture picture = remembered(key);
        if (!picture) {
            std::string data;
            if (!paths::read_file(file, data)) {
                klog::verbose("icons", "cached: no file on disk");
                data.clear();
            }
            picture = remember(key, decoded(data, max_w, max_h));
        }
        aurore::sync([picture, done]() { done(picture); });
    });
}

void decode(std::shared_ptr<const std::vector<uint8_t>> bytes, Done done, int max_w, int max_h)
{
    if (!bytes) {
        klog::verbose("icons", "decode: no bytes");
        done(nullptr);
        return;
    }
    aurore::async([bytes = std::move(bytes), done = std::move(done), max_w, max_h]() {
        aurore::sync([picture = decoded(bytes->data(), bytes->size(), max_w, max_h), done]() { done(picture); });
    });
}

void drop_pending()
{
    std::lock_guard<std::mutex> hold(s_lock);
    const size_t before = s_jobs.size();
    std::erase_if(s_jobs, [](const Job& j) { return !j.max_w; });
    klog::debug("icons", "pending jobs dropped: {} of {}", before - s_jobs.size(), before);
}

}   // namespace library_icons
