// open_in_flow — "Open in…": hands the SD card over to a launcher that runs
// the packages Pulka placed (lantern_app/launchers.hpp). Pulka quits and
// hbloader starts the launcher; nothing of the launcher is shipped.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

namespace open_in_flow
{

// Lists the launchers found on the card that read `files` (the game `name`'s,
// as placed) and opens the one picked. A launcher that does not read the
// deposit folder has it set first, after the user agreed (SeedSwap's
// dump_dirs, the games= of nx2-flow and N Launcher). Says so when none is
// there, or none reads the format.
void open(const std::string& name, const std::vector<std::string>& files);

}   // namespace open_in_flow
