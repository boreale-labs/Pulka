// library/installed.cpp: the console's titles by game (a base game, its
// update, its add-ons; an update or add-ons without their base game), the
// version a game runs, a game found among a catalogue's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/installed.hpp"

using namespace library;

namespace
{
constexpr uint64_t ASTER = 0x0100000000010000ull, COMET = 0x0100000000020000ull;

void test_grouping()
{
    const std::map<uint64_t, uint32_t> on_console = {
        { ASTER, 0 },                      // base
        { ASTER + 0x800, 131072 },         // its update
        { ASTER + 0x1001, 0 },             // two add-ons
        { ASTER + 0x1002, 65536 },
        { COMET + 0x800, 65536 },          // an update alone (the game on a card)
        { 0, 5 },                          // nothing
    };
    const auto games = installed_games(on_console);
    if (!CHECK(games.size() == 2)) return;
    CHECK(games[0].id == ASTER && games[0].base && games[0].update == 131072);
    CHECK(games[0].dlcs == (std::vector<uint64_t>{ ASTER + 0x1001, ASTER + 0x1002 }));
    CHECK(running_version(games[0]) == 131072);
    CHECK(games[1].id == COMET && !games[1].base && games[1].update == 65536 && games[1].dlcs.empty());
    CHECK(installed_games({}).empty());
    InstalledGame plain;
    plain.version = 3;
    CHECK(running_version(plain) == 3);
}

// A Switch 2 Edition is listed under the first Switch game: alone, or beside it.
void test_editions()
{
    constexpr uint64_t EDITION = 0x0400000000010001ull, OTHER = 0x0400000000020001ull, SWITCH2 = 0x0400000000030000ull;
    const auto games = installed_games({ { ASTER, 65536 }, { EDITION, 131072 }, { ASTER + 0x800, 196608 }, { OTHER, 7 }, { SWITCH2, 1 } });
    if (!CHECK(games.size() == 3)) return;
    CHECK(games[0].id == ASTER && games[0].base && games[0].first && games[0].version == 65536);
    CHECK(games[0].edition == EDITION && games[0].edition_version == 131072 && running_version(games[0]) == 196608);
    CHECK(games[1].id == COMET && games[1].base && !games[1].first && games[1].edition == OTHER);
    CHECK(games[1].version == 7 && running_version(games[1]) == 7);   // the edition's own, alone
    CHECK(games[2].id == SWITCH2 && games[2].base && games[2].first && !games[2].edition);   // a Switch 2 game of its own
}

void test_title_of()
{
    std::vector<Title> titles(2);
    titles[0].id = COMET;
    titles[1].id = ASTER;
    CHECK(title_of(titles, ASTER) == 1 && title_of(titles, 0x0100000000030000ull) == -1);
}
}   // namespace

int main()
{
    test_grouping();
    test_editions();
    test_title_of();
    return CHECK_DONE("installed games: by game, the version run, found in a catalogue passed");
}
