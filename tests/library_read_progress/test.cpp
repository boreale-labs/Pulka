// library/read_progress: the share read, the time left, and when it is said on a card or a screen.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/read_progress.hpp"

using namespace library;

namespace
{
ReadProgress at(size_t known, size_t done, size_t total, int64_t ms)
{
    return { .reading = true, .known = known, .done = done, .total = total, .name = "", .elapsed_ms = ms };
}

void test_share()
{
    CHECK(percent({}) == 0);
    CHECK(percent(at(0, 0, 280, 0)) == 0);
    CHECK(percent(at(0, 120, 280, 0)) == 42);
    CHECK(percent(at(0, 279, 280, 0)) == 99);
    CHECK(percent(at(0, 280, 280, 0)) == 100);
    CHECK(percent(at(0, 9, 4, 0)) == 100);
}

void test_left()
{
    CHECK(!left_ms(at(0, 0, 10, 5000)));
    CHECK(left_ms(at(0, 2, 10, 1000)) == 4000);
    CHECK(left_ms(at(0, 10, 10, 1000)) == 0);
}

void test_shown()
{
    using enum ReadShown;
    CHECK(read_shown({}, SCREEN) == NOTHING);              // over: gone
    CHECK(read_shown(at(0, 1, 280, 500), NOTHING) == NOTHING);   // too early to tell
    CHECK(read_shown(at(0, 2, 280, 1000), NOTHING) == SCREEN);   // nothing known: 139 s left
    CHECK(read_shown(at(270, 2, 280, 1000), NOTHING) == CARD);
    CHECK(read_shown(at(5, 2, 280, 1000), NOTHING) == SCREEN);   // the first start was cut short
    CHECK(read_shown(at(280, 200, 280, 1000), NOTHING) == NOTHING);   // a warm start: 400 ms left
    CHECK(read_shown(at(0, 0, 280, 1000), NOTHING) == SCREEN);   // the first game takes long
    CHECK(read_shown(at(0, 0, 1, 1000), NOTHING) == NOTHING);
    CHECK(read_shown(at(280, 279, 280, 9000), CARD) == CARD);    // stays to its end
    CHECK(read_shown(at(0, 0, 0, 9000), NOTHING) == NOTHING);    // no game at all
}
}   // namespace

int main()
{
    test_share();
    test_left();
    test_shown();
    return CHECK_DONE("library read progress: the share read, the time left, when it is said and where");
}
