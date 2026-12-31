// save_restore_flow — the console's side of saves/restore: whether a save may
// be written at all, and the run over the save of a user (core/saves.h).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <mutex>
#include <string>

#include "core/saves.h"
#include "saves/restore.hpp"

namespace save_restore_flow
{

// True, and said why, when no save may be written now: read-only mode, a
// Switch 2 (writing one is not proven there), or a game open behind the app.
bool refused();

// One save is mounted at a time (core/saves.h): held by whoever mounts one.
std::mutex& mount_lock();

// The save of `user` for the game replaced by `zip` (save_restore::run). On a
// worker thread; HOME is blocked and the exit held back meanwhile.
save_restore::Outcome run(const CoreSaveUser& user, uint64_t title_id, const std::string& zip, const std::string& kept, std::string* why);

}   // namespace save_restore_flow
