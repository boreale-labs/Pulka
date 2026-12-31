// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
// The app's full build, the text that tells two builds of one version apart:
// the same as the agent's (AGENT_BUILD in the Makefile). A release:
// "1.4.0+<commit>"; any other build: "<the release it leads to>-dev[.<pull
// request>]+<commit>". The app writes it to the registry (config/boreale/apps/
// pulka.conf, key version) and sends it in the agent's Hello.
#pragma once

#include <cstddef>
#include <string>

namespace app_build
{
// `leads_to` is the release a development build leads to (its own version when
// unknown). `max_size` is the room of the field that carries it, terminator
// included: when the text does not fit, the pull request goes first, then the
// commit, then the "-dev" (the version alone), so that what is sent is whole,
// never cut.
std::string text(bool release, const std::string& version, const std::string& leads_to, int pr,
                 const std::string& commit, size_t max_size);
}
