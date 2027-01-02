// library/home_order: the games the play log saw last asked about first, the
// others by when they were last played as far as is known.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/home_order.hpp"

using namespace library;

namespace
{
constexpr uint64_t ASTER = 0x0100000000010000ull, COMET = 0x0100000000020000ull;

struct Log
{
    std::vector<BlPlayEntry> entries;
    size_t                   at_most = 1000;   // entries given back in one read

    BlPlayLog log()
    {
        return { [](void* ctx, uint64_t* start, uint64_t* end) {
                    *start = 0;
                    *end = ((const Log*)ctx)->entries.size();
                    return true;
                },
                 [](void* ctx, uint64_t index, BlPlayEntry* out, size_t max) {
                     const auto* l = (const Log*)ctx;
                     size_t      n = 0;
                     for (; n < std::min(max, l->at_most) && index + n < l->entries.size(); n++) out[n] = l->entries[index + n];
                     return n;
                 },
                 this };
    }
};

void test_home_first()
{
    Log l;
    for (uint64_t i = 0; i < 600; i++) l.entries.push_back({ ASTER, 1000 + i });
    l.entries.push_back({ COMET + 1, 1700 });   // another of its programs: the same game
    l.entries.push_back({ 0, 1701 });           // about no game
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
    return CHECK_DONE("library home order: the games the play log saw last first");
}
