// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/installed_flow.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>

#include <aurore.hpp>
#include <map>
#include <mutex>

#include "action/library_flow.hpp"
#include "action/titledb_flow.hpp"
#include "bl_cache.h"
#include "core/games.h"
#include "core/play.h"
#include "library/catalog.hpp"
#include "library/kept_games.hpp"
#include "library/play_since.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"
#include "util/title_id.hpp"

namespace installed_flow
{
namespace
{
using Done = std::function<void(std::shared_ptr<const std::vector<Game>>)>;

// The UI thread's only.
std::shared_ptr<const std::vector<Game>> s_games;
Space                                    s_space;
std::vector<Done>                        s_waiting;   // a read under way: told at its end
std::vector<Done>                        s_next;      // told at the end of the one after it

// The names and icons read this run, by title id (the worker's, guarded),
// with the version the game ran then: an update installed since, read again
// (its version shown, its name maybe).
struct Control
{
    std::string                                 name, version;
    std::shared_ptr<const std::vector<uint8_t>> icon;
    uint32_t                                    running = 0;
};
std::mutex                    s_control_lock;
std::map<uint64_t, Control>   s_controls;

// On the worker thread. `fresh`: read from ns now (not this run's earlier read).
Control control_of(uint64_t id, uint32_t running, bool* fresh)
{
    *fresh = false;
    {
        const std::lock_guard<std::mutex> g(s_control_lock);
        const auto                        it = s_controls.find(id);
        if (it != s_controls.end() && it->second.running == running) {
            klog::verbose("library", "control {:016X}: cached (version {})", id, running);
            return it->second;
        }
    }
    *fresh = true;
    klog::verbose("library", "control {:016X}: read from ns (version {})", id, running);
    Control              c;
    c.running = running;
    char                 name[0x201] = "", version[0x20] = "";
    std::vector<uint8_t> icon(CORE_GAME_ICON_MAX);
    size_t               size = 0;
    if (core_game_control(id, name, sizeof name, version, sizeof version, icon.data(), &size)) {
        c.name = name;
        c.version = version;
        klog::verbose("library", "control {:016X}: name {} char(s), icon {} byte(s)", id, c.name.size(), size);
        if (size) {
            icon.resize(size);
            c.icon = std::make_shared<const std::vector<uint8_t>>(std::move(icon));
        }
    }
    else klog::warn("library", "control {:016X}: not readable from ns", id);
    const std::lock_guard<std::mutex> g(s_control_lock);
    s_controls[id] = c;
    return c;
}

// The names and icons read from ns now, kept for the other Boréale
// homebrews (boreale-link's bl_cache, config/boreale/cache/): PlayGuard
// shows them without asking ns again, and its agent publishes the icons.
// On the worker thread.
void share(const std::vector<std::pair<uint64_t, Control>>& read)
{
    if (read.empty()) {
        klog::verbose("library", "shared cache: nothing new to write");
        return;
    }
    BlCache cache;
    if (!bl_cache_open(&cache, paths::sd_root().c_str(), core_game_language())) {
        klog::warn("library", "shared cache not opened: {} entr(ies) not shared", read.size());
        return;
    }
    std::vector<uint64_t>    ids;
    std::vector<const char*> names;
    for (const auto& [id, c] : read) {
        if (c.icon) bl_cache_icon_put(&cache, id, c.icon->data(), c.icon->size());
        if (!c.name.empty()) {
            ids.push_back(id);
            names.push_back(c.name.c_str());
        }
    }
    if (!ids.empty()) bl_cache_names_put(&cache, ids.data(), names.data(), ids.size());
    klog::debug("library", "shared cache: {} entr(ies) read, {} name(s) written", read.size(), ids.size());
}
// What the console said at the last read (library/kept_games), from the SD
// card at the first read of a run; the worker's only (one read at a time).
library::KeptGames s_kept;
bool               s_kept_read = false;
bool               s_kept_newer = false;   // the file is a newer build's: left as it is

std::string kept_file()
{
    return paths::cache_dir() + "/installed.json";
}

std::string icon_file(uint64_t id)
{
    return paths::cache_dir() + "/installed/" + title_id::text(id) + ".jpg";
}

// On the worker, once a run: the file read, emptied when its names are in another language than the console's.
void read_kept()
{
    if (s_kept_read) return;
    s_kept_read = true;
    const uint8_t language = core_game_language();
    std::string   text;
    if (!paths::read_file(kept_file(), text)) {
        klog::debug("library", "installed games: nothing kept from an earlier start");
    } else if (library::KeptGames::newer(text)) {
        s_kept_newer = true;
        klog::warn("library", "{} is from a newer Pulka, left as it is", kept_file());
    } else if (!s_kept.from_json(text)) {
        klog::warn("library", "{} not read ({} byte(s))", kept_file(), text.size());
    } else if (s_kept.language != language) {
        klog::info("library", "installed games: kept in language {}, the console is in {}: read again", s_kept.language, language);
        s_kept = {};
    } else {
        klog::debug("library", "installed games: {} kept from an earlier start", s_kept.size());
    }
    s_kept.language = language;
}

// On the worker: what is kept written, the icons of the games that left removed.
void save_kept(const std::vector<uint64_t>& on_console, const library::KeptGames& before)
{
    for (const uint64_t id : s_kept.ids())
        if (!std::ranges::contains(on_console, id)) {
            ::remove(icon_file(id).c_str());
            klog::verbose("library", "kept: {:016X} left the console, forgotten", id);
        }
    s_kept.keep_only(on_console);
    if (s_kept_newer || s_kept == before) {
        klog::verbose("library", "kept games not written: newer file {}, nothing changed {}", s_kept_newer, !s_kept_newer);
        return;
    }
    ui::keep_copy("installed games", kept_file(), s_kept.to_json());
    klog::debug("library", "kept games written: {}", s_kept.size());
}

// A game's icon as kept on the SD card, nullptr when it is not there.
std::shared_ptr<const std::vector<uint8_t>> kept_icon(uint64_t id)
{
    std::string bytes;
    if (!paths::read_file(icon_file(id), bytes) || bytes.size() < 4 || bytes.size() > CORE_GAME_ICON_MAX) return nullptr;
    return std::make_shared<const std::vector<uint8_t>>(bytes.begin(), bytes.end());
}

// The console's play log, for library::played_since; the play service open.
library::PlayLog play_log()
{
    return { .range = [](uint64_t* start, uint64_t* end) {
                u64        s = 0, e = 0;
                const bool ok = core_play_log_range(&s, &e);
                *start = s;
                *end = e;
                return ok;
            },
             .read = [](uint64_t index, size_t max) {
                 std::vector<CorePlayEntry> raw(max);
                 raw.resize(core_play_log_read(index, raw.data(), raw.size()));
                 std::vector<library::PlayEntry> out;
                 out.reserve(raw.size());
                 for (const CorePlayEntry& e : raw) out.push_back({ e.app_id, e.when });
                 return out;
             } };
}

// The log's entries looked at for the games played last: some weeks of them, read in a moment.
constexpr size_t LATELY = 512;

// How often the first read of a run shows what it has so far.
constexpr long long SHOWN_EVERY_MS = 4000;

// What a read costs, by what the console is asked: the journal says where the time goes.
struct Cost
{
    long long control_ms = 0, size_ms = 0, play_ms = 0, icons_ms = 0;
    size_t    controls = 0, sizes = 0, icons = 0, plays = 0;
};

long long ms_since(std::chrono::steady_clock::time_point t)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t).count();
}

