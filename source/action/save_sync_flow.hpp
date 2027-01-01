// save_sync_flow — the copies of the games' saves (local_saves_flow) sent to a
// Lantern server the person chose, encrypted on this console with their save
// key (lantern_app/save_sync): choosing the server, the key and its recovery
// phrase (the kit's screen), sending by itself as Pulka opens and after copies
// are made, or when asked, and saying what came of it. Nothing is written into
// a save.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "lantern_kit/servers.hpp"

namespace save_sync_flow
{

// Whether a server was chosen and may be sent saves. Small files read: from any thread.
bool on();
// Once at start-up, before any screen: the yes of a server chosen before saves
// were a service (SPEC.md § 5.12) is recorded.
void carry_consent();
// What "Manage" of a server's page opens, once its saves are on: this sync, and
// the saves the server keeps.
void manage(const lantern_kit::Server& server);
// What the settings show: the server's name ("" when none), and how the last
// sending ended ("" before the first).
std::string server_name();
std::string last_result();

// "Send to a server" of Preferences: the server picked among those signed in
// to, or none; then what it takes to send (a yes naming it, the key). `after`
// once something changed.
void choose(const std::function<void()>& after);
// "Sync now": every save copied, then sent, with a dialog that may stop it.
void send_now(const std::function<void()>& after);
// The same sending without a word, unless something went or cannot go: as
// Pulka opens and after copies are made. From the UI thread.
void send_quietly();
// The recovery phrase of the key, shown.
void show_phrase();

// A save put back from the copy `file` ("" for one that is not of the card):
// what follows is no longer what was last sent. Blocking: on a worker thread.
void restored(uint64_t title_id, uint64_t uid0, uint64_t uid1, const std::string& file);

}   // namespace save_sync_flow
