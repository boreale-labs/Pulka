// give_flow — the games installed on this console given to the consoles nearby while their server is away (SPEC.md
// § 27.4), once its user turned that on (config give_games, off by default) and for as long as the server lets its
// consoles do so (`offline.peers`, read with the permit this console keeps of it).
//
// At an install, note() keeps the map of the package beside the game (install/given, lantern_app/given_games): a few
// kilobytes, never the package. While the setting is on, action/peer_flow serves those games through the same gate as
// its files, to who shows a permit of the server alone: to the consoles of this console's account, or to all of the
// server's when its user chose so. This flow holds what checks the permits (the SDK's OfflineHolder), asks the server
// each minute what it withdrew and each day for this console's card, on a thread of its own that ends with the
// sharing; and says no while the battery is low and the console not charging.
//
// One server at a time: the first this console is signed in to that lets its consoles give (the gate takes one).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <optional>
#include <string>

#include <lantern/lantern.hpp>

#include "download/queue.hpp"
#include "install/given.hpp"
#include "lantern_app/given_games.hpp"

namespace give_flow
{

enum Whom { Nobody = 0, Mine = 1, Everyone = 2 };   // config give_games

// Below this, and not charging, the console gives nothing.
constexpr int BATTERY_LEAST = 20;
// `level` from 0 to 100, below 0 when it is not known (a console that cannot say gives).
bool battery_allows(int level, bool charging);

// The games this console may give, whatever the setting.
std::shared_ptr<lantern_app::GivenShelf> shelf();

// After the install of `job`'s package, on the thread that ran it: its map kept when the console holds enough of it.
// `index` is the list of its chunks as its server gave it, nothing when it has none. Costs a few small reads; never
// fails the install.
void note(const download::Job& job, install::HeadsSource& source, const install::Package& package, install::Console& console,
          const std::optional<lantern::ChunkIndex>& index);

// For action/peer_flow, which calls both under its own lock. start(): who checks the permits from now on, null when
// this console gives no game (the setting off, no HTTPS, no server that lets its consoles give); `peer_uid` and `spki`
// are what this console shows as a peer. stop(): after the gate that used it is gone.
lantern::OfflineHolder* start(const std::string& peer_uid, const std::optional<lantern::Digest>& spki);
void                    stop();
// Whether it gives now: asked for each request.
bool may_give();
// Whether start() gave a holder that still runs.
bool giving();

// What Preferences says of it: how many games, to whom, or why not now. "" while the setting is off.
std::string says();
// Whether a server this console is signed in to lets its consoles give games.
bool offered();

}   // namespace give_flow
