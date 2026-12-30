// library/charts: which games enter each chart, their order and figure, an
// edition left out behind its game, no chart of one or two games.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/charts.hpp"

using namespace library;

namespace
{
ChartGame game(uint64_t id, const char* name, int score, int trend = 0, int critics = 0, int players = 0, int local = 0)
{
    ChartGame g;
    g.id = g.game = id;
    g.name = name;
    g.renown = { score, trend, critics };
    g.players = players;
    g.local = local;
    return g;
}

// The ids of a chart, in its order.
std::vector<uint64_t> ids(Chart chart, const std::vector<ChartGame>& games)
{
    std::vector<uint64_t> out;
    for (const Ranked& r : rank_chart(chart, games)) out.push_back(games[r.index].id);
    return out;
}
using Ids = std::vector<uint64_t>;
}   // namespace

int main()
{
    // Each chart has a word of its own: they are in the i18n keys and in config.json.
    CHECK(std::string(chart_word(Chart::Score)) == "score" && std::string(chart_word(Chart::Trending)) == "trending");
    CHECK(std::string(chart_word(Chart::Critics)) == "critics" && std::string(chart_word(Chart::Players)) == "players");
    CHECK(std::string(chart_word(Chart::Gems)) == "gems" && std::string(chart_word(Chart::Local)) == "local");
    CHECK(std::size(CHARTS) == 6);
    // A server's are the specification's, found by them; anything else is a shelf.
    CHECK(server_chart("most-played") == Chart::MostPlayed && server_chart("rising") == Chart::Rising);
    CHECK(server_chart("most-installed") == Chart::MostInstalled && server_chart("most-downloaded") == Chart::MostDownloaded);
    CHECK(!server_chart("") && !server_chart("score") && !server_chart("most-finished"));
    for (const Chart c : SERVER_CHARTS) CHECK(chart_value(c, game(1, "a", 90, 90, 90, 90, 90)) == 0);

    // The thresholds, on both sides of each.
    CHECK(chart_value(Chart::Score, game(1, "a", 20)) == 20 && chart_value(Chart::Score, game(1, "a", 19)) == 0);
    CHECK(chart_value(Chart::Trending, game(1, "a", 20, 25)) == 25);
    CHECK(chart_value(Chart::Trending, game(1, "a", 19, 300)) == 0 && chart_value(Chart::Trending, game(1, "a", 90, 24)) == 0);
    CHECK(chart_value(Chart::Trending, game(1, "a", 90, -50)) == 0);
    CHECK(chart_value(Chart::Critics, game(1, "a", 0, 0, 88)) == 88);   // whatever its score
    CHECK(chart_value(Chart::Players, game(1, "a", 0, 0, 0, 71)) == 71);
    CHECK(chart_value(Chart::Gems, game(1, "a", 39, 0, 0, 80)) == 80);
    CHECK(chart_value(Chart::Gems, game(1, "a", 40, 0, 0, 80)) == 0 && chart_value(Chart::Gems, game(1, "a", 39, 0, 0, 79)) == 0);
    CHECK(chart_value(Chart::Gems, game(1, "a", 0, 0, 0, 95)) == 0);   // Atlas does not know how known it is
    CHECK(chart_value(Chart::Local, game(1, "a", 0, 0, 0, 0, 34)) == 34);

    // IGDB's rating, once enough players voted.
    GameSignals s;
    s.igdb.rating = 91;
    s.igdb.count = IGDB_TRUSTED - 1;
    CHECK(igdb_rating(s) == 0);
    s.igdb.count = IGDB_TRUSTED;
    CHECK(igdb_rating(s) == 91);
    CHECK(igdb_rating(GameSignals{}) == 0);

    // By the figure, then the better known, then the name whatever its case and accents.
    const std::vector<ChartGame> games = {
        game(1, "Zeal", 50, 0, 80), game(2, "\xC3\x89" "cho", 50, 0, 80), game(3, "Fable", 50, 0, 80),
        game(4, "Known", 90, 0, 80), game(5, "Best", 20, 0, 95), game(6, "None", 99),
    };
    CHECK(ids(Chart::Critics, games) == (Ids{ 5, 4, 2, 3, 1 }));
    CHECK(rank_chart(Chart::Critics, games)[0].value == 95);
    CHECK(ids(Chart::Score, games) == (Ids{ 6, 4, 2, 3, 1, 5 }));

    // Under three games, no chart.
    CHECK(ids(Chart::Local, games).empty());
    CHECK(ids(Chart::Score, { game(1, "a", 50), game(2, "b", 60) }).empty());
    CHECK(ids(Chart::Score, { game(1, "a", 50), game(2, "b", 60), game(3, "c", 70) }) == (Ids{ 3, 2, 1 }));
    CHECK(rank_chart(Chart::Score, {}).empty());

    // A game and its editions take one place: the game's own, else the first edition's.
    std::vector<ChartGame> editions = { game(10, "Game Deluxe", 90), game(11, "Game", 80), game(20, "Other Gold", 70),
                                        game(21, "Other Deluxe", 60), game(30, "Third", 50) };
    editions[0].game = 11;
    editions[2].game = editions[3].game = 99;   // the game itself is on no server
    CHECK(ids(Chart::Score, editions) == (Ids{ 11, 20, 30 }));
    // An edition does not enter a chart its game is not in, unless nothing is known of the game itself.
    std::vector<ChartGame> gems = { game(1, "a", 30, 0, 0, 90), game(2, "b", 30, 0, 0, 89), game(3, "c", 30, 0, 0, 88),
                                    game(40, "Known", 55, 0, 0, 95), game(41, "Known Deluxe", 30, 0, 0, 95) };
    gems[4].game = 40;
    CHECK(ids(Chart::Gems, gems) == (Ids{ 1, 2, 3 }));
    gems[3] = game(40, "Known", 0);
    CHECK(ids(Chart::Gems, gems) == (Ids{ 41, 1, 2, 3 }));

    return CHECK_DONE("library_charts");
}
