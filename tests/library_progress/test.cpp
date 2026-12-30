// library/fetch_progress: the percentage of a fetch of several files, and none when a size is not known.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/fetch_progress.hpp"

using library::FetchProgress;

int main()
{
    FetchProgress two({ 1000, 3000 });
    CHECK(two.percent() == 0 && two.bytes() == 0);
    two.received(500);
    CHECK(two.percent() == 11);   // half of the first file, counted for nine tenths
    two.received(1000);
    CHECK(two.percent() == 22);   // all there, not yet read and kept
    two.next();
    CHECK(two.percent() == 25 && two.bytes() == 1000);
    two.received(9000);           // more than the index said (a newer file): no further than its share
    CHECK(two.percent() == 92);
    two.next();
    CHECK(two.percent() == 99 && two.bytes() == 10000);   // never 100 while the fetch goes on
    two.next();                                           // past the last file: nothing moves
    CHECK(two.percent() == 99);

    // A file given up still moves the figure to the next one.
    FetchProgress failed({ 1000, 1000 });
    failed.next();
    CHECK(failed.percent() == 50 && failed.bytes() == 0);

    // A size not known: no percentage, the bytes still counted.
    FetchProgress unknown({ 1000, 0 });
    unknown.received(400);
    CHECK(unknown.percent() == -1 && unknown.bytes() == 400);
    unknown.next();
    unknown.received(100);
    CHECK(unknown.percent() == -1 && unknown.bytes() == 500);

    CHECK(FetchProgress().percent() == -1);
    return CHECK_DONE("library_progress");
}
