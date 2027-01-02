// play_since — which games were played since the last read of the play times,
// from the console's play log alone. Asking the console how long a game was
// played takes it about half a second, a minute and a half for two hundred;
// a game without an entry in the log since the last read was not played: what
// was kept of it still holds.
//
// Plain C++ for the host tests (tests/library_play_since).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <vector>

namespace library
{

// Where a read of the log ended: the index after its last entry, and when
// that entry was written, which tells this log from another one (a console
// reset, or the other of its two systems, on the same SD card).
struct PlayMark
{
    uint64_t upto = 0;   // 0: none
    uint64_t when = 0;
    bool     operator==(const PlayMark&) const = default;
};

struct PlayEntry
{
    uint64_t app = 0;    // the game it is about, 0 when about none
    uint64_t when = 0;
};

// The console's log: its entries' indexes, [start, end[, and a few of them
// from `index` on (empty: not readable).
struct PlayLog
{
    std::function<bool(uint64_t* start, uint64_t* end)>     range;
    std::function<std::vector<PlayEntry>(uint64_t index, size_t max)> read;
};

struct PlayedSince
{
    PlayMark mark;                            // the log's end now, to keep once every game due was read
    std::optional<std::set<uint64_t>> games;  // those with an entry since (base games); nullopt: ask for every game
};

// More entries than this since: every game is asked for, the log left unread.
constexpr uint64_t PLAY_SINCE_MAX = 4096;

// Before any play time is read: a game played after it has its entry after the mark.
PlayedSince played_since(const PlayLog& log, const PlayMark& kept);

// The games of the log's last `most` entries (base games), the latest first.
std::vector<uint64_t> played_lately(const PlayLog& log, size_t most);

// The order to ask the console about its games in: those of Home's first row
// before the others. The ones of `lately` first, then by when they were last
// played as far as is known (0: not), then as they come. Indexes of `games`.
struct LastPlayed
{
    uint64_t id = 0, when = 0;
};
std::vector<size_t> home_first(const std::vector<LastPlayed>& games, const std::vector<uint64_t>& lately);

}   // namespace library
