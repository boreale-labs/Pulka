// sheet_flow — what the servers say of a game beyond its packages (its title
// sheet, SPEC.md § 7.1), for its page: as their catalogues were read, then
// asked again when the page opens. Several servers: each field the first
// server's that gives it (library::merge_sheet).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>

#include "library/catalog.hpp"

namespace sheet_flow
{

// The sheet of the game `title_id` belongs to, from the catalogues read. UI thread.
library::Sheet kept(uint64_t title_id);

// The same, its servers asked again off the UI thread: `done(sheet)` on the UI
// thread once they answered; not called when none could be asked.
void read(uint64_t title_id, std::function<void(const library::Sheet&)> done);

}   // namespace sheet_flow
