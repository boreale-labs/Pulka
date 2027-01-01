// util/cache_purge: the files of a cache folder past their life removed,
// the fresh ones, the other suffixes and the sub-folders kept; a missing
// folder is nothing to do.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

#include "check.h"
#include "util/cache_purge.hpp"

namespace
{
namespace fs = std::filesystem;

const fs::path ROOT = fs::temp_directory_path() / "pulka_cache_purge";
constexpr time_t DAY = 24 * 3600;

void put(const fs::path& p, int days_old)
{
    std::ofstream(p) << "{}";
    fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(24 * days_old));
}

void test_purge()
{
    fs::remove_all(ROOT);
    fs::create_directories(ROOT / "sub.json");
    put(ROOT / "old.json", 8);
    put(ROOT / "week.json", 7);
    put(ROOT / "fresh.json", 1);
    put(ROOT / "old.txt", 30);
    // A second later: time() reads a coarser clock than the files' and could give the second before,
    // leaving the file of exactly a week one second short of it.
    CHECK(cache_purge::purge(ROOT.string(), ".json", 7 * DAY, std::time(nullptr) + 1) == 2);
    CHECK(!fs::exists(ROOT / "old.json") && !fs::exists(ROOT / "week.json"));
    CHECK(fs::exists(ROOT / "fresh.json") && fs::exists(ROOT / "old.txt") && fs::is_directory(ROOT / "sub.json"));
    CHECK(cache_purge::purge(ROOT.string(), ".json", 7 * DAY, std::time(nullptr)) == 0);   // nothing the second time
    CHECK(cache_purge::purge((ROOT / "missing").string(), ".json", 7 * DAY, std::time(nullptr)) == 0);
    fs::remove_all(ROOT);
}
}   // namespace

int main()
{
    test_purge();
    return CHECK_DONE("cache_purge");
}
