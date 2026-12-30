// info_prefs — library/info_order's preferences as config.json has them now.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include "library/info_order.hpp"
#include "util/config.hpp"

namespace info_prefs
{

inline info_order::Prefs now()
{
    const config::Config& c = config::get();
    return { c.info_order, c.info_console, c.info_server, c.nlib_api, c.info_atlas };
}

inline bool uses(info_order::Source s) { return now().uses(s); }

// Whether `a` says `kind` before `b` does.
inline bool before(info_order::Kind kind, info_order::Source a, info_order::Source b) { return info_order::before(kind, a, b, now()); }

}   // namespace info_prefs
