// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "core/play.h"

#include <string.h>
#include <switch.h>

#include "bl_trace.h"

bool core_play_open(void)
{
    const Result rc = pdmqryInitialize();
    BL_TRACE(BL_LOG_DEBUG, "core", "pdmqry open rc=0x%08X", (unsigned)rc);
    if (R_FAILED(rc)) BL_TRACE(BL_LOG_WARN, "core", "play statistics service unavailable: 0x%08X", (unsigned)rc);
    return R_SUCCEEDED(rc);
}

void core_play_close(void)
{
    pdmqryExit();
    BL_TRACE(BL_LOG_DEBUG, "core", "pdmqry closed");
}

bool core_play_stats(u64 app_id, CorePlay *out)
{
    memset(out, 0, sizeof(*out));
    PdmPlayStatistics st;
    memset(&st, 0, sizeof(st));
    const Result rc = pdmqryQueryPlayStatisticsByApplicationId(app_id, false, &st);
    if (R_FAILED(rc)) {
        BL_TRACE(BL_LOG_DEBUG, "core", "play stats %016llX failed: 0x%08X", (unsigned long long)app_id, (unsigned)rc);
        return false;
    }
    if (st.playtime == 0 && st.total_launches == 0) {
        BL_TRACE(BL_LOG_VERBOSE, "core", "play stats %016llX: never played", (unsigned long long)app_id);
        return true;
    }
    out->total_s = st.playtime / 1000000000ULL;
    out->launches = st.total_launches;
    out->first_played = st.first_timestamp_user;
    out->last_played = st.last_timestamp_user;
    BL_TRACE(BL_LOG_VERBOSE, "core", "play stats %016llX: %llu s, %u launches", (unsigned long long)app_id,
             (unsigned long long)out->total_s, (unsigned)out->launches);
    return true;
}

BlPlayLog core_play_log(void)
{
    return bl_playtime_console_log();
}
