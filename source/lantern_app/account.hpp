// Who runs a Lantern server and the person's account there (SPEC.md § 4.2,
// § 5.8), as the kit's shared screens show them (util/server_space.hpp). Every
// call blocks, off the UI thread, on the connection it is given.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "lantern_kit/session.hpp"
#include "lantern_kit/servers.hpp"
#include "util/server_space.hpp"

namespace lantern_app
{

struct ServerReply
{
    server_space::Got    got = server_space::Got::FAILED;
    std::string          detail;
    server_space::Server server;
    suspension::Notice   suspension{};   // with SUSPENDED
};
// What the server says of itself, its picture checked against the digest it
// announced, its key against the one kept when this console signed in.
ServerReply read_server(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store);

// The account, its devices and its activity: what this console's token may
// read of it. A server without accounts gives what its handshake says.
server_space::AccountReply read_account(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store);

// The server forgets the account's activity; false, with why.
bool clear_activity(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store, std::string* why);

}   // namespace lantern_app
