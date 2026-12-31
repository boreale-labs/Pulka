// kaihen — a Switch 2's homebrew environment as the user reads it: whose fork
// it is and its release ("kaiHEN (Sean) 20261219.1"), told by boreale-link's
// console reader. Asked only when shown (Connections, the diagnostic report),
// never at start-up: finding okaihen asks HEN a question. Under a kaiHEN older
// than the one the Boréale homebrews support, need() says what to do about it;
// Pulka runs all the same. The agent's screen on a Switch 2 (boreale-kit's
// agent_plugin_flow) is told the same two things.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include "action/agent_plugin_flow.hpp"

namespace kaihen
{
// "" on anything but a Switch 2. Read once, then kept.
const std::string& text();
// The line's words under an older kaiHEN ("kaiHEN 1.0.0 required", or "Restart
// the console" when only the running one is old); "" otherwise.
std::string need();
// The same, said in full; "" as need().
std::string advice();
// What the agent's plugin needs to know before it starts.
agent_plugin_flow::Kaihen plugin_support();
// "1.0.0 (Sean)", "—" when not known: the plugin's kaiHEN line.
std::string release();
// text(), and in English that it is too old: the diagnostic report's line.
std::string report();
}
