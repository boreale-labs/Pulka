// server_backup_flow — Pulka's own backups (util/own_backup) kept encrypted
// on a Lantern server: the kit's screen (action/app_backup_flow) given what a
// backup holds and how it comes back, which of the servers offer it, and the
// one of the day. The server reads none of it; the servers and their accesses
// are in no backup.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "action/account_flow.hpp"
#include "action/app_backup_flow.hpp"
#include "lantern_kit/servers.hpp"

namespace server_backup_flow
{

// Once the first screen is there: the backup of the day, in the background,
// when the user agreed to it. Without a network nothing is said and the next
// start tries again; what a retry would not mend goes to the bell.
void start();

// The servers signed in to that offer them, as last read (action/library_flow),
// and the one agreed to even while it does not answer. UI thread only.
std::vector<lantern_kit::Server> offering();
bool    offered_by(const lantern_kit::Server& server);
// Whether one asks to sign in again first: this console's access is older than
// that right.
bool    again(const lantern_kit::Server& server);
int64_t last();   // the last one sent (POSIX), 0: none

// `changed`: told when the user signed in again from there (account_flow).
void open(const lantern_kit::Server& server, account_flow::Changed changed = nullptr);
void choose();   // the server first, when several offer them

// What the kit's flow is given of Pulka's backup, for who sends the one of the
// day (server_sync_flow, "Synchronise" on "My account").
app_backup_flow::App app_of(account_flow::Changed changed = nullptr);

}   // namespace server_backup_flow
