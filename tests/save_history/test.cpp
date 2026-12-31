// saves/history.cpp: the index of a game's copies: what is entered, the newest
// of a user, what went pruned, unknown keys kept, a newer schema left alone,
// and the games with copies on the card.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "fs.hpp"
#include "saves/history.hpp"
#include "saves/local_backups.hpp"
#include "temp_dir.hpp"

using namespace save_history;

namespace
{
const std::string TAG = local_backups::user_tag(1, 2), OTHER = local_backups::user_tag(3, 4);
constexpr uint64_t GAME = 0x0100ABCD00010000ull;

Entry entry(const char* date, const std::string& tag, const char* content)
{
    return { .file = local_backups::file_name(date, "09:00:00", tag), .date = date, .time = "09:00:00", .tag = tag,
             .kind = "account", .person = "Lea", .version = 65536, .content_sha256 = content, .size = 3 };
}

void test_index()
{
    TempDir t("save_history");
    const std::string dir = t.path();
    Index             index = read(dir);
    CHECK(!index.newer && latest(index, TAG).empty() && game_of(index).empty());
    const Entry a = entry("2026-11-10", TAG, "aaa"), b = entry("2026-11-12", TAG, "bbb"), c = entry("2026-11-11", OTHER, "ccc");
    add(index, b);
    add(index, a);
    add(index, c);
    Entry kept = entry("2026-11-13", TAG, "ddd");   // the copy before a restore is not the newest
    kept.file = local_backups::safety_name("2026-11-13", "09:00:00", TAG);
    add(index, kept);
    CHECK(latest(index, TAG) == "bbb" && latest(index, OTHER) == "ccc");
    CHECK(knows(index, a.file) && !knows(index, "x.zip"));
    CHECK(write(dir, index, GAME, "Frostline"));
    Index again = read(dir);
    CHECK(latest(again, TAG) == "bbb" && game_of(again) == "Frostline");
    CHECK(again.doc["schema"] == 1 && again.doc["title_id"] == "0100ABCD00010000" && again.doc["copies"].size() == 4);
    CHECK(again.doc["copies"][0]["game_version"] == 65536 && again.doc["copies"][0]["person"] == "Lea");
    prune(again, { a.file, c.file });
    CHECK(latest(again, TAG) == "aaa" && again.doc["copies"].size() == 2);
    // The game not named any more keeps its name; what this does not know stays.
    again.doc["later"] = 7;
    again.doc["copies"][0]["save_id"] = "s_03";
    CHECK(write(dir, again, GAME, ""));
    Index third = read(dir);
    CHECK(game_of(third) == "Frostline" && third.doc["later"] == 7 && third.doc["copies"][0]["save_id"] == "s_03");
}

void test_unreadable_and_newer()
{
    TempDir t("save_history_newer");
    const std::string dir = t.path();
    fs::write(dir + "/history.json", "not json");
    Index broken = read(dir);
    CHECK(!broken.newer && broken.doc.is_object() && broken.doc.empty());
    const std::string newer = "{\"schema\": 2, \"copies\": []}";
    fs::write(dir + "/history.json", newer);
    Index index = read(dir);
    CHECK(index.newer && latest(index, TAG).empty());
    add(index, entry("2026-11-10", TAG, "aaa"));
    CHECK(!write(dir, index, GAME, "Frostline") && fs::read(dir + "/history.json") == newer);
    // Keys of another shape are not trusted.
    fs::write(dir + "/history.json", "{\"copies\": [1, {\"user\": 5}], \"game\": 3}");
    Index odd = read(dir);
    CHECK(latest(odd, TAG).empty() && game_of(odd).empty());
}

void test_titles()
{
    TempDir t("save_history_titles");
    CHECK(titles(t.path()).empty());
    const std::string dir = local_backups::dir_of(t.path(), GAME);
    fs::make_dirs(dir);
    fs::make_dirs(t.path() + "/saves/notatitle");
    fs::make_dirs(local_backups::dir_of(t.path(), GAME + 0x1000));   // no copy: not listed
    fs::write(dir + "/" + local_backups::file_name("2026-11-10", "09:00:00", TAG), "abc");
    fs::write(dir + "/" + local_backups::safety_name("2026-11-11", "09:00:00", TAG), "de");
    Index index = read(dir);
    CHECK(write(dir, index, GAME, "Frostline"));
    const auto list = titles(t.path());
    CHECK(list.size() == 1 && list[0].id == GAME && list[0].game == "Frostline" && list[0].copies == 2 && list[0].bytes == 5);
}
}   // namespace

int main()
{
    test_index();
    test_unreadable_and_newer();
    test_titles();
    return CHECK_DONE("save history: entries, the newest of a user, pruning, unknown keys, newer schema, the games passed");
}
