// save_restore — a game's save replaced by an archive (saves/archive.hpp)
// without losing the one in place: it is first copied to the SD card and that
// copy read back, then the archive written and read back, and the copy put
// back should anything fail. Plain C++ over the three calls of a mounted save
// (core/saves.h), host-tested with a journalled stand-in (tests/save_restore).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace save_restore
{

// A save's journal holds so much between two commits: what is written at most
// before one. A save this small is replaced in one commit, so a cut leaves the
// old one. STEP when the console does not say how large the journal is.
constexpr size_t STEP = 512 * 1024;

// Half the journal, so that a step and what the file system notes beside it fit.
size_t step_for(uint64_t journal);

// The note on the card that a save is being written (saves/pending.hpp).
enum class Mark
{
    Made,      // this run's: removed when the save is whole again
    Already,   // an earlier cut left one: it stays unless this run succeeds
    Failed,    // it could not be written: nothing is
};

struct Save
{
    std::function<bool(bool writable, std::string* root)> mount;    // one at a time
    std::function<bool()>                                 commit;
    std::function<void()>                                 unmount;   // what was not committed is lost

    // The rest may be left empty. `space`: the save's size and its journal's, false when unknown.
    std::function<bool(uint64_t* size, uint64_t* journal)> space = {};
    std::function<bool(uint64_t size)>                     extend = {};   // the save made that large
    std::function<Mark(const std::string& target_sha)>     mark = {};     // before anything is erased
    std::function<void()>                                  unmark = {};
    std::string                                            no_room = {}, mark_failed = {};   // the two said by `why`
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

// What a restore that was cut left behind. Reads only.
enum class Left
{
    Restored,     // the save is the archive that was being written
    AsBefore,     // the save is the copy made before
    Changed,      // neither: half written, or played on since
    Unreadable,   // the save could not be opened or read
    NoCopy,       // the copy made before is gone or does not hold
};
Left look(const Save& save, const std::string& kept, const std::string& target_sha);

}   // namespace save_restore
