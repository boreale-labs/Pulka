// library/play_since: the games with an entry in the console's play log since
// the last read; every game asked for when the log cannot tell: none kept,
// another log, one that turned over, too much since, not readable.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/play_since.hpp"

using namespace library;

namespace
{
constexpr uint64_t ASTER = 0x0100000000010000ull, COMET = 0x0100000000020000ull;

struct Log
{
    uint64_t               start = 0;
    std::vector<PlayEntry> entries;
    size_t                 at_most = 1000;   // entries given back in one read
    uint64_t               broken = UINT64_MAX;
    size_t                 read = 0;         // entries read in all

    PlayLog log()
    {
        return { .range = [this](uint64_t* s, uint64_t* e) {
                    *s = this->start;
                    *e = this->start + this->entries.size();
                    return true;
                },
                 .read = [this](uint64_t index, size_t max) {
                     std::vector<PlayEntry> out;
                     for (uint64_t i = index - this->start; i < this->entries.size() && out.size() < std::min(max, this->at_most); i++) {
                         if (this->start + i >= this->broken) break;
                         out.push_back(this->entries[i]);
                     }
                     this->read += out.size();
                     return out;
                 } };
    }
};

Log some()
{
    Log l;
    for (uint64_t i = 0; i < 600; i++) l.entries.push_back({ ASTER, 1000 + i });
    return l;
}

void test_since()
{
    Log              l = some();
    const PlayedSince first = played_since(l.log(), {});
    CHECK(!first.games && first.mark.upto == 600 && first.mark.when == 1599);
    // Nothing since: no game, and next to nothing read.
    l.read = 0;
    PlayedSince now = played_since(l.log(), first.mark);
    CHECK(now.games && now.games->empty() && now.mark == first.mark && l.read == 2);
    // Comet played, by its own title id or another program's of it; entries about no game between.
    l.entries.push_back({ 0, 1700 });
    l.entries.push_back({ COMET, 1701 });
    l.entries.push_back({ COMET + 1, 1702 });
    for (int i = 0; i < 300; i++) l.entries.push_back({ 0, 1703 });
    for (const size_t at_most : { 1000, 7 }) {
        l.at_most = at_most;
        now = played_since(l.log(), first.mark);
        CHECK(now.games && *now.games == std::set<uint64_t>{ COMET } && now.mark.upto == 903 && now.mark.when == 1703);
    }
}

void test_cannot_tell()
{
    Log            l = some();
    const PlayMark mark = played_since(l.log(), {}).mark;
    // Shorter than it was; as long, but another one (a reset, the console's other system).
    Log shorter = l;
    shorter.entries.resize(100);
    CHECK(!played_since(shorter.log(), mark).games && played_since(shorter.log(), mark).mark.upto == 100);
    Log other = l;
    for (PlayEntry& e : other.entries) e.when += 5;
    other.entries.push_back({ COMET, 9000 });
    CHECK(!played_since(other.log(), mark).games && played_since(other.log(), mark).mark.upto == 601);
    // Its oldest entries gone, past where the last read ended.
    Log turned = l;
    turned.start = 600;
    CHECK(!played_since(turned.log(), mark).games);
    // Too many since.
    Log much = l;
    much.entries.resize(600 + PLAY_SINCE_MAX, { COMET, 2000 });
    CHECK(played_since(much.log(), mark).games.has_value());
    much.entries.push_back({ COMET, 2000 });
    CHECK(!played_since(much.log(), mark).games);
    // Not readable: the middle, the end (no mark either), nothing at all.
    Log broken = l;
    broken.entries.resize(1200, { COMET, 2000 });

    broken.broken = 900;
    CHECK(!played_since(broken.log(), mark).games && played_since(broken.log(), mark).mark.upto == 0);
    Log empty;
    CHECK(!played_since(empty.log(), mark).games && played_since(empty.log(), mark).mark == PlayMark{});
    PlayLog closed = l.log();
    closed.range = [](uint64_t*, uint64_t*) { return false; };
    CHECK(!played_since(closed, mark).games && played_since(closed, mark).mark == PlayMark{});
}

void test_home_first()
{
    Log l = some();
    l.entries.push_back({ COMET + 1, 1700 });
    l.entries.push_back({ 0, 1701 });
    for (const size_t at_most : { 1000, 7 }) {
        l.at_most = at_most;
        CHECK(played_lately(l.log(), 512) == (std::vector<uint64_t>{ COMET, ASTER }));
    }
    CHECK(played_lately(l.log(), 2) == std::vector<uint64_t>{ COMET });
    Log empty;
    CHECK(played_lately(empty.log(), 512).empty());
    // The log's first, then by what is known, the others as they came.
    constexpr uint64_t OTHER = 0x0100000000030000ull;
    const std::vector<LastPlayed> games = { { OTHER, 0 }, { OTHER + 0x10000, 50 }, { ASTER, 0 }, { OTHER + 0x20000, 0 }, { COMET, 10 }, { OTHER + 0x30000, 60 } };
    CHECK(home_first(games, { COMET, ASTER }) == (std::vector<size_t>{ 4, 2, 5, 1, 0, 3 }));
    CHECK(home_first(games, {}) == (std::vector<size_t>{ 5, 1, 4, 0, 2, 3 }) && home_first({}, { COMET }).empty());
}
}   // namespace

int main()
{
    test_home_first();
    test_since();
    test_cannot_tell();
    return CHECK_DONE("library play since: the games played since the last read, every game when the log cannot tell");
}
