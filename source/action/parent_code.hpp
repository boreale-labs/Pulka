// parent_code — PlayGuard's code before a change that concerns the children:
// with PlayGuard on the console, the parental-control PIN (the system's own
// PIN screen) is asked; without it, or without a PIN, nothing is. UI thread.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace parent_code
{

// True when the change may go on; false after saying why not.
bool allow();

}   // namespace parent_code
