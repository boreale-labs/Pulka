// action/game_stand.cpp: what a game's page answers first, and what its first button does.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/game_stand.hpp"

#include "check.h"

using namespace game_stand;

int main()
{
    // Not on the console: a server has it, only its add-ons, or nobody does.
    CHECK(of({ .served = true, .base = true, .updates = 1, .dlcs = 2 }) == Stand::Absent);
    CHECK(of({ .served = true, .dlcs = 2 }) == Stand::Baseless);
    CHECK(of({}) == Stand::Unknown);
    CHECK(first({ .served = true, .base = true }) == First::Get);
    CHECK(first({ .served = true, .dlcs = 2 }) == First::Get);
    CHECK(first({}) == First::Read);

    // On the console: the update before the add-ons.
    CHECK(of({ .installed = true, .served = true, .updates = 1, .dlcs = 2 }) == Stand::ToUpdate);
    CHECK(of({ .installed = true, .served = true, .dlcs = 2 }) == Stand::ToComplete);
    CHECK(of({ .installed = true, .served = true }) == Stand::UpToDate);
    CHECK(first({ .installed = true, .served = true, .updates = 1 }) == First::Get);
    CHECK(first({ .installed = true, .served = true }) == First::Play);

    // On no server read: never said to be up to date.
    CHECK(of({ .installed = true }) == Stand::Alone);
    CHECK(first({ .installed = true }) == First::Play);

    // In the downloads: that, whatever else is known.
    CHECK(of({ .installed = true, .served = true, .updates = 1, .queued = true }) == Stand::Coming);
    CHECK(of({ .queued = true }) == Stand::Coming);
    CHECK(first({ .installed = true, .served = true, .queued = true }) == First::Follow);

    // Placed for a launcher: it is there, the console cannot start it.
    CHECK(of({ .installed = true, .placed = true, .served = true }) == Stand::UpToDate);
    CHECK(!can_play({ .installed = true, .placed = true }));
    CHECK(first({ .installed = true, .placed = true, .served = true }) == First::Read);
    CHECK(!can_play({ .served = true, .base = true }));
    CHECK(can_play({ .installed = true, .queued = true }));

    return CHECK_DONE("game_stand: what a game's page answers first passed");
}
