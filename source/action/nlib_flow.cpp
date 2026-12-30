// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/nlib_flow.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <aurore.hpp>
#include <aurore/cadran/ui/live_prefs.hpp>
#include <ctime>
#include <deque>
#include <mutex>
#include <set>
#include <sys/stat.h>

#include "action/info_prefs.hpp"
#include "action/titledb_flow.hpp"
#include "lantern_kit/servers.hpp"
#include "library/catalog.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/http.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/cache_purge.hpp"
#include "util/paths.hpp"

namespace nlib_flow
{
namespace
{
constexpr time_t KEEP = 7 * 24 * 3600;   // a game's details, kept this long
constexpr size_t TELL_EVERY = 8;         // facts told to the listeners a few at a time

std::mutex         s_lock;
std::set<uint64_t> s_unknown;   // the games Nlib API did not know (s_lock)
std::deque<uint64_t> s_queue;   // enrich()'s games, not asked yet (s_lock)
bool               s_running = false;   // enrich()'s worker (s_lock)
std::string        s_language;          // its language (s_lock)

// On the UI thread.
library::FactsBook                    s_book;
bool                                  s_dirty = false;   // facts not written yet
bool                                  s_newer = false;   // facts.json is a newer build's: never written over
size_t                                s_untold = 0;      // facts the listeners were not told of
Listeners                            s_listeners;
// The servers' sheets: the catalogue being offered, each server's, and all of
// them together in the servers' order.
library::FactsBook                                s_offering;
std::map<std::string, library::FactsBook>         s_by_server;
library::FactsBook                                s_served;
uint32_t                                          s_generation = 0;

std::string dir()
{
    return paths::data_dir() + "/nlib";
}

std::string book_file()
{
    return dir() + "/facts.json";
}

// cache_dir()/nlib/<title id>-<language>-2.json (2: the fields asked since
// the facts are kept).
std::string file_of(uint64_t base, const std::string& language)
{
    return std::format("{}/nlib/{:016X}-{}-2.json", paths::cache_dir(), base, language);
}

bool fresh(const std::string& file)
{
    struct stat st;
    return ::stat(file.c_str(), &st) == 0 && std::time(nullptr) - st.st_mtime < KEEP;
}

bool is_unknown(uint64_t base)
{
    std::lock_guard<std::mutex> hold(s_lock);
    return s_unknown.contains(base);
}

// On the worker: the details, from the cache while it is fresh, else from
// Nlib API (kept when they read); nullptr when none came. `offline`: set
// when the network failed (not a game it does not know).
std::shared_ptr<const titledb::Details> fetch(uint64_t base, const std::string& language, bool* offline = nullptr)
{
    const std::string file = file_of(base, language);
    auto              d = std::make_shared<titledb::Details>();
    std::string       text;
    if (fresh(file) && paths::read_file(file, text) && titledb::parse_nlib_details(text, base, d.get())) {
        klog::verbose("nlib", "details {:016X} ({}): cache hit, {} byte(s)", base, language, text.size());
        return d;
    }
    klog::verbose("nlib", "details {:016X} ({}): cache {}", base, language,
                  fresh(file) ? "unreadable" : "missing or stale");
    const auto     t_start = std::chrono::steady_clock::now();
    http::Response r;
    std::string    why;
    if (!http::request(titledb::nlib_details_url(base, language), {}, "", &r, &why, titledb::NLIB_MAX_DETAILS, 10) ||
        r.status != 200 || !titledb::parse_nlib_details(r.body, base, d.get())) {
        aurore::Logger::debug("nlib: no details for {:016X} ({} {})", base, r.status, why);
        klog::debug("nlib", "details {:016X}: no answer, status {}, {} ({} ms)", base, r.status, why,
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
        // A game it does not know; a failure of the network is tried again.
        if (r.status == 404) {
            std::lock_guard<std::mutex> hold(s_lock);
            s_unknown.insert(base);
            klog::debug("nlib", "{:016X}: unknown to Nlib API, {} unknown now", base, s_unknown.size());
        } else if (offline) {
            klog::warn("nlib", "network failed on {:016X}: the queue stops", base);
            *offline = true;
        }
        return nullptr;
    }
    klog::debug("nlib", "details {:016X} ({}): {} byte(s) in {} ms", base, language, r.body.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    ui::keep_copy("nlib", file, r.body);
    return d;
}

void tell()
{
    klog::verbose("nlib", "listeners told ({} new fact(s))", s_untold);
    s_untold = 0;
    s_listeners.notify();
}

// The facts written, off the UI thread.
void save()
{
    if (!s_dirty || s_newer) {
        klog::verbose("nlib", "facts not saved: dirty {}, newer file {}", s_dirty, s_newer);
        return;
    }
    s_dirty = false;
    auto text = std::make_shared<std::string>(s_book.to_json());
    klog::debug("nlib", "facts saved: {} byte(s)", text->size());
    ui::in_background("nlib facts", [text]() {
        // Facts fetched again when lost: logged, not said.
        ui::keep_copy("nlib facts", book_file(), *text);
    });
}

// On the UI thread: a game's details kept as its facts.
void keep(uint64_t base, const titledb::Details& d)
{
    library::Facts f;
    f.name = d.name;
    f.publisher = d.publisher;
    f.developer = d.developer;
    f.release_date = library::date_of(d.release_date);
    f.categories = d.categories;
    f.languages = d.languages;
    f.rating = d.rating;
    f.players = d.players;
    f.demo = d.demo;
    f.nsu_id = d.nsu_id;
    if (!s_book.put(base, std::move(f))) {
        klog::verbose("nlib", "facts {:016X}: nothing new", base);
        return;
    }
    klog::verbose("nlib", "facts {:016X} kept", base);
    s_dirty = true;
    if (++s_untold >= TELL_EVERY) tell();
}

// enrich()'s worker: one game after the other, until none is left or the
// network fails.
void drain()
{
    const auto t_start = std::chrono::steady_clock::now();
    size_t     asked = 0, got = 0;
    for (;;) {
        uint64_t    base = 0;
        std::string language;
        {
            std::lock_guard<std::mutex> hold(s_lock);
            if (s_queue.empty() || ui::quitting()) {
                klog::debug("nlib", "drain ends: {} of {} game(s) read, {} left, quitting {}", got, asked,
                            s_queue.size(),
                            ui::quitting());
                s_running = false;
                break;
            }
            base = s_queue.front();
            s_queue.pop_front();
            language = s_language;
            if (s_unknown.contains(base)) {
                klog::verbose("nlib", "drain: {:016X} skipped, unknown", base);
                continue;
            }
        }
        bool offline = false;
        asked++;
        auto d = fetch(base, language, &offline);
        if (d) got++;
        if (d) aurore::sync([base, d]() { keep(base, *d); });
        if (offline) {
            std::lock_guard<std::mutex> hold(s_lock);
            s_queue.clear();
        }
    }
    klog::info("nlib", "facts read: {} of {} game(s) in {} ms", got, asked,
               std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    // Done: the listeners told of the rest, the facts written.
    aurore::sync([]() {
        if (s_untold) tell();
        save();
    });
}
// Whether a game needs no asking: Nlib API's facts are kept, or a server says
// them and the user did not put Nlib API before the servers.
bool answered(uint64_t base)
{
    if (s_book.find(base)) return true;
    const info_order::Prefs prefs = info_prefs::now();
    const bool nlib_first = !prefs.order.empty() && info_order::before(info_order::Kind::Text, info_order::Source::Nlib, info_order::Source::Server, prefs);
    return prefs.server && !nlib_first && s_served.find(base);
}
}   // namespace

void start()
{
    klog::debug("nlib", "start: reading the facts");
    ui::in_background("nlib facts", []() {
        // The details past their week are never read again: removed.
        const size_t old = cache_purge::purge(paths::cache_dir() + "/nlib", ".json", KEEP, std::time(nullptr));
        if (old) aurore::Logger::debug("nlib: {} details past their week removed", old);
        klog::debug("nlib", "{} cached detail(s) past their week removed", old);
        auto        book = std::make_shared<library::FactsBook>();
        std::string text;
        const bool  newer = paths::read_file(book_file(), text) && library::FactsBook::newer(text);
        if (newer) {
            klog::warn("nlib", "{} is from a newer Pulka, left as it is", book_file());
            aurore::Logger::warning("nlib: {} is from a newer Pulka, left as it is", book_file());
        } else if (!text.empty() && !book->from_json(text)) {
            klog::warn("nlib", "{} not read ({} byte(s))", book_file(), text.size());
            aurore::Logger::warning("nlib: {} not read", book_file());
        }
        klog::info("nlib", "facts file read: {} byte(s)", text.size());
        aurore::sync([book, newer]() {
            s_newer = newer;
            // Facts that came meanwhile stay: they are newer.
            s_book.add_missing(*book);
            tell();
        });
    });
}

void details(uint64_t title_id, std::function<void(std::shared_ptr<const titledb::Details>)> done)
{
    const uint64_t base = library::base_of(title_id);
    if (!config::get().nlib_api || titledb::nlib_details_url(base, "en").empty() || is_unknown(base)) {
        klog::debug("nlib", "details {:016X}: not asked (API off {}, unknown {})", base, !config::get().nlib_api,
                    is_unknown(base));
        return done(nullptr);
    }
    klog::debug("nlib", "details {:016X} asked", base);
    const std::string language = titledb::nlib_language(live_prefs::locale());
    ui::in_background("nlib details", [base, language, done]() {
        auto d = fetch(base, language);
        aurore::sync([base, d, done]() {
            klog::debug("nlib", "details {:016X}: {}", base, d ? "found" : "none");
            if (d) {
                keep(base, *d);
                if (s_untold) tell();
                save();
            }
            done(d);
        });
    });
}

const library::FactsBook& book()
{
    return s_book;
}

library::Facts facts(uint64_t title_id)
{
    const uint64_t base = library::base_of(title_id);
    library::Facts f;
    for (const info_order::Source source : info_order::of(info_order::Kind::Text, info_prefs::now())) {
        const library::FactsBook& from = source == info_order::Source::Nlib ? s_book : s_served;
        if (const library::Facts* known = from.find(base)) library::fill_facts(f, *known);
    }
    if (f.publisher.empty() || !f.release_date)
        if (const auto t = titledb_flow::title(base)) {
            if (f.publisher.empty()) f.publisher = t->publisher;
            if (!f.release_date) f.release_date = t->release_date;
        }
    return f;
}

bool known(uint64_t title_id)
{
    const uint64_t base = library::base_of(title_id);
    const info_order::Prefs prefs = info_prefs::now();
    return (prefs.nlib && s_book.find(base)) || (prefs.server && s_served.find(base));
}

std::string name_of(uint64_t title_id)
{
    const library::Facts* f = s_book.find(library::base_of(title_id));
    return f ? f->name : std::string();
}

void offer(uint64_t base, library::Facts facts)
{
    if (facts.publisher.empty() && !facts.release_date && facts.categories.empty()) {
        klog::verbose("nlib", "offer {:016X}: empty facts", base);
        return;
    }
    if (s_offering.fill(base, std::move(facts))) klog::verbose("nlib", "offer {:016X}: facts taken", base);
}

void offered(const std::string& server_id)
{
    s_by_server[server_id] = std::move(s_offering);
    s_offering = {};
    library::FactsBook all;
    size_t             servers = 0;
    for (const lantern_kit::Server& server : lantern_kit::load_servers()) {
        const auto it = s_by_server.find(server.id);
        if (it == s_by_server.end()) continue;
        all.add_missing_fields(it->second);
        servers++;
    }
    s_served = std::move(all);
    klog::debug("nlib", "offers done: {} game(s) from {} server(s)", s_served.size(), servers);
    tell();
}

void changed()
{
    klog::info("nlib", "information sources changed: the lists told");
    s_generation++;
    tell();
}

uint32_t generation()
{
    return s_generation;
}

void enrich(const std::vector<uint64_t>& title_ids)
{
    if (!config::get().nlib_api) {
        klog::debug("nlib", "enrich: API off, {} title(s) ignored", title_ids.size());
        return;
    }
    std::vector<uint64_t> wanted;
    for (uint64_t id : title_ids) {
        const uint64_t base = library::base_of(id);
        if (titledb::nlib_details_url(base, "en").empty() || answered(base)) continue;
        if (!std::ranges::contains(wanted, base)) wanted.push_back(base);
    }
    bool start_worker = false;
    {
        std::lock_guard<std::mutex> hold(s_lock);
        s_queue.assign(wanted.begin(), wanted.end());
        s_language = titledb::nlib_language(live_prefs::locale());
        if (!s_queue.empty() && !s_running) start_worker = s_running = true;
        klog::debug("nlib", "enrich: {} title(s) -> {} to ask ({}), language {}, worker {}", title_ids.size(),
                    s_queue.size(),
                    wanted.size(), s_language, start_worker ? "started" : s_running ? "running" : "idle");
    }
    if (start_worker) ui::in_background("nlib facts", drain);
}

// An English word in the language Pulka speaks: its key under `group`, the word itself without one.
static std::string word_name(const char* group, const std::string& word)
{
    std::string key = group;
    for (char c : word)
        key += (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) ? c : '_';
    const std::string s = aurore::getStr(key);
    return s.empty() || s == key ? word : s;
}

std::string genre_name(const std::string& genre)
{
    return word_name("pulka/genres/", genre);
}

std::string theme_name(const std::string& theme)
{
    // IGDB spells one out: "4X (explore, expand, exploit, and exterminate)"
    return word_name("pulka/themes/", theme.starts_with("4X") ? "4X" : theme);
}

bool waiting(uint64_t title_id)
{
    const uint64_t base = library::base_of(title_id);
    return config::get().nlib_api && !titledb::nlib_details_url(base, "en").empty() && !answered(base) && !is_unknown(base);
}

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

}   // namespace nlib_flow
