// sent_games_flow — the games sent to this console from a server's page or
// another device of the same account (SPEC.md § 23): looked for when Pulka
// opens, when the console wakes and every minute, shown with who sent
// them, then downloaded and installed as any game asked for here, by the same
// questions and checks (action/library_flow's install). What becomes of each
// goes back to its server, now or once it answers (download/sent_games).
//
// What happens is the player's choice, for each server: asked first, taken at
// once, or none. An account with an age limit never has them taken at once.
//
// Nothing is looked for while a game is open or Pulka is read-only. UI thread
// only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "action/insights.hpp"
#include "lantern_kit/servers.hpp"

namespace sent_games_flow
{

// Once the main screen is there; `open`: the screen that shows them.
void start(std::function<void()> open);
// The main screen's minute, and each time it is back on top.
void tick();
// Signed in to it again: what is known of its access is read again.
void renew(const lantern_kit::Server& server);
// The games left for this console are being turned off on the server's page (SPEC.md §§ 5.12 and 23.1): it is told
// first that the console accepts none, then `apply` is called. Not told (it did not answer, or refused), `apply` is
// not called and the switch stays on. The player's choice of what to do with a game sent is kept.
void turn_off(const lantern_kit::Server& server, std::function<void()> apply);
// Signed out of it, or removed: all of it forgotten.
void forget(const lantern_kit::Server& server);

enum class Step : uint8_t
{
    Reading,   // its server's catalogue is not read yet: no size to show
    Ready,     // can be taken
    NoRoom,    // ... once there is room for it
    Coming,    // in the downloads
};
struct Game
{
    lantern_kit::Server server;
    std::string         id;         // of what was sent, on its server
    uint64_t            title_id = 0;
    std::string         name;
    std::string         by;         // the device it was sent from, "" when the server's page did
    int64_t             sent = 0;   // POSIX, 0: not said
    insights::Pick      found;      // in its server's catalogue
    std::vector<size_t> items;      // what the console lacks of it
    uint64_t            size = 0;
    Step                step = Step::Reading;
};
// Those to decide, the newest first, then those on their way.
std::vector<Game> games();
size_t            to_decide();

// The card's free room once what is in the downloads took its own.
struct Room
{
    bool     known = false;
    uint64_t total = 0, free = 0, coming = 0;
};
Room room();

// The player's word on one of games(). By value: the list it comes from is made again meanwhile.
void take(Game game);
void refuse(Game game);
void no_room(Game game);   // refused for want of room: its sender is told so
// They are on the screen: their servers are told.
void seen();

// A server that has them, or would once signed in to again; what this console
// does with one, in words; and the choice, over the screen.
bool                             offered_by(const lantern_kit::Server& server);
bool                             again(const lantern_kit::Server& server);
std::vector<lantern_kit::Server> offering();
std::string                      accept_text(const lantern_kit::Server& server);
void                             choose(const lantern_kit::Server& server);
void                             choose();   // the server first, when several have them

// Told of every change, on the UI thread.
int  listen(std::function<void()> changed);
void unlisten(int id);

}   // namespace sent_games_flow
