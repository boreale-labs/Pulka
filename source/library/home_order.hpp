// home_order — which games the console is asked about first: those of Home's
// first row, the ones its play log saw last.
//
// Plain C++ for the host tests (tests/library_home_order).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "bl_playtime.h"

namespace library
{

// The games of the log's last `most` entries (base games), the latest first.
std::vector<uint64_t> played_lately(const BlPlayLog& log, size_t most);

// The order to ask the console about its games in: those of Home's first row
// before the others. The ones of `lately` first, then by when they were last
// played as far as is known (0: not), then as they come. Indexes of `games`.
struct LastPlayed
{
    uint64_t id = 0, when = 0;
};
std::vector<size_t> home_first(const std::vector<LastPlayed>& games, const std::vector<uint64_t>& lately);

}   // namespace library
