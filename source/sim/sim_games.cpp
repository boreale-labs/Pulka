// Simulated core/games.h: an installed game's control data as files of the
// simulated console (pulka_data/sim_console/control/):
//   <title id>.txt   its name, and on a second line the version it shows
//                    (16 hex digits, the base game's)
//   <title id>.jpg   its icon
// A game without them has no control data: the Library tab names it from
// a catalogue, else by its title id. Its size is made up from its title id
// (1 to 16 GB, the same at every run); the SD card holds 128 GB, 9.6 GB of
// them free (under a tenth: the bell says so). A game deleted: its content meta
// records (meta/) gone, its base game's, its update's and its add-ons'.
// PULKA_SIM_GAME_MS=<ms>: a game's control data and its size each take that
// long to read, as on a console (about half a second a game for both).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>

#include "core/games.h"
#include "core/sim_env.h"
#include "library/catalog.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace
{
// What the console takes to answer, when the simulator is asked to be as slow.
void slow_as_a_console()
{
    if (const long long ms = sim_env_int("PULKA_SIM_GAME_MS", 0, 0, 10000))
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
}   // namespace

u8 core_game_language(void)
{
    return 2;   // American English (SetLanguage_ENUS + 1)
}

bool core_game_control(u64 app_id, char* name, size_t name_size, char* version, size_t version_size, void* icon,
                       size_t* icon_size)
{
    if (name_size) name[0] = 0;
    if (version_size) version[0] = 0;
    *icon_size = 0;
    slow_as_a_console();
    char id[17];
    std::snprintf(id, sizeof id, "%016llx", (unsigned long long)app_id);
    const std::string base = paths::data_dir() + "/sim_console/control/" + id;
    std::string text;
    if (!paths::read_file(base + ".txt", text)) return false;
    const size_t line = text.find('\n');
    std::string  shown = line == std::string::npos ? "" : text.substr(line + 1);
    text = text.substr(0, line);
    for (std::string* s : { &text, &shown })
        while (!s->empty() && (s->back() == '\n' || s->back() == '\r')) s->pop_back();
    std::snprintf(name, name_size, "%s", text.c_str());
    std::snprintf(version, version_size, "%s", shown.c_str());
    std::string jpg;
    if (paths::read_file(base + ".jpg", jpg) && jpg.size() <= CORE_GAME_ICON_MAX) {
        std::memcpy(icon, jpg.data(), jpg.size());
        *icon_size = jpg.size();
    }
    return true;
}

// Nothing to start on a computer: said in the journal, as the console would take it. PULKA_SIM_LAUNCH_FAILS: refused.
Result core_game_launch(u64 app_id)
{
    klog::info("sim", "game {:016X} started", app_id);
    return std::getenv("PULKA_SIM_LAUNCH_FAILS") ? 0x1F40A : 0;
}

Result core_game_delete(u64 app_id)
{
    const std::string dir = paths::data_dir() + "/sim_console/meta";
    DIR*              d = ::opendir(dir.c_str());
    if (!d) return 0;
    while (const dirent* e = ::readdir(d)) {
        const std::string name = e->d_name;   // <title id>-<version>.bin
        if (name.size() < 17 || name[16] != '-') continue;
        const u64 id = std::strtoull(name.substr(0, 16).c_str(), nullptr, 16);
        if (library::base_of(id) == app_id) std::remove((dir + "/" + name).c_str());
    }
    ::closedir(d);
    return 0;
}

bool core_game_size(u64 app_id, u64* bytes)
{
    slow_as_a_console();
    u64 h = app_id * 0x9E3779B97F4A7C15ULL;
    h ^= h >> 31;
    *bytes = (h % 1500 + 100) * 10000000ULL;   // 1 to 16 GB, by 10 MB
    return true;
}

bool core_sd_space(u64* total, u64* free_bytes)
{
    *total = 119200000000ULL;   // a 128 GB card, as the console counts it
    const char* mb = sim_env("PULKA_SIM_FREE_MB");
    *free_bytes = mb ? std::strtoull(mb, nullptr, 10) << 20 : 9600000000ULL;
    return true;
}
