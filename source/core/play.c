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
    out->last_played = st.last_timestamp_user;
    BL_TRACE(BL_LOG_VERBOSE, "core", "play stats %016llX: %llu s, %u launches", (unsigned long long)app_id,
             (unsigned long long)out->total_s, (unsigned)out->launches);
    return true;
}

bool core_play_log_range(u64 *start, u64 *end)
{
    s32 total = 0, first = 0, last = 0;
    const Result rc = pdmqryGetAvailablePlayEventRange(&total, &first, &last);
    BL_TRACE(BL_LOG_DEBUG, "core", "play log: %d entries from %d to %d, rc=0x%08X", (int)total, (int)first, (int)last, (unsigned)rc);
    if (R_FAILED(rc) || total <= 0 || first < 0) return false;
    *start = (u64)first;
    *end = (u64)first + (u64)total;
    return true;
}

size_t core_play_log_read(u64 index, CorePlayEntry *out, size_t max)
{
    size_t done = 0;
    while (done < max) {
        PdmPlayEvent events[32];
        const size_t want = max - done < 32 ? max - done : 32;
        s32          got = 0;
        const Result rc = pdmqryQueryPlayEvent((s32)(index + done), events, (s32)want, &got);
        if (R_FAILED(rc) || got <= 0 || (size_t)got > want) {
            BL_TRACE(BL_LOG_DEBUG, "core", "play log read at %llu: rc=0x%08X, %d entries", (unsigned long long)(index + done), (unsigned)rc, (int)got);
            break;
        }
        for (s32 i = 0; i < got; i++) {
            const PdmPlayEvent *e = &events[i];
            const bool game = e->play_event_type == PdmPlayEventType_Applet && e->event_data.applet.applet_id == AppletId_application;
            // The two halves of the ProgramId are stored swapped.
            out[done + (size_t)i].app_id =
                game ? ((u64)e->event_data.applet.program_id[0] << 32) | e->event_data.applet.program_id[1] : 0;
            out[done + (size_t)i].when = e->timestamp_user;
        }
        done += (size_t)got;
    }
    return done;
}
