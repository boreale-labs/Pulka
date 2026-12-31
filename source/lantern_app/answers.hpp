// What a Lantern server's answer comes to for the kit's screens of a server,
// an account and its messages (util/server_space.hpp).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <string_view>

#include "lantern_kit/maintenance.hpp"
#include "lantern_kit/session.hpp"
#include "util/server_space.hpp"

namespace lantern_app
{

inline std::string text(const lantern::String& s) { return std::string(std::string_view(s)); }

inline server_space::Got got_of(const lantern_kit::Connected& c)
{
    switch (c.status) {
        case lantern_kit::Status::Ok: return server_space::Got::OK;
        case lantern_kit::Status::NotPaired:
        case lantern_kit::Status::Closed: return server_space::Got::SIGNED_OUT;
        default:
            if (c.suspended) return server_space::Got::SUSPENDED;
            if (c.away) return server_space::Got::TERMS_REFUSED;
            return c.closed ? server_space::Got::MAINTENANCE : c.silent ? server_space::Got::UNREACHABLE : server_space::Got::FAILED;
    }
}

inline server_space::Got got_of(const lantern::Error& e)
{
    if (lantern_kit::suspended(e)) return server_space::Got::SUSPENDED;
    if (lantern_kit::session_closed(e)) return server_space::Got::SIGNED_OUT;
    if (lantern_kit::maintenance::in_maintenance(e)) return server_space::Got::MAINTENANCE;
    if (lantern_kit::no_answer(e)) return server_space::Got::UNREACHABLE;
    if (lantern_kit::agreement_required(e)) return server_space::Got::TERMS_HELD;
    if (e.status() == 403) return server_space::Got::NOT_ALLOWED;
    return e.status() == 404 ? server_space::Got::NOT_OFFERED : server_space::Got::FAILED;
}

}   // namespace lantern_app
