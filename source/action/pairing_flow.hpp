// pairing_flow — signing this console in to a Lantern server, on the kit's
// screens (action/lantern_sign_in_flow), and what Pulka adds: the bell's
// entries about that server, and an access a download still reads with.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>

#include "lantern_kit/servers.hpp"

namespace pairing_flow
{

// The bell's entry that offers to sign in again, by the server's id
// (activity/insight_notices sets it).
constexpr const char* ACCOUNT_NOTICE = "account.";

// `server` is in servers.json already. `done(true)` once signed in and the
// screen closed; `done(false)` when it was left, refused or failed (the
// person was told).
void start(const lantern_kit::Server& server, std::function<void(bool paired)> done);

// What Pulka reads again of `server` with its new access, however it was
// signed in to (start() does it).
void signed_in(const lantern_kit::Server& server);
// What Pulka kept about `server`'s access, once it is signed out or removed.
void gone(const lantern_kit::Server& server);

// `server` in servers.json as never signed in to: once its credentials are
// erased (action/account_flow signs out and tells the server).
void forget(const lantern_kit::Server& server);

}   // namespace pairing_flow
