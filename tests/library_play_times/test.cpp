// library/play_times: the play times over the file the Boréale homebrews
// share: absent, broken, of a newer schema, written by another homebrew; a
// game the log names since asked again, its earlier time kept for the wait; a
// game the console did not answer about asked again, unlike one never played.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <filesystem>
#include <fstream>

#include "check.h"
#include "library/play_times.hpp"
#include "temp_dir.hpp"

using library::PlayTimes;

namespace
{
constexpr uint64_t ASTER = 0x0100000000010000ull, COMET = 0x0100000000020000ull;

struct Log
{
    std::vector<BlPlayEntry> entries = { { ASTER, 1000 }, { COMET, 1001 } };
    bool                     closed = false;

    BlPlayLog log()
    {
        return { [](void* ctx, uint64_t* start, uint64_t* end) {
                    const auto* l = (const Log*)ctx;
                    *start = 0;
                    *end = l->entries.size();
                    return !l->closed;
                },
                 [](void* ctx, uint64_t index, BlPlayEntry* out, size_t max) {
                     const auto* l = (const Log*)ctx;
                     size_t      n = 0;
                     for (; n < max && index + n < l->entries.size(); n++) out[n] = l->entries[index + n];
                     return n;
                 },
                 this };
    }
};

BlPlayTime played(uint64_t id, uint64_t total_s)
{
    return { .id = id, .total_s = total_s, .launches = 3, .first_played = 100, .last_played = 900, .more = {} };
}

std::string file_of(const std::string& root)
{
    return root + "/" + BL_PLAYTIME_FILE;
}

void test_kept_between_starts()
{
    TempDir dir("play_times");
    Log     log;
    {
        PlayTimes times;
        CHECK(times.refresh(dir.path(), log.log()) && !times.get(ASTER) && !times.before(ASTER));
        CHECK(times.put(played(ASTER, 7200)) && times.put({ .id = COMET, .total_s = 0, .launches = 0, .first_played = 0, .last_played = 0, .more = {} }));
        CHECK(times.save(dir.path()));
    }
    PlayTimes times;
    CHECK(times.refresh(dir.path(), log.log()));
    const BlPlayTime* a = times.get(ASTER);
    CHECK(a && a->total_s == 7200 && a->launches == 3 && a->first_played == 100 && a->last_played == 900);
    const BlPlayTime* c = times.get(COMET);   // never played: held, not asked again
    CHECK(c && c->total_s == 0 && c->launches == 0);
}

// Played since: to be asked again, what was known shown meanwhile; not answered, it stays to be asked.
void test_played_since()
{
    TempDir dir("play_times");
    Log     log;
    {
        PlayTimes times;
        CHECK(times.refresh(dir.path(), log.log()) && times.put(played(ASTER, 7200)) && times.put(played(COMET, 60)) && times.save(dir.path()));
    }
    log.entries.push_back({ ASTER, 1002 });
    {
        PlayTimes times;
        CHECK(times.refresh(dir.path(), log.log()) && !times.get(ASTER) && times.get(COMET));
        CHECK(times.before(ASTER) && times.before(ASTER)->total_s == 7200);
        CHECK(times.save(dir.path()));   // the console did not answer about ASTER: nothing put
    }
    PlayTimes times;
    CHECK(times.refresh(dir.path(), log.log()) && !times.get(ASTER) && !times.before(ASTER) && times.get(COMET));
    // Played again in the same run: the next read drops it too.
    CHECK(times.put(played(ASTER, 7300)) && times.get(ASTER));
    log.entries.push_back({ ASTER, 1003 });
    CHECK(times.refresh(dir.path(), log.log()) && !times.get(ASTER) && times.before(ASTER)->total_s == 7300);
}

// What PlayGuard wrote, through boreale-link itself, is read as Pulka's own.
void test_written_by_another()
{
    TempDir                 dir("play_times");
    Log                     log;
    std::vector<BlPlayTime> room(4);
    BlPlayTimes             theirs;
    const BlPlayLog         l = log.log();
    bl_playtime_init(&theirs, room.data(), room.size());
    const BlPlayTime value = played(COMET, 42);
    CHECK(bl_playtime_refresh(&theirs, &l) && bl_playtime_put(&theirs, &value) && bl_playtime_save(&theirs, dir.path().c_str()));
    PlayTimes times;
    CHECK(times.refresh(dir.path(), log.log()) && times.get(COMET) && times.get(COMET)->total_s == 42);
    // Another log (the console's other system): nothing of it shown.
    log.entries = { { 0, 5000 }, { 0, 5001 }, { 0, 5002 } };
    PlayTimes other;
    CHECK(other.refresh(dir.path(), log.log()) && !other.get(COMET) && !other.before(COMET));
}

void test_absent_broken_newer()
{
    TempDir dir("play_times");
    Log     log;
    {
        PlayTimes times;
        CHECK(times.refresh(dir.path(), log.log()) && times.put(played(ASTER, 7200)) && times.save(dir.path()));
    }
    // Cut short: nothing of it read, and written anew.
    std::filesystem::resize_file(file_of(dir.path()), std::filesystem::file_size(file_of(dir.path())) - 5);
    {
        PlayTimes times;
        CHECK(times.refresh(dir.path(), log.log()) && !times.get(ASTER) && !times.before(ASTER));
        CHECK(times.put(played(ASTER, 1)) && times.save(dir.path()));
    }
    // A newer version's: nothing read, never written over.
    std::ofstream(file_of(dir.path()), std::ios::trunc) << "schema=2\nanything\n";
    PlayTimes times;
    CHECK(times.refresh(dir.path(), log.log()) && !times.get(ASTER) && times.put(played(ASTER, 2)) && times.get(ASTER));
    CHECK(!times.save(dir.path()));
    std::string first;
    std::ifstream(file_of(dir.path())) >> first;
    CHECK(first == "schema=2");
}

void test_no_log()
{
    TempDir dir("play_times");
    Log     log;
    log.closed = true;
    PlayTimes times;
    CHECK(!times.refresh(dir.path(), log.log()) && !times.get(ASTER) && !times.before(ASTER));
    CHECK(!times.put(played(ASTER, 1)) && !times.save(dir.path()));
}
}   // namespace

int main()
{
    test_kept_between_starts();
    test_played_since();
    test_written_by_another();
    test_absent_broken_newer();
    test_no_log();
    return CHECK_DONE("library play times: kept between starts, played since, another homebrew's, absent, broken, newer, no log");
}
