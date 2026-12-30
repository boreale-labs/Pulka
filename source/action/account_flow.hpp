// account_flow — a Lantern server's page and the person's account on it, on
// the kit's screens (activity/server_info_activity, server_account_activity),
// and signing out from the account, which the server is told of (lantern_app/account). A
// console that signed in before Pulka asked for the account keeps its access
// as it is: its account's screen, and the bell (activity/insight_notices),
// offer to sign in again. Its messages with the people who run the server are
// the kit's (action/server_messages_flow). UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>

#include "lantern_kit/servers.hpp"
#include "util/server_space.hpp"

namespace account_flow
{

// The server's access changed: signed in again, or out. Its catalogue read
// before is forgotten already.
using Changed = std::function<void(bool signed_in)>;

// "My account" on `server`, with what it lets this console see.
void open(const lantern_kit::Server& server, Changed changed = nullptr);
// Which of the servers this console is signed in to: at once when there is one.
void choose();
// "Messages" on `server`: the kit's conversation (action/server_messages_flow).
void open_messages(const lantern_kit::Server& server, Changed changed = nullptr);
// What it said of itself in this run (its name, its picture), else its name
// and address of servers.json.
server_space::Server known(const lantern_kit::Server& server);
// "Server": who runs it, its address and key, the way to the account.
void open_server(const lantern_kit::Server& server, Changed changed = nullptr);

// The sign-in screen, for more than the access kept now gives: that one stays
// until the new one is kept, so leaving the screen changes nothing. `then`:
// after it is kept.
void sign_in_again(const lantern_kit::Server& server, Changed changed = nullptr, std::function<void()> then = nullptr);

}   // namespace account_flow