Listeners s_listeners;
Progress  s_progress;

// Where the first read is: written by its thread, read by the UI's.
std::mutex                            s_at_lock;
library::ReadProgress                 s_at;
LastRead                              s_last_read;
std::chrono::steady_clock::time_point s_at_since;

void at_game(size_t done, const std::string& name)
{
    const std::lock_guard<std::mutex> hold(s_at_lock);
    s_at.done = done;
    if (!name.empty()) s_at.name = name;
}
}   // namespace

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

Progress progress()
{
    return s_progress;
}

library::ReadProgress read_progress()
{
    const std::lock_guard<std::mutex> hold(s_at_lock);
    library::ReadProgress             now = s_at;
    if (now.reading) now.elapsed_ms = ms_since(s_at_since);
    return now;
}

LastRead last_read()
{
    const std::lock_guard<std::mutex> hold(s_at_lock);
    return s_last_read;
}

void read(std::function<void(std::shared_ptr<const std::vector<Game>>)> done, bool anew)
{
    const bool busy = !s_waiting.empty();
    if (busy && anew) {
        klog::debug("library", "installed games asked again once the read under way ends");
        s_next.push_back(std::move(done));
        return;
    }
    s_waiting.push_back(std::move(done));
    klog::debug("library", "installed games asked: {} waiting, read under way {}", s_waiting.size(), busy);
    if (busy) return;
    library_flow::reread_installed([]() {
        const auto installed = library_flow::installed();
        // The first read of a run shows what it has as it goes: the games at once, as they were kept at the
        // last start, then what the console says of each. A later one changes little: told at its end only.
        const bool first = s_games == nullptr;
        ui::in_background("installed games", [installed, first]() {
            const auto t_start = std::chrono::steady_clock::now();
            read_kept();
            const library::KeptGames before = s_kept;
            auto                     games = library::installed_games(*installed);
            std::vector<uint64_t>    ids;
            for (const library::InstalledGame& g : games) ids.push_back(g.id);

            // At once, nothing asked of the console: every game that is there, with what is known of it.
            std::vector<Game> out(games.size());
            std::vector<bool> control_due(games.size()), size_due(games.size());
            size_t            known = 0;
            for (size_t i = 0; i < games.size(); i++) {
                const library::InstalledGame& g = games[i];
                Game&                         game = out[i];
                const library::KeptGame*      same = s_kept.same(g);
                const library::KeptGame*      last = s_kept.find(g.id);
                bool                          in_memory = false;
                {
                    const std::lock_guard<std::mutex> hold(s_control_lock);
                    const auto                        it = s_controls.find(g.id);
                    if (it != s_controls.end() && it->second.running == library::running_version(g)) {
                        in_memory = true;
                        game.name = it->second.name;
                        game.version = it->second.version;
                        game.icon = it->second.icon;
                    }
                }
                if (!in_memory && last) {
                    game.name = last->name;   // an update seldom renames a game: shown until the console says
                    if (same) game.version = same->version;
                }
                control_due[i] = !in_memory && !same;
                size_due[i] = !same;
                if (same) game.size = same->size;
                if (last) {
                    game.play_known = last->play_known;
                    game.play_s = last->play_s;
                    game.launches = last->launches;
                    game.last_played = last->last_played;
                }
                if (!control_due[i]) known++;
                game.game = g;
            }
            // Said once a run at Info: the later reads of a run know them all.
            if (first) klog::info("library", "installed games: {} on the console, {} known from the last read", games.size(), known);
            else klog::debug("library", "installed games: {} on the console, {} known from the last read", games.size(), known);

            const auto tell = [](const std::vector<Game>& now, size_t done_count, bool whole) {
                auto copy = std::make_shared<const std::vector<Game>>(now);
                aurore::sync([copy, done_count, whole]() {
                    s_games = copy;
                    s_progress = { .reading = !whole, .done = done_count, .total = copy->size() };
                    klog::debug("library", "installed games shown: {} of {} read{}", done_count, copy->size(), whole ? ", all" : "");
                    s_listeners.notify();
                });
            };
            if (first) {
                // Each game and its update: what Home and the Library ask the title databases of, on the UI
                // thread, each time they are made.
                std::vector<uint64_t> asked;
                asked.reserve(ids.size() * 2);
                for (const uint64_t id : ids) {
                    asked.push_back(id);
                    asked.push_back(id | 0x800);
                }
                titledb_flow::keep_ready(asked);
                tell(out, 0, false);
                const std::lock_guard<std::mutex> hold(s_at_lock);
                s_at = { .reading = true, .known = known, .total = games.size() };
                s_at_since = std::chrono::steady_clock::now();
            }

            // Then what the console says of each: its play time when it was played since, the rest when it changed.
            const bool play = core_play_open();
            klog::debug("library", "play statistics {}", play ? "open" : "not available");
            // Asked before any play time: a game played meanwhile is read again the next time.
            const library::PlayedSince since = play ? library::played_since(play_log(), s_kept.played) : library::PlayedSince {};
            bool                       plays_whole = play;   // every play time kept is the console's
            std::vector<std::pair<uint64_t, Control>> read;
            Cost                                      cost;
            auto                                      told = std::chrono::steady_clock::now();
            size_t                                    filled = 0;
            bool                                      left = false;
            // Home's games first, so that it is right within seconds on a first start too: the ones the log saw last.
            std::vector<library::LastPlayed> last;
            last.reserve(out.size());
            for (const Game& g : out) last.push_back({ g.game.id, g.last_played });
            const std::vector<size_t> order = library::home_first(last, play ? library::played_lately(play_log(), LATELY) : std::vector<uint64_t>{});
            for (; filled < games.size(); filled++) {
                // Each game the console is asked of costs about half a second there (ns and pdm): the read ends at
                // the game it is at once the app quits, since a thread that outlives the app ends it with an error
                // where a forwarder started it (ui::finish_background waits 3 s only).
                if (ui::quitting()) {
                    klog::info("library", "installed games: read left at {} of {}, the app quits", filled, games.size());
                    left = true;
                    break;
                }
                const size_t                  at = order[filled];
                const library::InstalledGame& g = games[at];
                Game&                         game = out[at];
                auto                          t = std::chrono::steady_clock::now();
                if (first) at_game(filled, game.name);
                const library::KeptGame* was = s_kept.same(g);
                if (!control_due[at] && !game.icon && (!was || was->icon)) {
                    game.icon = kept_icon(g.id);
                    cost.icons++;
                    cost.icons_ms += ms_since(t);
                    if (game.icon) {
                        const std::lock_guard<std::mutex> hold(s_control_lock);
                        s_controls[g.id] = { game.name, game.version, game.icon, library::running_version(g) };
                    } else {
                        control_due[at] = true;   // its icon is not on the SD card any more
                    }
                }
                if (control_due[at]) {
                    t = std::chrono::steady_clock::now();
                    bool          fresh = false;
                    const Control c = control_of(g.id, library::running_version(g), &fresh);
                    if (fresh) read.emplace_back(g.id, c);
                    game.name = c.name;
                    game.version = c.version;
                    game.icon = c.icon;
                    if (first) at_game(filled, c.name);
                    if (c.icon && !s_kept_newer)
                        ui::keep_copy("game icon", icon_file(g.id), std::string(c.icon->begin(), c.icon->end()));
                    cost.controls++;
                    cost.control_ms += ms_since(t);
                }
                if (size_due[at]) {
                    t = std::chrono::steady_clock::now();
                    u64 size = 0;
                    if (core_game_size(g.id, &size)) game.size = size;
                    else klog::verbose("library", "game {:016X}: size not known", g.id);
                    cost.sizes++;
                    cost.size_ms += ms_since(t);
                }
                t = std::chrono::steady_clock::now();
                const bool played = !since.games || since.games->contains(library::base_of(g.id));   // its Switch 2 Edition's too
                CorePlay stats;
                if (!play) {
                    game.play_known = false;
                    game.play_s = game.launches = 0;
                    game.last_played = 0;
                } else if (!played && game.play_known) {
                    klog::verbose("library", "game {:016X}: not played since the last read", g.id);
                } else if (cost.plays++; !core_play_stats(g.id, &stats)) {
                    plays_whole = false;   // what was known of it stays; asked again the next time
                    klog::debug("library", "game {:016X}: play time not read", g.id);
                } else {
                    game.play_known = true;
                    game.play_s = stats.total_s;
                    game.launches = stats.launches;
                    game.last_played = stats.last_played;
                    klog::verbose("library", "game {:016X}: {} s played, {} launch(es)", g.id, stats.total_s,
                                  stats.launches);
                }
                cost.play_ms += ms_since(t);
                if (first && game.icon) {
                    const std::lock_guard<std::mutex> hold(s_at_lock);
                    s_last_read = { g.id, game.icon };
                }
                library::KeptGame keep;
                keep.made = library::made_of(g);
                keep.name = game.name;
                keep.version = game.version;
                keep.size = game.size;
                keep.icon = game.icon != nullptr;
                keep.play_known = game.play_known;
                keep.play_s = game.play_s;
                keep.launches = game.launches;
                keep.last_played = game.last_played;
                s_kept.put(g.id, std::move(keep));
                // As it goes, every few seconds while there is something slow to wait for: each time, the lists
                // that show the games are made again.
                if (first && filled + 1 < games.size() && ms_since(told) >= SHOWN_EVERY_MS) {
                    tell(out, filled + 1, false);
                    told = std::chrono::steady_clock::now();
                }
            }
            if (play) core_play_close();
            if (first) {
                const std::lock_guard<std::mutex> hold(s_at_lock);
                s_at.reading = false;
                s_at.done = filled;
            }
            if (plays_whole && !left) s_kept.played = since.mark;
            save_kept(ids, before);
            const long long took = ms_since(t_start);
            // A later read of the run that asked ns for nothing and took no time is not news.
            if (first || !read.empty() || took >= 1000)
                klog::info("library", "{} installed game(s) read, {} fresh from ns, in {} ms", filled, read.size(), took);
            else klog::debug("library", "{} installed game(s) read, {} fresh from ns, in {} ms", filled, read.size(), took);
            // Where the time of a slow read went, by what the console was asked.
            if (took >= 1000)
                klog::info("library", "installed games: names and icons of {} in {} ms, {} kept icons in {} ms, {} sizes in {} ms, play time of {} in {} ms",
                           cost.controls, cost.control_ms, cost.icons, cost.icons_ms, cost.sizes, cost.size_ms, cost.plays, cost.play_ms);
            if (left) return;
            share(read);
            Space room;
            room.known = core_sd_space(&room.total, &room.free);
            klog::debug("library", "SD space: known {}, {} of {} byte(s) free", room.known, room.free, room.total);
            auto whole = std::make_shared<const std::vector<Game>>(std::move(out));
            aurore::sync([whole, room]() {
                s_games = whole;
                s_space = room;
                s_progress = { .reading = false, .done = whole->size(), .total = whole->size() };
                const std::vector<Done> waiting = std::move(s_waiting);
                s_waiting.clear();
                klog::debug("library", "installed games delivered to {} waiting caller(s)", waiting.size());
                s_listeners.notify();
                for (const Done& d : waiting)
                    if (d) d(whole);
                // The console changed since that read began
                const std::vector<Done> next = std::move(s_next);
                s_next.clear();
                for (const Done& d : next) installed_flow::read(d);
            });
        });
    });
}

