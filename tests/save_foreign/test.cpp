// saves/foreign.cpp: the copies of JKSV and Checkpoint taken into the history: the game and the
// owner told by what they wrote, never guessed, their files left as they are, a second run adding
// nothing.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "fs.hpp"
#include "saves/archive.hpp"
#include "saves/foreign.hpp"
#include "saves/history.hpp"
#include "saves/local_backups.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

using namespace save_foreign;

namespace
{
constexpr uint64_t GAME = 0x0100ABCD00010000ull, OTHER = 0x0100ABCD00020000ull;

// JKSV's .nx_save_meta.bin, as far as it is read.
std::string meta(uint64_t title, uint64_t uid0, uint64_t uid1, int type = 1)
{
    std::string b("JKSV\x01", 5);
    const auto  le = [&](uint64_t v) {
        for (int i = 0; i < 8; i++) b += (char)(v >> (8 * i) & 0xFF);
    };
    le(title);
    le(uid0);
    le(uid1);
    le(0);
    b += (char)type;
    b.resize(86, '\0');
    return b;
}

void put(const std::string& path, const std::string& bytes)
{
    for (size_t at = path.find('/', 1); at != std::string::npos; at = path.find('/', at + 1)) paths::ensure_dir(path.substr(0, at));
    fs::write(path, bytes);
}

Env env_of(const std::string& root)
{
    Env e{ .sd = root + "/sd", .data = root + "/data", .users = { { 1, 2, "Léa" }, { 3, 4, "Max" }, { 0, 1, "Console", true } },
           .games = { { GAME, "Frostline™: Dawn" } } };
    paths::ensure_dir(e.data);
    return e;
}

size_t left(const Report& r, Why why)
{
    size_t n = 0;
    for (const Skipped& s : r.skipped) n += s.why == why;
    return n;
}

std::vector<local_backups::Copy> copies_of(const Env& e, uint64_t title)
{
    return local_backups::copies(paths::list_files(local_backups::dir_of(e.data, title), ".zip"));
}

void test_names()
{
    CHECK(jksv_safe("Frostline™: Dawn") == "Frostline Dawn");
    CHECK(jksv_safe("Léa") == "Lea" && jksv_safe("Kite. ") == "Kite" && jksv_safe("星の庭").empty());
}

void test_jksv()
{
    TempDir     t("save_foreign_jksv");
    const Env   e = env_of(t.path());
    const std::string games = e.sd + "/JKSV/";
    // Its note says the game and the owner, whatever the folder and the name.
    put(games + "Renamed/before the boss/progress.sav", "one");
    put(games + "Renamed/before the boss/sub/more.sav", "two");
    put(games + "Renamed/before the boss/.nx_save_meta.bin", meta(GAME, 3, 4));
    put(games + "Renamed/before the boss/._progress.sav", "mac");
    // Without it: the folder named after the installed game, the copy as JKSV names it.
    put(games + "Frostline Dawn/Lea - 2026-11-14_11-12-54/progress.sav", "three");
    put(games + "0100ABCD00020000/Max - 2026-11-15_08-00-00/progress.sav", "four");
    // Never guessed.
    put(games + "Frostline Dawn/my own name/progress.sav", "five");
    put(games + "Somewhere Else/Max - 2026-11-15_08-00-00/progress.sav", "six");
    put(games + "Renamed/another console/progress.sav", "seven");
    put(games + "Renamed/another console/.nx_save_meta.bin", meta(GAME, 9, 9));
    put(games + "Frostline Dawn/Max - 2026-11-16_08-00-00.zip", "not a zip");
    put(games + "Frostline Dawn/Max - 2026-11-17_08-00-00/.nx_save_meta.bin", meta(GAME, 3, 4));
    put(games + "Frostline Dawn/BCAT - 2026-11-17_08-00-00/news", "x");

    const Report r = run(e);
    CHECK(r.imported == 3 && r.already == 0);
    CHECK(left(r, Why::UnknownOwner) == 1 && left(r, Why::UnknownGame) == 1 && left(r, Why::OtherProfile) == 1);
    CHECK(left(r, Why::Unreadable) == 1 && left(r, Why::Empty) == 1 && r.skipped.size() == 5);
    CHECK(r.skipped[0].path.starts_with("/JKSV/"));

    const auto game = copies_of(e, GAME);
    CHECK(game.size() == 2 && game[0].from == "jksv" && copies_of(e, OTHER).size() == 1);
    const std::string dir = local_backups::dir_of(e.data, GAME);
    const save_history::Index index = save_history::read(dir);
    CHECK(index.doc["copies"].size() == 2 && save_history::game_of(index) == "Frostline™: Dawn");
    for (const auto& c : index.doc["copies"]) CHECK(c["source"] == "jksv" && c["kind"] == "account");
    // The note and the computer's own files stay out of the zip; theirs are as they were.
    for (const auto& c : game) {
        std::vector<save_archive::Entry> entries;
        std::string                      why;
        CHECK(save_archive::read_entries(dir + "/" + c.name, &entries, &why));
        for (const auto& en : entries) CHECK(en.name != ".nx_save_meta.bin" && en.name != "._progress.sav");
    }
    std::string kept;
    CHECK(paths::read_file(games + "Renamed/before the boss/._progress.sav", kept) && kept == "mac");
    CHECK(paths::list_dirs(e.data + "/saves").size() == 2);   // no work folder left

    const Report again = run(e);
    CHECK(again.imported == 0 && again.already == 3 && copies_of(e, GAME).size() == 2);
}

void test_zip_and_settings()
{
    TempDir   t("save_foreign_zip");
    const Env e = env_of(t.path());
    put(t.path() + "/src/progress.sav", "zipped");
    put(t.path() + "/src/.nx_save_meta.bin", meta(OTHER, 0, 0, 3));
    put(e.sd + "/config/JKSV/JKSV.json", R"({"WorkingDirectory": "sdmc:/switch/mine/"})");
    put(e.sd + "/switch/mine/Game/Device - 2026-11-14_11-12-54.zip", "");
    std::string why;
    CHECK(save_archive::zip_dir(t.path() + "/src", e.sd + "/switch/mine/Game/Device - 2026-11-14_11-12-54.zip", nullptr, &why));
    // A folder Paths.json gave to a game.
    put(e.sd + "/config/JKSV/Paths.json", R"({"0100ABCD00020000": "My Folder"})");
    put(e.sd + "/switch/mine/My Folder/Max - 2026-11-01_10-00-00/progress.sav", "told");

    const Report r = run(e);
    CHECK(r.imported == 2 && r.skipped.empty());
    const auto list = copies_of(e, OTHER);
    CHECK(list.size() == 2 && list[0].date == "2026-11-14" && list[0].tag == local_backups::user_tag(0, 1));
    CHECK(list[1].tag == local_backups::user_tag(3, 4));
}

void test_checkpoint()
{
    TempDir     t("save_foreign_checkpoint");
    const Env   e = env_of(t.path());
    const std::string root = e.sd + "/switch/Checkpoint/";
    put(root + "saves/0x0100ABCD00020000 Kite Valley/20261114-111254 Max/progress.sav", "a");
    put(root + "saves/0x0100ABCD00020000 Kite Valley/20261114-111254 Max 2/progress.sav", "b");
    // Checkpoint writes no nickname that is not plain ASCII: whose it is cannot be told.
    put(root + "saves/0x0100ABCD00020000 Kite Valley/20261114-111254 /progress.sav", "c");
    put(root + "device/0x0100ABCD00020000 Kite Valley/20261115-090000/shared.sav", "d");
    put(root + "saves/no id here/20261115-090000 Max/progress.sav", "e");

    const Report r = run(e);
    CHECK(r.imported == 2 && left(r, Why::UnknownOwner) == 2 && left(r, Why::UnknownGame) == 1);
    const auto list = copies_of(e, OTHER);
    CHECK(list.size() == 2 && list[0].from == "checkpoint" && list[0].date == "2026-11-15" && list[1].time == "11:12:54");
    CHECK(save_history::game_of(save_history::read(local_backups::dir_of(e.data, OTHER))) == "Kite Valley");
}

void test_left_alone()
{
    TempDir     t("save_foreign_newer");
    Env         e = env_of(t.path());
    put(e.sd + "/JKSV/0100ABCD00010000/Max - 2026-11-14_11-12-54/progress.sav", "a");
    const std::string dir = local_backups::dir_of(e.data, GAME);
    put(dir + "/history.json", R"({"schema": 99})");
    Report r = run(e);
    CHECK(r.imported == 0 && left(r, Why::NewerHistory) == 1 && copies_of(e, GAME).empty());
    std::string kept;
    CHECK(paths::read_file(dir + "/history.json", kept) && kept == R"({"schema": 99})");

    std::remove((dir + "/history.json").c_str());
    e.room = [](uint64_t) { return false; };
    r = run(e);
    CHECK(r.imported == 0 && left(r, Why::NoRoom) == 1 && copies_of(e, GAME).empty());
    e.room = {};
    e.stop = []() { return true; };
    r = run(e);
    CHECK(r.imported == 0 && r.skipped.empty());

    // Two copies of one moment that differ are both kept; a run cut before the history is made good.
    e.stop = {};
    put(e.sd + "/JKSV/0100ABCD00010000/Max - 2026-11-14_11-12-54 second/progress.sav", "b");
    CHECK(run(e).imported == 2 && copies_of(e, GAME).size() == 2);
    std::remove((dir + "/history.json").c_str());
    r = run(e);
    CHECK(r.imported == 0 && r.already == 2 && copies_of(e, GAME).size() == 2);
    CHECK(save_history::read(dir).doc["copies"].size() == 2);
}
}   // namespace

int main()
{
    test_names();
    test_jksv();
    test_zip_and_settings();
    test_checkpoint();
    test_left_alone();
    return CHECK_DONE("save copies of other apps: game and owner told never guessed, theirs untouched, a second run adds nothing passed");
}
