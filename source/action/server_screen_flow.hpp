// server_screen_flow — the Lantern servers are the kit's screen (action/
// servers_flow: the list, a page a server, adding and removing one), the same
// in every Boréale app. Pulka gives it its own lines of a server's page
// (messages, account, about, backups, games sent, wish list), and follows what
// changes there: the catalogues read, the downloads, the bell. UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <string>

namespace server_screen_flow
{

// Once at start-up, after the servers are shared (share_servers()) and
// server_sharing_flow::install().
void install();

// The servers as they are now: what changed since the last look is followed.
// Called when a screen is back on top, and by the kit's own screen.
void look();

// `run` once `id`'s server is next at another address (a download that failed
// there, after "Change the server").
void when_moved(const std::string& id, std::function<void()> run);

}   // namespace server_screen_flow
