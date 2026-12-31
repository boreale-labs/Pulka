// The system's parental-control PIN screen (core/parental.h): a file of its
// own, so that the host test of the restriction's read links without it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <switch.h>

#include "bl_trace.h"
#include "core/parental.h"

CorePin core_parental_ask_pin(uint32_t *rc)
{
    u32 len = 0;
    Result res = pctlInitialize();
    if (R_SUCCEEDED(res)) {
        res = serviceDispatchOut(pctlGetServiceSession_Service(), 1206, len);   // GetPinCodeLength
        // The PIN screen opens its own privileged session: ours must be closed.
        pctlExit();
    }
    CorePin out = CorePin_None;
    if (R_SUCCEEDED(res) && len != 0) {
        res = pctlauthShowForConfiguration();
        out = R_SUCCEEDED(res) ? CorePin_Entered : CorePin_Refused;
    }
    if (R_FAILED(res) && out != CorePin_Refused) out = CorePin_Failed;
    *rc = (uint32_t)res;
    BL_TRACE(out == CorePin_Failed ? BL_LOG_WARN : BL_LOG_DEBUG, "core", "parental PIN: %d (rc 0x%08X)", (int)out, (unsigned)res);
    return out;
}
