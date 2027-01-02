// read_progress — where the first read of the console's games is, and what is said of it on
// screen (view/reading_view): nothing while it is about to end, a small card while Pulka can be
// used meanwhile, a whole screen when next to nothing is known of the games yet. How long is left is
// told from how long the games already read took.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace library
{

struct ReadProgress
{
    bool        reading = false;
    size_t      known = 0;      // the games the last start already knew
    size_t      done = 0, total = 0;
    std::string name;           // the game being read, or the last one read while it has no name yet
    int64_t     elapsed_ms = 0;
};

// 0 to 100; 100 only once every game is read.
int percent(const ReadProgress& p);

// How long the games left should take; nothing before one is read.
std::optional<int64_t> left_ms(const ReadProgress& p);

enum class ReadShown
{
    NOTHING,
    CARD,
    SCREEN,
};

// What to show of it: `before` is what is on screen, kept until the read ends rather than blinking
// as the time left changes. The screen is for a console hardly any of whose games is known.
ReadShown read_shown(const ReadProgress& p, ReadShown before);

}   // namespace library
