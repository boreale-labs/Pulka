// kaihen — a Switch 2's homebrew environment as the user reads it: whose fork
// it is and its release ("kaiHEN (Sean) 20261219.1"), told by boreale-link's
// console reader. Asked only when shown (Connections, the diagnostic report),
// never at start-up: finding okaihen asks HEN a question.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace kaihen
{
// "" on anything but a Switch 2. Read once, then kept.
const std::string& text();
}
