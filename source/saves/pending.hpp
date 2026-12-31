// pending — the note on the SD card that a save is being written by a restore
// (saves/restore.hpp): data_dir()/saves/<TITLE ID>/pending_<user>.json, one per
// game and user, written before anything is erased and removed once the save is
// whole. Found at the next start, the restore was cut. Plain C++, host-tested
// (tests/save_pending).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "saves/restore.hpp"

namespace save_pending
{

constexpr int SCHEMA = 1;

struct Note
{
    uint64_t    title_id = 0, uid0 = 0, uid1 = 0;
    std::string kept = {};         // the file name, beside, of the save as it was before
    std::string target_sha = {};   // what was being written (save_archive::Content)
    std::string game = {};
    std::string date = {}, time = {};   // when the restore started
};

std::string path_of(const std::string& data_dir, const Note& note);

// The note written. One already there is left as it is (it names the save before the first cut);
// one a newer version wrote is never touched: Failed.
save_restore::Mark add(const std::string& data_dir, const Note& note);

// The note of that game and user removed, unless a newer version wrote it.
void remove(const std::string& data_dir, const Note& note);

// Every note on the card this version reads.
std::vector<Note> list(const std::string& data_dir);

// Whether that game and user have one.
bool has(const std::string& data_dir, uint64_t title_id, uint64_t uid0, uint64_t uid1);

}   // namespace save_pending
