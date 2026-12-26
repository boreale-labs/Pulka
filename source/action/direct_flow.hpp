// direct_flow — a game had from a console next to this one with no router and no server around them (SPEC.md § 19.8):
// the two are linked by radio on the kit's screen (activity/direct_link_activity), one gives its installed games
// (action/give_flow), the other takes what waits in its downloads (action/download_flow), by the permit its server
// signed, as it does from any console nearby (lantern_app/without_server). Off until turned on (config direct_link),
// and even then nothing opens before a way is pressed on each console.
//
// While the link is made or closed the console is off its network, so the downloads are paused; on the link the taking
// console runs them again, and they stop or go on from their server once it is over. UI thread.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace direct_flow
{

// At start-up and when the setting changes: the kit opens a link only while the setting is on.
void apply();
// The screen the two consoles are linked from.
void open();
// The app closes: the link with it.
void shutdown();

}   // namespace direct_flow
