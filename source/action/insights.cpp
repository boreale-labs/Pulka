// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/shown_kinds_text.hpp"
#include "util/config.hpp"
#include "action/info_prefs.hpp"
#include "action/insights.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <map>
#include <set>
#include <unordered_map>
#include <utility>

#include <aurore.hpp>

#include "action/changes_flow.hpp"
#include "action/dev_build_flow.hpp"
#include "action/download_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/titledb_flow.hpp"
#include "action/not_interested.hpp"
#include "action/wish_sync_flow.hpp"
#include "action/wishlist.hpp"
#include "library/installed.hpp"
#include "library/rows.hpp"
#include "library/seen.hpp"
#include "lantern_kit/servers.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;

namespace insights
{

namespace
{
constexpr size_t   ROW = 12;              // games in a row
constexpr uint32_t ADDED_DAYS = 30;       // "new on your servers": first seen in the last month
constexpr uint64_t IDLE_S = 90 * 86400;   // a game not played for three months
constexpr uint64_t IDLE_SIZE = 1000000000;   // and taking 1 GB or more

std::shared_ptr<const Snapshot>      s_now = std::make_shared<Snapshot>();
Listeners                            s_listeners;
bool                                 s_started = false;
int                                  s_opened = 0;        // the title databases' openings seen
std::shared_ptr<const library_flow::Loaded> s_servers;         // the servers' games make() shows: their titles are in memory
bool                                 s_readying = false;  // the next ones' being read
bool                                 s_pending = false;   // a make() asked for the next frame

// One cover a game in a row (editions.json): the game itself when the row
// has it, else the first of its editions.
template <typename T, typename IdOf>
void one_per_game(std::vector<T>& row, const library::EditionBook& editions, IdOf id_of)
{
    std::set<uint64_t> games;
    for (const T& x : row)
        if (editions.game_of(id_of(x)) == id_of(x)) games.insert(id_of(x));
    std::set<uint64_t> kept;
    std::vector<T>     out;
    for (T& x : row) {
        const uint64_t id = id_of(x), game = editions.game_of(id);
        if ((id != game && games.contains(game)) || !kept.insert(game).second) continue;
        out.push_back(std::move(x));
    }
    row = std::move(out);
}
std::set<std::string>                s_tried;             // the servers whose catalogue was asked in this run
std::set<std::string>                s_noted;             // and noted in the seen book
std::string                          s_jobs_key;          // the downloads, as last made
library::SeenBook                    s_seen;
bool                                 s_seen_read = false;
// seen.json is a newer build's: the book kept in memory only.
bool                                 s_seen_newer = false;

std::string seen_file()
{
    return paths::data_dir() + "/seen.json";
}

// Today, the console's clock, as YYYYMMDD; and `days` from it.
uint32_t day_of(std::time_t t)
{
    std::tm local{};
    localtime_r(&t, &local);
    return (uint32_t)((local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday);
}

uint32_t today(long days = 0)
{
    return day_of((std::time_t)dev_build_flow::now() + days * 86400);
}

uint32_t date_of(const library::Title& t)
{
    return nlib_flow::facts(t.id).release_date;
}

// The catalogues read in this run, the servers' order.
std::vector<std::shared_ptr<const library_flow::Loaded>> catalogues()
{
    std::vector<std::shared_ptr<const library_flow::Loaded>> out;
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (auto l = library_flow::loaded(s.id)) out.push_back(std::move(l));
    return out;
}

void tell()
{
    s_listeners.notify();
}

// The seen book written, off the UI thread.
void save_seen()
{
    if (s_seen_newer) {
        klog::warn("insights", "seen.json not saved: the file is from a newer build");
        return;
    }
    klog::debug("insights", "seen.json save queued");
    ui::save_later("seen", seen_file(), s_seen.to_json());
}

// A catalogue read for the first time in this run: its games noted.
void note_seen(const library_flow::Loaded& l)
{
    if (!s_seen_read || !s_noted.insert(l.server.id).second) return;
    std::vector<uint64_t> ids;
    ids.reserve(l.titles.size());
    for (const library::Title& t : l.titles)
        if (t.id) ids.push_back(t.id);
    const bool changed = s_seen.note(l.server.id, ids, today());
    klog::debug("insights", "seen book: catalogue of {} titles noted, {}", ids.size(), changed ? "changed" : "no change");
    if (changed) save_seen();
}

void make();

// Made again a moment later, once, however many changes come meanwhile
// (Nlib API's facts come a few at a time).
void soon()
{
    if (s_pending) {
        klog::verbose("insights", "soon: a make is already pending");
        return;
    }
    s_pending = true;
    klog::verbose("insights", "soon: make in 300 ms");
    aurore::delay(300, []() {
        aurore::sync([]() {
            s_pending = false;
            make();
        });
    });
}

// The servers whose catalogue was not asked yet, read (library_flow: a few at a time).
void read_all()
{
    for (const lantern_kit::Server& s : lantern_kit::load_servers()) {
        if (library_flow::loaded(s.id) || !s_tried.insert(s.id).second) continue;
        klog::debug("insights", "read_all: catalogue {} asked", s_tried.size());
        library_flow::load(s, [](const std::shared_ptr<const library_flow::Loaded>&, const std::string&) { soon(); }, library_flow::Ask::Once);
    }
}

// The servers' games as they are now, their titles read off the UI thread
// first: Home shows the console's games at once, and the servers' (those of
// before meanwhile) once they can be.
std::shared_ptr<const library_flow::Loaded> servers_games()
{
    const auto now = library_flow::together();
    if (!now || now == s_servers) return s_servers = now;
    if (!s_readying) {
        s_readying = true;
        std::vector<uint64_t> ids;
        ids.reserve(now->titles.size());
        for (const library::Title& t : now->titles)
            if (t.id) ids.push_back(t.id);
        klog::debug("insights", "the servers' {} games: titles read first", ids.size());
        ui::in_background("servers' games", [now, ids = std::move(ids)]() {
            titledb_flow::keep_ready(ids);
            aurore::sync([now]() {
                s_readying = false;
                s_servers = now;
                soon();
            });
        });
    }
    return s_servers;
}

// The newest update of `t`'s catalogue, -1 when it has none.
long newest_update(const library::Title& t)
{
    return t.updates.empty() ? -1 : (long)t.updates.front();
}

void make()
{
    const auto  t0 = std::chrono::steady_clock::now();
    auto        out = std::make_shared<Snapshot>();
    Snapshot&   s = *out;
    const auto  all = catalogues();
    klog::debug("insights", "make: start, {} catalogue(s) read", all.size());
    for (const auto& l : all) note_seen(*l);
    s.servers = all;
    const auto  installed = library_flow::installed();
    const auto  games = installed_flow::games();
    const auto  served_games = servers_games();
    s.loading = library_flow::loading() || s_readying;
    s.space = installed_flow::space();
    s.console_games = games ? games->size() : 0;
    const shown_kinds::Kinds kinds = shown_kinds::of_word(config::get().home_kinds);
    s.home_titles = games ? (size_t)std::ranges::count_if(*games, [kinds](const installed_flow::Game& g) { return shown_kinds::keeps(kinds, g.game.id); }) : 0;

    // The games of the servers, each once, with every server's packages of it.
    std::vector<Pick>                  every;
    std::unordered_map<uint64_t, Pick> where;
    if (const auto& l = served_games)
        for (size_t i = 0; i < l->titles.size(); i++) {
            const library::Title& t = l->titles[i];
            if (!t.id) continue;
            every.push_back({ l, i });
            where.emplace(t.id, Pick{ l, i });
        }
    s.server_games = every.size();
    klog::debug("insights", "make: {} distinct server games", every.size());

    // A game of the servers.
    auto found_in = [&where](uint64_t id) {
        const auto it = where.find(id);
        return it == where.end() ? Pick{} : it->second;
    };

    // The console's games: what they lack, how much they were played; the
    // genres they have, each weighed by how many have it and how much they
    // were played.
    std::vector<std::pair<uint64_t, Pick>> getting;
    std::vector<std::pair<double, Played>> tonight;
    std::vector<std::pair<int, Played>>    together;
    std::map<std::string, double>          genres;
    std::vector<library::Owned>            owned;
    const uint64_t                         now = (uint64_t)dev_build_flow::now();
    if (games)
        for (const installed_flow::Game& g : *games) {
            const double weight = library::owned_weight(g.play_s, g.launches, g.last_played, now);
            owned.push_back({ g.game.id, weight, (uint32_t)(g.play_s / 3600) });
            s.owned.push_back(g.game.id);
            for (const std::string& c : nlib_flow::facts(g.game.id).categories)
                if (c != "Other") genres[c] += weight;
            if (!g.launches && !g.play_s) s.never_played++;
            const Pick found = found_in(g.game.id);
            uint32_t   served = 0;
            if (found.data) {
                const library::TitleState st = library::state_of(found.title(), found.data->fetch.catalog, *installed);
                s.updates += st.update_available ? 1 : 0;
                s.dlcs += st.dlcs_missing;
                if (st.update_available || st.dlcs_missing) getting.push_back({ g.play_s, found });
            }
            // The newest update any server has, against the databases' newest.
            if (const long u = found.data ? newest_update(found.title()) : -1; u >= 0) served = found.data->fetch.catalog.items[(size_t)u].version;
            if (const auto known = titledb_flow::title(g.game.id | 0x800))
                if (known->version && *known->version > std::max(served, g.game.update) && served_games)
                    s.missing.push_back({ g.game.id, name_of(g.game.id, g.name), *known->version, served });
            // Not played for months, and large.
            if (g.size >= IDLE_SIZE && (!g.last_played || (now > g.last_played && now - g.last_played > IDLE_S)))   // a clock set back since: just played
                s.idle.push_back({ g, name_of(g.game.id, g.name), found });
            const bool at_home = shown_kinds::keeps(kinds, g.game.id);
            if (g.last_played && at_home) s.recent.push_back({ g, name_of(g.game.id, g.name), found });
            // Hardly played, and well rated: worth an evening (library/rows).
            {
                const library::Renown       r = popular_flow::of(g.game.id);
                const library::GameSignals* sig = popular_flow::signals()->find(g.game.id);
                const int                   players = sig ? library::players_rating(*sig) : 0;
                if (const double quality = library::tonight_quality(g.play_s, g.launches, r, players); quality > 0 && at_home)
                    tonight.push_back({ quality, Played{ g, name_of(g.game.id, g.name), found, std::max(r.critics, players) } });
                // Several play it on one console (library/rows): one screen first, then the better known.
                if (const library::Together how = sig ? library::together_of(*sig) : library::Together::None; how != library::Together::None && at_home)
                    together.push_back({ (int)std::to_underlying(how) * 1000 + r.score, Played{ g, name_of(g.game.id, g.name), found, (int)std::to_underlying(how) } });
            }
        }
    klog::debug("insights", "make: console {} games, {} never played, {} updates, {} DLCs missing, {} behind titledb, {} idle",
                s.console_games, s.never_played, s.updates, s.dlcs, s.missing.size(), s.idle.size());
    std::stable_sort(getting.begin(), getting.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& g : getting) s.to_get.push_back(g.second);
    s.to_get_games = s.to_get.size();
    std::stable_sort(s.recent.begin(), s.recent.end(),
                     [](const Played& a, const Played& b) { return a.game.last_played > b.game.last_played; });
    if (s.recent.size() > ROW) s.recent.resize(ROW);
    std::stable_sort(tonight.begin(), tonight.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (auto& t : tonight) {
        if (s.tonight.size() >= ROW) break;
        s.tonight.push_back(std::move(t.second));
    }
    std::stable_sort(together.begin(), together.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (auto& t : together) {
        if (s.together.size() >= ROW) break;
        s.together.push_back(std::move(t.second));
    }
    std::stable_sort(s.idle.begin(), s.idle.end(), [](const Played& a, const Played& b) { return a.game.size > b.game.size; });

    // The games the player put away (not_interested), and those the console
    // has another edition of (editions.json): never suggested, so out of the
    // rows that pick for them.
    const std::vector<uint64_t> unwanted = not_interested::games();
    const auto                  editions = popular_flow::editions();
    std::set<uint64_t>          owned_games;
    for (const library::Owned& o : owned) owned_games.insert(editions->game_of(o.id));
    auto wanted = [&unwanted, &editions, &owned_games](const Pick& p) {
        const uint64_t id = library::base_of(p.title().id);
        return !std::ranges::contains(unwanted, id) && !owned_games.contains(editions->game_of(id));
    };

    klog::debug("insights", "make: {} not interested, {} owned editions", unwanted.size(), owned_games.size());

    // The servers' games the console has not (no demos): by date, by when
    // they came.
    const uint32_t        month_ago = today(-31), to_day = today();
    std::vector<Pick>     fresh;
    std::vector<uint32_t> came;
    for (const Pick& p : every) {
        const library::Title& t = p.title();
        if (nlib_flow::facts(t.id).demo) continue;
        s.games.push_back(p);
        if (library::state_of(t, p.data->fetch.catalog, *installed).base) continue;
        fresh.push_back(p);
        const uint32_t d = date_of(t);
        if (d) s.newest.push_back(p);
        if (d >= month_ago && d <= to_day) s.month.push_back(p);
        if (!wanted(p)) continue;
        const uint32_t seen = first_seen(p);
        if (seen && library::days_between(seen, to_day) <= (long)ADDED_DAYS) s.added.push_back(p);
    }
    auto by_date = [](const Pick& a, const Pick& b) { return date_of(a.title()) > date_of(b.title()); };
    std::stable_sort(s.newest.begin(), s.newest.end(), by_date);
    std::stable_sort(s.month.begin(), s.month.end(), by_date);
    std::stable_sort(s.added.begin(), s.added.end(), [](const Pick& a, const Pick& b) {
        return first_seen(a) > first_seen(b);
    });
    klog::debug("insights", "make: not on the console {} (newest {}, month {}, added {})", fresh.size(), s.newest.size(), s.month.size(),
                s.added.size());
    for (auto* row : { &s.newest, &s.month, &s.added }) {
        one_per_game(*row, *editions, [](const Pick& p) { return p.title().id; });
        if (row->size() > ROW) row->resize(ROW);
    }

    // For the console's player, from every signal: games like the ones it
    // plays, of their series and developers, of their genres, well known and
    // liked, out lately (library/recommend), each with its reason.
    const auto signals = popular_flow::signals();
    const auto similar = popular_flow::similar();
    {
        std::vector<library::Candidate> candidates;
        std::map<uint64_t, Pick>        by_id;
        for (const Pick& p : fresh) {
            const library::Title& t = p.title();
            library::Candidate    c;
            c.id = t.id;
            c.release_date = date_of(t);
            c.genres = nlib_flow::facts(t.id).categories;
            c.renown = popular_flow::of(t.id);
            candidates.push_back(std::move(c));
            by_id[t.id] = p;
        }
        for (library::Suggestion& sug :
             library::recommend(owned, candidates, genres, *similar, *signals, unwanted, to_day, ROW, *editions))
            s.like.push_back({ by_id[sug.id], std::move(sug.reason) });
        klog::debug("insights", "make: recommend {} candidates -> {} suggestions", candidates.size(), s.like.size());
        if (klog::enabled(session_log::VERBOSE))
            for (const Suggested& l : s.like) klog::verbose("insights", "  like {:016X}", l.pick.title().id);
    }

    // In the series of the console's games: the most played game's series first.
    {
        const library::Series mine = library::series_of(owned, *signals);
        std::vector<std::pair<double, InSeries>> found;
        for (const Pick& p : fresh) {
            const library::GameSignals* g = signals->find(p.title().id);
            if (!g || !wanted(p)) continue;
            for (const library::Trait& t : g->series) {
                const auto it = mine.find(t.id);
                if (it == mine.end() || it->second.second.empty()) continue;
                found.push_back({ it->second.first + popular_flow::of(p.title().id).score / 1e3, { p, it->second.second } });
                break;
            }
        }
        std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        one_per_game(found, *editions, [](const auto& f) { return f.second.pick.title().id; });
        for (auto& f : found) {
            if (s.series.size() >= ROW) break;
            s.series.push_back(std::move(f.second));
        }

        // And those of the same series no server has: Atlas knows them by name only (library/rows).
        const auto gaps = library::series_gaps(
            *signals, mine,
            [&](uint64_t id) {
                return where.contains(id) || editions->game_of(id) != id || owned_games.contains(id) || std::ranges::contains(unwanted, id);
            },
            [](uint64_t id) { return popular_flow::of(id).score; }, ROW);
        for (const library::SeriesGame& g : gaps) s.gaps.push_back({ g.id, g.name, g.series });
        klog::debug("insights", "make: series, {} of mine, {} in servers, {} gaps", mine.size(), s.series.size(), s.gaps.size());
    }

    // Coming out in the next two months (the title databases and Atlas'
    // upcoming.json, which also knows games they lack), the most followed
    // first (Atlas' hypes), then the better known, the console's servers aside.
    {
        const auto upcoming = popular_flow::upcoming();
        const uint32_t first = today(1), last = today(62);
        std::set<uint64_t> seen;
        for (uint64_t id : titledb_flow::released(first, last, 400)) {
            if (!library::runs_here(id) || where.contains(id) || !seen.insert(id).second) continue;
            const auto t = titledb_flow::title(id);
            if (!t || t->name.empty()) continue;
            const library::Upcoming* a = upcoming->find(id);
            s.coming.push_back({ id, t->name, t->publisher, a && a->date >= first && a->date <= last ? a->date : t->release_date });
        }
        for (const auto& [id, a] : upcoming->all()) {
            if (a.date < first || a.date > last || !library::runs_here(id) || where.contains(id) || !seen.insert(id).second) continue;
            s.coming.push_back({ id, a.name, "", a.date });
        }
        klog::debug("insights", "make: upcoming window {}..{}, {} candidates before the cut", first, last, s.coming.size());
    }
    auto hypes_of = [](uint64_t id) {
        const auto* a = popular_flow::upcoming()->find(id);
        return a ? a->hypes : 0u;
    };
    std::stable_sort(s.coming.begin(), s.coming.end(), [&hypes_of](const Coming& a, const Coming& b) {
        const uint32_t h = hypes_of(a.id), k = hypes_of(b.id);
        if (h != k) return h > k;
        const int x = popular_flow::of(a.id).score, y = popular_flow::of(b.id).score;
        return x != y ? x > y : a.date < b.date;
    });
    klog::debug("insights", "make: coming {} candidates", s.coming.size());
    if (s.coming.size() > ROW) s.coming.resize(ROW);
    std::stable_sort(s.coming.begin(), s.coming.end(), [](const Coming& a, const Coming& b) { return a.date < b.date; });

    // The wishlist: those a server has first, the order they were added.
    // One known by its id alone: Nlib API asked for its name.
    std::vector<uint64_t> unnamed;
    for (uint64_t id : wishlist::games()) {
        if (!library::runs_here(id)) {   // wished for on a Switch 2: kept, not shown here
            klog::verbose("insights", "make: wish {:016X} is for a Switch 2, not shown", id);
            continue;
        }
        Wished w;
        w.id = id;
        w.found = found_in(id);
        w.name = w.found.data ? w.found.title().name : name_of(id, "");
        if (!w.found.data && w.name == shown_kinds::unnamed_text(id)) {
            // As the server of the account the list is shared with names it
            if (const std::string told = wish_sync_flow::name_of(id); !told.empty()) w.name = told;
            // else as Atlas' dates.json does: a game not out yet is in no other list
            else if (const std::string dated = popular_flow::dates()->name_of(id); !dated.empty()) w.name = dated;
            else unnamed.push_back(id);
        }
        w.installed = installed && installed->count(id);
        s.wished.push_back(std::move(w));
    }
    std::stable_partition(s.wished.begin(), s.wished.end(), [](const Wished& w) { return w.found.data && !w.installed; });
    if (!unnamed.empty()) {
        klog::debug("insights", "make: {} wished games without a name, asking Nlib API", unnamed.size());
        nlib_flow::enrich(unnamed);
    }

    for (const download::Job& j : download_flow::jobs())
        if (j.state != download::State::Done) s.downloads++;

    klog::info("insights", "snapshot made: {} console games, {} server games, {} to get, {} wished, {} downloads, {} ms",
               s.console_games, s.server_games, s.to_get_games, s.wished.size(), s.downloads,
               std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    s_now = out;
    tell();
}
}   // namespace

void start()
{
    if (s_started) return;
    s_started = true;
    klog::info("insights", "start");
    {
        std::string text;
        if (paths::read_file(seen_file(), text) && library::SeenBook::newer(text)) {
            aurore::Logger::warning("insights: {} is from a newer Pulka, left as it is", seen_file());
            klog::warn("insights", "seen.json is from a newer build, kept in memory only");
            s_seen_newer = true;
        } else if (!text.empty() && !s_seen.from_json(text)) {
            aurore::Logger::warning("insights: {} not read", seen_file());
            klog::warn("insights", "seen.json not read ({} bytes)", text.size());
        } else {
            klog::debug("insights", "seen.json read: {} bytes", text.size());
        }
        s_seen_read = true;
    }
    // What changes what is made.
    nlib_flow::listen(soon);
    popular_flow::listen(soon);
    changes_flow::listen(soon);
    wishlist::listen(soon);
    not_interested::listen(soon);
    titledb_flow::listen([]() {
        const int opened = titledb_flow::status().opened;
        if (opened == s_opened) return;   // an update's progress: nothing new to show
        s_opened = opened;
        // The games coming out, which make() asks the databases of: read off the UI thread first.
        ui::in_background("games coming out", []() {
            titledb_flow::keep_ready(titledb_flow::released(today(1), today(62), 400));
            aurore::sync([]() { soon(); });
        });
    });
    download_flow::listen([]() {
        // A running download's speed, for its server's rank.
        const download_flow::Live live = download_flow::live();
        std::string               key;
        for (const download::Job& j : download_flow::jobs()) {
            key += j.id + ":" + std::to_string(std::to_underlying(j.state)) + ";";
            if (j.id == live.id && live.speed > 0) library_flow::note_speed(j.server_id, live.speed);
        }
        // The jobs and their states, not their progress. One more done: the
        // console's games read again.
        if (key == s_jobs_key) {
            klog::verbose("insights", "downloads: only progress changed");
            return;
        }
        const std::string done_mark = ":" + std::to_string(std::to_underlying(download::State::Done)) + ";";
        const auto        done = [&done_mark](const std::string& k) {
            size_t n = 0;
            for (size_t at = k.find(done_mark); at != std::string::npos; at = k.find(done_mark, at + 1)) n++;
            return n;
        };
        const bool installed_one = done(key) > done(s_jobs_key);
        s_jobs_key = key;
        klog::debug("insights", "downloads: jobs or states changed{}", installed_one ? ", one more done: games read again" : "");
        if (installed_one) installed_flow::read([](const std::shared_ptr<const std::vector<installed_flow::Game>>&) { soon(); }, true);
        else soon();
    });
    // The console's games as their read goes (the first of a run shows them at once, then fills them in).
    installed_flow::listen([]() { soon(); });
    installed_flow::read([](const std::shared_ptr<const std::vector<installed_flow::Game>>&) {
        soon();
        read_all();
    });
}

void refresh()
{
    klog::debug("insights", "refresh");
    soon();
    read_all();
}

std::shared_ptr<const Snapshot> now()
{
    return s_now;
}

void update_all()
{
    if (ui::refuse_read_only()) {
        klog::debug("insights", "update_all: refused, read-only mode");
        return;
    }
    // The newest update of each game that has one to get, the most played
    // game's first (to_get is in that order).
    const auto                                   installed = library_flow::installed();
    std::vector<std::pair<Pick, size_t>>         updates;
    uint64_t                                     bytes = 0;
    for (const Pick& p : s_now->to_get) {
        const library::TitleState st = library::state_of(p.title(), p.data->fetch.catalog, *installed);
        const long                u = newest_update(p.title());
        if (!st.update_available || u < 0) {
            klog::verbose("insights", "update_all: {:016X} skipped (update_available={}, newest={})", p.title().id,
                          st.update_available, u);
            continue;
        }
        updates.push_back({ p, (size_t)u });
        bytes += p.data->fetch.catalog.items[(size_t)u].size;
    }
    klog::info("insights", "update_all: {} update(s), {} bytes to confirm", updates.size(), bytes);
    if (updates.empty()) {
        ui::notify("pulka/home/no_updates"_i18n);
        return;
    }
    const std::string body = updates.size() == 1 ? aurore::getStr("pulka/home/update_all_one", library_flow::size_text(bytes))
                                                 : aurore::getStr("pulka/home/update_all_body", updates.size(),
                                                                library_flow::size_text(bytes));
    ui::confirm(body, "pulka/home/update_all"_i18n, [updates]() {
        size_t added = 0, asked = 0;
        for (const auto& [p, item] : updates) {
            const library_flow::Queued q = library_flow::install(*p.data, { item });
            added += q.added;
            asked += q.asked;
        }
        klog::info("insights", "update_all confirmed: {} of {} update(s) queued", added, updates.size());
        if (added) ui::notify(aurore::getStr("pulka/downloads/added", added), ui::Toast::Done);
        else if (!asked) ui::notify("pulka/downloads/already"_i18n);
    });
}

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

std::string name_of(uint64_t id, const std::string& console)
{
    const auto console_name = [&]() -> std::string {
        if (!console.empty()) return console;
        if (const auto games = installed_flow::games())
            for (const installed_flow::Game& g : *games)
                if (g.game.id == id && !g.name.empty()) return g.name;
        return "";
    };
    for (const info_order::Source source : info_order::of(info_order::Kind::Identity, info_prefs::now())) {
        std::string name;
        switch (source) {
            case info_order::Source::Console: name = console_name(); break;
            case info_order::Source::Database:
                if (const auto t = titledb_flow::title(id)) name = t->name;
                break;
            case info_order::Source::Nlib: name = nlib_flow::name_of(id); break;
            case info_order::Source::Server:
                if (const Pick found = found_of(id); found.data) name = found.title().name;
                break;
            case info_order::Source::Atlas: name = popular_flow::name_of(id); break;
        }
        if (!name.empty()) return name;
    }
    // Turned off, the console still names a game nothing else does.
    if (std::string name = console_name(); !name.empty()) return name;
    return shown_kinds::unnamed_text(id);
}

Pick found_of(uint64_t id)
{
    const auto l = library_flow::together();
    const long t = l ? library::title_of(l->titles, id) : -1;
    return t >= 0 ? Pick{ l, (size_t)t } : Pick{};
}

uint32_t first_seen(const Pick& pick)
{
    // The first one alone says it of most: the others are looked for only when it has a day
    if (!pick.data || !s_seen.first_seen(library_flow::server_of(*pick.data, pick.index).server.id, pick.title().id)) return 0;
    std::vector<std::string> servers;
    for (const auto& l : library_flow::servers_of(pick.data, pick.index)) servers.push_back(l->server.id);
    return s_seen.new_since(servers, pick.title().id);
}

bool nearly_full(const installed_flow::Space& space)
{
    return space.known && space.total && (space.free * 10 < space.total || space.free < 4000000000ULL);
}

std::pair<std::string, const char*> reason_text(const library::Reason& r)
{
    constexpr uint32_t PLAYED_HOURS = 10;   // from which a suggestion says the hours played of the game it is like
    using Kind = library::Reason::Kind;
    switch (r.kind) {
        // Much played: its hours first, so a cut line keeps them.
        case Kind::Like:
            if (r.hours >= PLAYED_HOURS)
                return { aurore::getStr("pulka/home/because_played", name_of(r.because), r.hours), "cadran/teal" };
            if (!r.traits.empty()) {
                std::string shared;
                for (const std::string& t : r.traits) shared += (shared.empty() ? "" : ", ") + nlib_flow::theme_name(t);
                return { aurore::getStr("pulka/home/because_like_traits", name_of(r.because), shared), "cadran/teal" };
            }
            return { aurore::getStr("pulka/home/because_like", name_of(r.because)), "cadran/teal" };
        case Kind::Series: return { aurore::getStr("pulka/home/because_series", r.label), "cadran/teal" };
        case Kind::Developer: return { aurore::getStr("pulka/home/because_developer", r.label), "cadran/teal" };
        case Kind::Genre: return { nlib_flow::genre_name(r.label), "cadran/text3" };
        default: return { "pulka/home/because_popular"_i18n, "cadran/text3" };
    }
}

}   // namespace insights
