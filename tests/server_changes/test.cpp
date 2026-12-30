// What Pulka has to read again after the servers list changed under it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>
#include <vector>

#include "check.h"
#include "library/server_changes.hpp"

using lantern_kit::Server;
using library::server_changes;

namespace
{
Server server(const std::string& id, const std::string& uid)
{
    Server s;
    s.id      = id;
    s.name    = id;
    s.wan_url = "https://" + id + ".example.org";
    s.uid     = uid;
    return s;
}

void test_changes()
{
    const std::vector<Server> two = { server("a", "ua"), server("b", "") };
    CHECK(!server_changes(two, two).any);

    // The order alone: nothing is read again, what joins them is.
    const auto swapped = server_changes(two, { two[1], two[0] });
    CHECK(swapped.any && swapped.stale.empty() && swapped.left.empty() && swapped.moved.empty());

    // Removed: it left.
    const auto removed = server_changes(two, { two[1] });
    CHECK(removed.any && removed.left.size() == 1 && removed.left[0].uid == "ua" && removed.stale == std::vector<std::string>{ "a" });

    // Signed out, and signed in: only the first one left.
    std::vector<Server> now = two;
    now[0].uid = "";
    now[1].uid = "ub";
    const auto swapped_access = server_changes(two, now);
    CHECK(swapped_access.left.size() == 1 && swapped_access.left[0].id == "a" && swapped_access.stale.size() == 2);

    // Another address: read again, and what failed there may work now.
    now = two;
    now[0].lan_url = "https://192.168.1.5";
    const auto moved = server_changes(two, now);
    CHECK(moved.moved == std::vector<std::string>{ "a" } && moved.stale == moved.moved && moved.left.empty());

    // Renamed: read again. "Also download elsewhere": only what joins them.
    now = two;
    now[1].name = "Den";
    CHECK(server_changes(two, now).stale == std::vector<std::string>{ "b" });
    now = two;
    now[1].elsewhere = false;
    const auto apart = server_changes(two, now);
    CHECK(apart.any && apart.stale.empty());

    // One added: nothing of the others is stale.
    now = two;
    now.push_back(server("c", ""));
    const auto added = server_changes(two, now);
    CHECK(added.any && added.stale.empty() && added.left.empty());
}
}   // namespace

int main()
{
    test_changes();
    return CHECK_DONE("server changes: gone, signed out, moved, renamed and reordered servers told apart passed");
}
