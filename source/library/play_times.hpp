// play_times — the games' play times over the file the Boréale homebrews
// share (boreale-link's bl_playtime, config/boreale/cache/playtime.txt): the
// console is asked only for the games the play log names since they were last
// read, by Pulka or by PlayGuard.
//
// Plain C++ for the host tests (tests/library_play_times). One thread at a time.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "bl_playtime.h"

namespace library
{

class PlayTimes
{
  public:
    PlayTimes();
    PlayTimes(const PlayTimes&) = delete;
    PlayTimes& operator=(const PlayTimes&) = delete;

    // Before any time is asked: the file under `root` read (the first time),
    // then the games the log names since dropped. False when the log cannot be
    // read: nothing is held nor saved, every game is to be asked.
    bool refresh(const std::string& root, const BlPlayLog& log);
    // `id`'s statistics when they still hold; nullptr: ask the console.
    const BlPlayTime* get(uint64_t id) const { return bl_playtime_get(&this->store, id); }
    // What was known of `id` before refresh() dropped it, to show until the
    // console answers; nullptr when there was nothing, or when the file was of
    // another log (none of it kept).
    const BlPlayTime* before(uint64_t id) const;
    // What the console said of a game (all zero: never played); not for one it did not answer about.
    bool put(const BlPlayTime& value) { return bl_playtime_put(&this->store, &value); }
    bool save(const std::string& root) const { return bl_playtime_save(&this->store, root.c_str()); }

  private:
    std::vector<BlPlayTime> room, earlier;
    BlPlayTimes             store;
    bool                    loaded = false;
};

}   // namespace library
