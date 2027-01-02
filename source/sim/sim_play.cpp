// Simulated core/play.h: play statistics made up from each game's title id,
// the same at every run: most games played, a few hours to a hundred, last
// played in the month before the simulated console's time. None with
// PULKA_SIM_NO_PLAY=1. PULKA_SIM_PLAY_MS=<ms>: each game's takes that long
// to read, as on a console with many games (about half a second a game).
// The play log holds the same few entries at every run, about no game: from
// the second start on, no game was played since.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <chrono>
#include <cstring>
#include <ctime>
#include <thread>

#include "core/play.h"
#include "core/sim_env.h"

bool core_play_open(void)
{
    return !sim_env_flag("PULKA_SIM_NO_PLAY");
}

void core_play_close(void) {}

bool core_play_stats(u64 app_id, CorePlay* out)
{
    std::memset(out, 0, sizeof(*out));
    if (const long long ms = sim_env_int("PULKA_SIM_PLAY_MS", 0, 0, 10000))
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    // A spread of the id's bits.
    u64 h = app_id * 0x9E3779B97F4A7C15ULL;
    h ^= h >> 29;
    if (h % 5 == 0) return true;   // one game in five never played
    out->total_s = (h % 120 + 1) * 3600 + (h >> 8) % 3600;
    out->launches = (u32)((h >> 16) % 200 + 1);
    out->last_played = (u64)std::time(nullptr) - (h >> 24) % (30 * 86400);
    out->first_played = out->last_played - out->total_s;
    return true;
}

namespace
{
constexpr uint64_t LOG_END = 8, LOG_TIME = 1700000000;

bool log_range(void*, uint64_t* start, uint64_t* end)
{
    *start = 0;
    *end = LOG_END;
    return true;
}

size_t log_read(void*, uint64_t index, BlPlayEntry* out, size_t max)
{
    size_t n = 0;
    for (; n < max && index + n < LOG_END; n++) out[n] = { .app = 0, .when = LOG_TIME + index + n };
    return n;
}
}   // namespace

BlPlayLog core_play_log(void)
{
    return { log_range, log_read, nullptr };
}
