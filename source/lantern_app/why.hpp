// why — what a call to a Lantern server says when it failed, as download/recovery
// and library/server_reason read it: the kit's words, but for a server that holds
// this app until what it requires is agreed to (SPEC.md § 5.10), which is no
// failure and is said the same way everywhere.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include <lantern/lantern.hpp>

#include "lantern_kit/session.hpp"
#include "library/server_reason.hpp"

namespace lantern_app
{

inline std::string why_of(const lantern::Error& e)
{
    return lantern_kit::agreement_required(e) ? library::TERMS_HELD : lantern_kit::describe(e);
}

}   // namespace lantern_app
