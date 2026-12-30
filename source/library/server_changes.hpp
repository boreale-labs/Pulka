// server_changes — what differs between two readings of the servers list
// (servers.json), for what Pulka keeps of a server: the kit's screen of the
// servers changes it without saying which one (action/server_screen_flow).
// Plain C++ for the host tests (tests/server_changes).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include "lantern_kit/servers.hpp"

namespace library
{

struct ServerChanges
{
    // Off the list, or signed out: as they were before.
    std::vector<lantern_kit::Server> left;
    // Read again: gone, signed in to anew, renamed or at another address.
    std::vector<std::string> stale;
    // Those of `stale` whose addresses changed: what failed there may work now.
    std::vector<std::string> moved;
    bool                     any = false;   // anything at all, the order included
};

ServerChanges server_changes(const std::vector<lantern_kit::Server>& before, const std::vector<lantern_kit::Server>& now);

}   // namespace library
