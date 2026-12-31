// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/popular_flow.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <string>

#include <aurore.hpp>

#include "action/insights_index.hpp"
#include "action/notices.hpp"
#include "core/sim_env.h"
#include "library/atlas.hpp"
#include "library/fetch_progress.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/http.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace popular_flow
{

namespace
{
// The Switch's files, in Atlas' platforms/switch/ folder.
constexpr const char* BASE = "https://cdn.jsdelivr.net/gh/boreale-labs/Atlas@data/";
constexpr const char* FOLDER = "platforms/switch/";
constexpr size_t      MAX_BYTES = 4 * 1024 * 1024;
constexpr long        KEEP = 24 * 3600;   // fetched again a day after

// One of Atlas' files: the book read from it, the newest kept. Its
// name is the one cached (and shipped, when `shipped`); in Atlas it is in FOLDER.
template <typename Book>
struct File
{
    const char*                 name;
    bool                        shipped;
    std::shared_ptr<const Book> book = std::make_shared<Book>();
    bool                        optional = false;   // not published yet: its absence is no failure

    std::string cached() const { return paths::cache_dir() + "/" + name; }
    std::string published() const { return std::string(FOLDER) + name; }
};

// popular.json and games.json ship (the charts and the names of the
// games nothing else names, offline); similar.json (megabytes) and
// editions.json are only fetched.
File<library::PopularBook> s_popular{ "popular.json", true };
File<library::SignalBook>  s_signals{ "games.json", true };
File<library::SimilarBook> s_similar{ "similar.json", false };
File<library::EditionBook> s_editions{ "editions.json", false };
File<library::UpcomingBook> s_upcoming{ "upcoming.json", false };
File<library::ReachBook>    s_reach{ "reach.json", false };
File<library::AlsoBook>     s_also{ "also.json", false };
File<library::DatesBook>    s_dates{ "dates.json", false, std::make_shared<library::DatesBook>(), true };
Listeners                            s_listeners;
Listeners                            s_status;           // the fetch itself, for Preferences' line
bool                                 s_fetching = false;
Progress                             s_progress;         // of the fetch going on
std::vector<std::string>             s_failed;           // the files the last fetch did not get

void tell()
{
    s_listeners.notify();
}

template <typename Book>
std::shared_ptr<Book> parse(const std::string& text)
{
    auto book = std::make_shared<Book>();
    return book->from_json(text) ? book : nullptr;
}

template <typename Book>
std::shared_ptr<Book> read(const std::string& path)
{
    std::string text;
    if (!paths::read_file(path, text)) {
        klog::verbose("popular", "cache read: {} not readable", path);
        return nullptr;
    }
    auto book = parse<Book>(text);
    klog::verbose("popular", "cache read: {} {} bytes, {}", path, text.size(), book ? "parsed" : "not a valid file");
    return book;
}

// On the UI thread: `book` in place of the one known, when it is newer.
template <typename Book>
bool offer(File<Book>& file, std::shared_ptr<const Book> book)
{
    if (!book || !book->size() || book->generated() < file.book->generated()) {
        klog::verbose("popular", "offer {}: turned away ({})", file.name,
                      !book ? "none" : !book->size() ? "empty" : "older than the one known");
        return false;
    }
    klog::debug("popular", "offer {}: kept, {} entries, made {} (was {})", file.name, book->size(), book->generated(),
                file.book->size() ? file.book->generated() : std::string("none"));
    file.book = std::move(book);
    return true;
}

// On a worker: the file shipped with Pulka, if it is one, and the cached
// one, offered; neither there, the book stays empty.
template <typename Book>
void load(File<Book>& file)
{
    const auto                  t0 = std::chrono::steady_clock::now();
    std::shared_ptr<const Book> cached = read<Book>(file.cached());
    std::shared_ptr<const Book> shipped;
    std::string                 text;
    // PULKA_SIM_NO_SHIPPED_ATLAS (the desktop smoke test's "atlas" scenario): the demo's files are older than the
    // shipped ones, so they would be turned away: the shipped ones are not read.
    if (file.shipped && !sim_env_flag("PULKA_SIM_NO_SHIPPED_ATLAS") && paths::read_file(std::string(AURORE_ASSET("data/")) + file.name, text)) {
        // The cached one made the same day or later: the shipped one would be
        // turned away by offer(), so its megabyte of JSON is not parsed. Its
        // day is read from its first bytes; not found there, it is parsed.
        const std::string day = library::atlas_day_at_head(text);
        const bool parse_it = day.empty() || !cached || !cached->size() || cached->generated() < day;
        klog::debug("popular", "load {}: shipped {} bytes, day '{}', {}", file.name, text.size(), day,
                    parse_it ? "parsed" : "skipped, the cached one is as new");
        if (parse_it) shipped = parse<Book>(text);
    } else {
        klog::verbose("popular", "load {}: no shipped file used (shipped={})", file.name, file.shipped);
    }
    klog::debug("popular", "load {}: cached={} shipped={} in {} ms", file.name, cached ? cached->size() : 0,
                shipped ? shipped->size() : 0,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    aurore::sync([&file, shipped, cached]() {
        const bool a = offer(file, shipped);
        const bool b = offer(file, cached);
        if (a || b) tell();
    });
}

// The bytes of a file received so far, from the worker.
using Received = std::function<void(uint64_t)>;

// On a worker: the newest of a file, kept when it reads; false when it did not come.
template <typename Book>
bool fetch(File<Book>& file, const Received& received)
{
    const auto     t0 = std::chrono::steady_clock::now();
    http::Response r;
    std::string    why;
    http::Call     get;
    get.progress = [&received](uint64_t done, uint64_t) { received(done); };
    klog::debug("popular", "fetch {}: GET {} (max {} bytes)", file.published(),
                klog::url_label(std::string(BASE) + file.published()), MAX_BYTES);
    if (!http::call(std::string(BASE) + file.published(), get, {}, "", &r, &why, MAX_BYTES, 30) || r.status != 200) {
        if (file.optional && r.status == 404) {
            klog::debug("popular", "fetch {}: not published yet", file.published());
            return true;
        }
        aurore::Logger::debug("insights data: {} not fetched ({} {})", file.published(), r.status, why);
        klog::warn("popular", "fetch {}: failed, status {} ({})", file.published(), r.status, why);
        return false;
    }
    klog::debug("popular", "fetch {}: {} bytes in {} ms", file.published(), r.body.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    std::shared_ptr<const Book> book = parse<Book>(r.body);
    if (!book) {
        aurore::Logger::warning("insights data: the fetched {} is not one", file.published());
        klog::warn("popular", "fetch {}: {} bytes do not parse, dropped", file.published(), r.body.size());
        return false;
    }
    ui::keep_copy("insights data", file.cached(), r.body);
    aurore::Logger::info("insights data: {}, {} games, made {}", file.published(), book->size(), book->generated());
    aurore::sync([&file, book]() {
        if (offer(file, book)) tell();
    });
    return true;
}

// A file to download: what the index says it weighs, and how to get it.
struct Wanted
{
    const char*                          name;
    uint64_t                             size;
    std::function<bool(const Received&)> get;
};

// One the index says is unchanged is not downloaded again.
template <typename Book>
void plan(File<Book>& file, std::vector<Wanted>& wanted)
{
    if (insights_index::unchanged(file.published(), file.cached())) {
        klog::debug("popular", "fetch {}: unchanged by the index, kept", file.published());
        return;
    }
    // One Atlas does not publish yet: not asked for while its index does not list it.
    if (file.optional && insights_index::unlisted(file.published())) {
        klog::debug("popular", "fetch {}: not in the index yet", file.published());
        return;
    }
    wanted.push_back({ file.name, insights_index::size(file.published()),
                       [&file](const Received& received) { return fetch(file, received); } });
}

// What the bell says of a fetch: that the data came in, or that some of it did not. Nothing for one that
// had nothing to download, but that the last failure is over.
void tell_bell(size_t downloaded, bool failed)
{
    constexpr const char* ID = "atlas_data";
    if (failed) {
        notices::set(ID, notices::Level::Info, "pulka/notices/atlas_failed"_i18n, "pulka/notices/atlas_failed_detail"_i18n,
                     "pulka/titledb/atlas_refresh"_i18n, []() { refresh(); });
        return;
    }
    if (!downloaded) {
        if (!s_failed.empty()) notices::resolved(ID);
        return;
    }
    const std::string day = s_popular.book->generated();
    notices::set(ID, notices::Level::Info, "pulka/notices/atlas_updated"_i18n,
                 day.empty() ? std::string() : aurore::getStr("pulka/notices/atlas_updated_detail", ui::day_text(day)),
                 "", nullptr, day);
}

// On the UI thread: the fetch over, with the files it did not get of the `asked` ones.
void over(std::vector<std::string> failed, size_t asked)
{
    tell_bell(asked - failed.size(), !failed.empty());
    s_fetching = false;
    s_progress = {};
    s_failed = std::move(failed);
    s_status.notify();
}

// Every file that changed, one after the other, then the fetch over.
void fetch_all()
{
    klog::info("popular", "fetching Atlas data files");
    const auto          t0 = std::chrono::steady_clock::now();
    std::vector<Wanted> wanted;
    plan(s_popular, wanted);
    plan(s_signals, wanted);
    plan(s_similar, wanted);
    plan(s_editions, wanted);
    plan(s_upcoming, wanted);
    plan(s_reach, wanted);
    plan(s_also, wanted);
    plan(s_dates, wanted);
    std::vector<uint64_t> sizes;
    for (const Wanted& w : wanted) sizes.push_back(w.size);
    library::FetchProgress   progress(std::move(sizes));
    std::vector<std::string> failed;
    Progress                 told;
    // The line is told only when what it shows changes: the percentage, or a tenth of a megabyte.
    const auto report = [&progress, &told]() {
        const Progress now{ progress.percent(), progress.bytes() };
        if (now.percent == told.percent && now.bytes * 10 / (1024 * 1024) == told.bytes * 10 / (1024 * 1024)) return;
        told = now;
        aurore::sync([now]() {
            s_progress = now;
            s_status.notify();
        });
    };
    report();
    for (const Wanted& w : wanted) {
        const bool ok = w.get([&progress, &report](uint64_t bytes) {
            progress.received(bytes);
            report();
        });
        if (!ok) failed.emplace_back(w.name);
        progress.next();
        report();
    }
    klog::info("popular", "Atlas data fetch over in {} ms, {} of {} files not fetched",
               std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(),
               failed.size(), wanted.size());
    aurore::sync([failed, asked = wanted.size()]() { over(failed, asked); });
}
}   // namespace

void start()
{
    // PULKA_SIM_NO_ATLAS (the desktop smoke test): nothing fetched, so the screens come from the files at hand.
    const bool online = config::get().popular_online && !sim_env_flag("PULKA_SIM_NO_ATLAS");
    s_fetching = online;
    klog::debug("popular", "start: online={} (popular_online={})", online, config::get().popular_online);
    ui::in_background("insights data", [online]() {
        load(s_popular);
        load(s_signals);
        load(s_similar);
        load(s_editions);
        load(s_upcoming);
        load(s_reach);
        load(s_also);
        load(s_dates);
        long oldest = -1;
        // The oldest cached file decides; a missing one is as old as can be.
        for (const std::string& file : { s_popular.cached(), s_signals.cached(), s_similar.cached() }) {
            const long age = insights_index::age(file);
            oldest = std::max(oldest, age < 0 ? KEEP + 1 : age);
        }
        klog::debug("popular", "start: oldest cached file {} s (keep {} s), {}", oldest, KEEP,
                    online && oldest > KEEP ? "fetching" : "no fetch");
        if (online && oldest > KEEP) fetch_all();
        else aurore::sync([]() { over({}, 0); });
    });
}

void refresh()
{
    if (s_fetching || !config::get().popular_online || sim_env_flag("PULKA_SIM_NO_ATLAS")) {
        klog::debug("popular", "refresh: skipped (fetching={}, online={})", s_fetching, config::get().popular_online);
        return;
    }
    klog::info("popular", "refresh requested");
    s_fetching = true;
    s_status.notify();
    ui::in_background("insights data", []() {
        insights_index::forget();
        fetch_all();
    });
}

library::Renown of(uint64_t base_id)
{
    return s_popular.book->of(base_id);
}

int share_below(int score)
{
    return s_popular.book->share_below(score);
}

std::vector<std::pair<std::string, std::string>> status()
{
    auto day = [](const auto& file) { return std::make_pair(std::string(file.name), file.book->size() ? file.book->generated() : std::string()); };
    return { day(s_popular), day(s_signals), day(s_similar), day(s_editions), day(s_upcoming), day(s_reach), day(s_also) };
}

bool fetching()
{
    return s_fetching;
}

Progress progress()
{
    return s_progress;
}

const std::vector<std::string>& failed()
{
    return s_failed;
}

int listen_status(std::function<void()> changed)
{
    return s_status.listen(std::move(changed));
}

void unlisten_status(int id)
{
    s_status.unlisten(id);
}

size_t size()
{
    return s_popular.book->size();
}

std::string popular_day()
{
    return s_popular.book->generated();
}

std::string name_of(uint64_t base_id)
{
    const library::GameSignals* g = s_signals.book->find(base_id);
    return g ? g->name : std::string();
}

std::shared_ptr<const library::SignalBook> signals()
{
    return s_signals.book;
}

std::shared_ptr<const library::SimilarBook> similar()
{
    return s_similar.book;
}

std::shared_ptr<const library::EditionBook> editions()
{
    return s_editions.book;
}

std::shared_ptr<const library::UpcomingBook> upcoming()
{
    return s_upcoming.book;
}

std::shared_ptr<const library::ReachBook> reach()
{
    return s_reach.book;
}

std::shared_ptr<const library::DatesBook> dates()
{
    return s_dates.book;
}

std::shared_ptr<const library::AlsoBook> also()
{
    return s_also.book;
}

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

}   // namespace popular_flow
