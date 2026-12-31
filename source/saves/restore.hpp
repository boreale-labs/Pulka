// save_restore — a game's save replaced by an archive (saves/archive.hpp)
// without losing the one in place: it is first copied to the SD card and that
// copy read back, then the archive written and read back, and the copy put
// back should anything fail. Plain C++ over the three calls of a mounted save
// (core/saves.h), host-tested with a journalled stand-in (tests/save_restore).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <functional>
#include <string>

namespace save_restore
{

// A save's journal holds so much between two commits: what is written at most
// before one. A save this small is replaced in one commit, so a cut leaves the
// old one.
constexpr size_t STEP = 512 * 1024;

struct Save
{
    std::function<bool(bool writable, std::string* root)> mount;    // one at a time
    std::function<bool()>                                 commit;
    std::function<void()>                                 unmount;   // what was not committed is lost
};

enum class Outcome
{
    Done,
    Untouched,   // nothing was written: the save is as it was
    PutBack,     // writing failed: the save is as it was again
    Broken,      // writing and putting back failed: only the copy at `kept` is whole
};

// The save replaced by `zip`, the one in place copied to `kept` first. `why`
// says what failed (`mount_failed` when the save could not be opened).
Outcome run(const Save& save, const std::string& zip, const std::string& kept, const std::string& mount_failed, std::string* why);

}   // namespace save_restore