void remove(uint64_t id, const std::string& name, const std::function<void(std::shared_ptr<const std::vector<Game>>)>& done)
{
    klog::info("library", "delete asked: {:016X}", id);
    ui::in_background("delete game", [id, name, done]() {
        const Result rc = core_game_delete(id);
        aurore::sync([id, name, done, rc]() {
            if (R_FAILED(rc)) {
                klog::error("library", "{:016X} could not be deleted: 0x{:08X}", id, (unsigned)rc);
                aurore::Logger::warning("library: {:016X} could not be deleted: 0x{:X}", id, rc);
                ui::notify(aurore::getStr("pulka/installed/delete_failed", name), ui::Toast::Refused);
            } else {
                klog::info("library", "{:016X} deleted", id);
                aurore::Logger::info("library: {:016X} deleted", id);
                ui::notify(aurore::getStr("pulka/installed/deleted", name), ui::Toast::Done);
            }
            read(done, true);
        });
    });
}

std::string play_text(uint64_t seconds)
{
    if (seconds >= 3600) return aurore::getStr("pulka/home/played_hours", seconds / 3600);
    return aurore::getStr("pulka/home/played_minutes", std::max<uint64_t>(1, seconds / 60));
}

std::shared_ptr<const std::vector<Game>> games()
{
    return s_games;
}

Space space()
{
    return s_space;
}

static std::string shown_version(const Game& g)
{
    if (!g.version.empty()) return g.version;
    const uint32_t number = library::running_version(g.game);
    return number ? std::to_string(number) : "";
}

std::string version_text(const Game& g)
{
    const std::string shown = shown_version(g);
    std::string       out = shown.empty() ? "" : aurore::getStr("pulka/installed/version", shown);
    // Its Switch 2 Edition is the one installed: said beside its version.
    if (g.game.edition) out += (out.empty() ? "" : " · ") + aurore::getStr("pulka/library/edition");
    return out;
}

std::string version_of(uint64_t title_id)
{
    const auto read = games();
    if (!read) return "";
    const auto it = std::ranges::find(*read, title_id, [](const Game& g) { return g.game.id; });
    return it == read->end() ? "" : shown_version(*it);
}

}   // namespace installed_flow
