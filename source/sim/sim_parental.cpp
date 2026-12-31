// The desktop build's core/parental: no restriction, unless PULKA_SIM_COMM
// says "restricted", "lifted" (restricted, and the PIN entered) or
// "unreadable" (the console does not answer).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string_view>

#include "core/parental.h"
#include "core/sim_env.h"

void core_free_comm_read(CoreFreeComm* out)
{
    const char*            value = sim_env("PULKA_SIM_COMM");
    const std::string_view mode  = value ? value : "";
    *out = {};
    if (mode == "unreadable") {
        out->rc = 0xF601;
        return;
    }
    out->setting_ok = out->lifted_ok = true;
    out->restricted = mode == "restricted" || mode == "lifted";
    out->lifted     = mode == "lifted";
}

// PULKA_SIM_PIN: "none" (the console has no PIN), "refused" (its screen is
// cancelled); entered at once unless set.
CorePin core_parental_ask_pin(uint32_t* rc)
{
    const char*            value = sim_env("PULKA_SIM_PIN");
    const std::string_view mode  = value ? value : "";
    *rc                          = 0;
    if (mode == "none") return CorePin_None;
    return mode == "refused" ? CorePin_Refused : CorePin_Entered;
}
