// local_saves_flow — the games' saves copied to the SD card (saves/local_backups), with a history
// of what each copy holds (saves/history): the save of every user of the console that has one, as a
// zip, only when it holds something new, the last few of each user kept. Made by hand from the
// storage screen (a game) or Preferences (every game), by itself before an update installs
// (download_flow) and, when asked, as Pulka opens. Copies are only ever read from the console.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace local_saves_flow
{

struct Outcome
{
    size_t      copies = 0;      // the zips made
    size_t      unchanged = 0;   // saves already kept as they are
    std::string error;           // the first thing that failed ("" when none)
};

// What the history says of a game beside its saves. From the UI thread (installed_flow).
struct About
{
    std::string game;            // "" when the console does not name it
    uint32_t    version = 0;
};
About about(uint64_t title_id);

// The copies of game `title_id` (its base game's id), then the old ones deleted. Reads the saves and
// writes the SD card: on a worker thread. A user with no save of the game has no copy; none is not an error.
Outcome back_up_game(uint64_t title_id, const About& about);

// "Back up the saves" of the storage screen: back_up_game on a worker, then what it made.
void open(uint64_t title_id, const std::string& name);

// "Copy all saves now" of Preferences: every game with a save, every user, on a worker, with a
// dialog that says how far it got and may stop it. `after` once it ends.
void open_all(const std::function<void()>& after = {});

// "Import JKSV and Checkpoint copies" of Preferences: what those apps left on the SD card, taken
// into the history (saves/foreign) on a worker, then what was left out and why. No save of the
// console is written. `after` once it ends.
void import_other(const std::function<void()>& after = {});

// Every game with a save, every user, copied without a dialog: the console's games read first, then a
// worker; `cancel` stops before the next game, `done` on the UI thread. When another copy of every save
// or an import runs, `done` is called at once with nothing made. From the UI thread.
void copy_all(const std::shared_ptr<std::atomic<bool>>& cancel, const std::function<void(const Outcome&)>& done);

// Once a run, when the preference asks or the saves go to a server: the same, silent unless something
// was copied or failed, then sent (save_sync_flow).
void at_start();

// "Restore a saved copy" of the storage screen: the copies of the game on the SD card (back_up_game's),
// the newest first; the one picked replaces the save of its user, the save it replaces kept beside
// them first and put back if anything goes wrong.
void open_restore(uint64_t title_id, const std::string& name);

// A restore that was cut (saves/pending.hpp), found as Pulka opens: the save
// before it is offered back. Removed without a word when the save turns out
// whole.
void recover_at_start();

}   // namespace local_saves_flow
