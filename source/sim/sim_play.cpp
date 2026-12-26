// Simulated core/play.h: play statistics made up from each game's title id,
// the same at every run: most games played, a few hours to a hundred, last
// played in the month before the simulated console's time. None with
// PULKA_SIM_NO_PLAY=1. PULKA_SIM_PLAY_MS=<ms>: each game's takes that long
// to read, as on a console with many games (about half a second a game).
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
    if (h % 5 == 0) return false;   // one game in five never played
    out->total_s = (h % 120 + 1) * 3600 + (h >> 8) % 3600;
    out->launches = (u32)((h >> 16) % 200 + 1);
    out->last_played = (u64)std::time(nullptr) - (h >> 24) % (30 * 86400);
    return true;
}
