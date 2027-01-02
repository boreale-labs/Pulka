// installed_flow — the games on the console for the Library tab: what is
// installed read again (library_flow::reread_installed, the covers of the
// Catalogue tab updated with it) and put together by game
// (library/installed), each game's name and icon from the console
// (core/games), read once a run, and how much each was played (core/play)
// and the room it takes, read with them, with the SD card's room. What the
// console said is kept on the SD card (library/kept_games): a game that did
// not change is not asked again but for its play time.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "library/installed.hpp"
#include "library/read_progress.hpp"

namespace installed_flow
{

struct Game
{
    library::InstalledGame                      game;
    std::string                                 name;   // the console's, "" when it has none
    std::string                                 version;   // the one it shows ("1.2.0"), "" when none
    std::shared_ptr<const std::vector<uint8_t>> icon;   // a JPEG, nullptr when none
    // How much it was played (core/play), every account together: 0 when
    // never, or the console does not say.
    uint64_t                                    play_s = 0;
    bool                                        play_known = false;   // the console's play data could be read: 0 is never
    uint32_t                                    launches = 0;
    uint64_t                                    last_played = 0;   // POSIX
    uint64_t                                    size = 0;   // the bytes it takes, 0 when the console does not say
};

// The SD card's room, read with the games.
struct Space
{
    bool     known = false;
    uint64_t total = 0, free = 0;
};
Space space();

// Reads them on a worker thread; `done` on the UI thread, in title id order.
// A read already under way: `done` comes with its end, or, `anew`, with the end of another one
// made after it, for who knows the console changed since.
void read(std::function<void(std::shared_ptr<const std::vector<Game>>)> done, bool anew = false);

// Deletes the game `id` from the console (core_game_delete: its base game,
// update and add-ons; its saves stay) on a worker thread, says so, then
// reads the games again: `done` as read()'s.
void remove(uint64_t id, const std::string& name, const std::function<void(std::shared_ptr<const std::vector<Game>>)>& done);

// "12 h played", "40 min played": a game's play time.
std::string play_text(uint64_t seconds);

// The version a game shows: the console's words ("1.2.0"), else its number; "" for 0, which says nothing.
std::string version_text(const Game& g);
// The same for a game by its base title id, without the "v": "" when it has none, or is not on the console.
std::string version_of(uint64_t title_id);

// The first read of a run shows the games as it goes: at once as the last start left them (their names,
// versions and room kept on the SD card, cache/installed.json and cache/installed/<ID>.jpg), then what the
// console says of each. `changed` is told on the UI thread each time games() changed, the end of a read included.
int  listen(std::function<void()> changed);
void unlisten(int id);
// Where that goes: `reading` while games() does not yet hold what the console says of every game.
struct Progress
{
    bool   reading = false;
    size_t done = 0, total = 0;
};
Progress progress();
// The same game by game, for who shows it as it goes (view/reading_view): the one being read, for how long.
// `reading` once what the last start knew is out, until the console said all.
library::ReadProgress read_progress();
// The last game that read came to whose icon the console has: 0 and nullptr before one.
struct LastRead
{
    uint64_t                                    id = 0;
    std::shared_ptr<const std::vector<uint8_t>> icon;
};
LastRead last_read();
// The last read's, or what the read under way has so far; nullptr before the first.
std::shared_ptr<const std::vector<Game>> games();

}   // namespace installed_flow
