// saves/pending.cpp: the note that a restore is under way: written once, listed,
// removed; unknown keys skipped; a newer schema never read nor written over.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <filesystem>
#include <string>

#include "check.h"
#include "fs.hpp"
#include "saves/local_backups.hpp"
#include "saves/pending.hpp"
#include "temp_dir.hpp"

using save_restore::Mark;

namespace
{
constexpr uint64_t GAME = 0x0100ABCD00010000ull;

save_pending::Note note(const char* kept)
{
    return { .title_id = GAME, .uid0 = 1, .uid1 = 2, .kept = kept, .target_sha = "abc", .game = "Lantern Vale",
             .date = "2026-01-02", .time = "03:04:05" };
}

struct Card
{
    TempDir     t{"save_pending"};
    std::string data = t.path();
    Card() { fs::make_dirs(local_backups::dir_of(data, GAME)); }
    std::string file() const { return save_pending::path_of(data, note("a.zip")); }
};

void test_written_once()
{
    Card c;
    CHECK(save_pending::list(c.data).empty() && !save_pending::has(c.data, GAME, 1, 2));
    CHECK(save_pending::add(c.data, note("a.zip")) == Mark::Made);
    CHECK(save_pending::has(c.data, GAME, 1, 2) && !save_pending::has(c.data, GAME, 1, 3));
    CHECK(save_pending::add(c.data, note("b.zip")) == Mark::Already);
    const auto all = save_pending::list(c.data);
    CHECK(all.size() == 1 && all[0].kept == "a.zip" && all[0].target_sha == "abc" && all[0].game == "Lantern Vale" &&
          all[0].uid1 == 2);
    save_pending::remove(c.data, note("a.zip"));
    CHECK(save_pending::list(c.data).empty() && !std::filesystem::exists(c.file()));
}

void test_other_versions()
{
    Card c;
    fs::write(c.file(), R"({"schema":1,"title_id":"0100ABCD00010000","uid0":"0000000000000001","uid1":"0000000000000002","kept":"a.zip","later":7})");
    CHECK(save_pending::list(c.data).size() == 1);
    const std::string newer = R"({"schema":2,"title_id":"0100ABCD00010000","kept":"a.zip"})";
    fs::write(c.file(), newer);
    CHECK(save_pending::list(c.data).empty());
    CHECK(save_pending::add(c.data, note("b.zip")) == Mark::Failed);
    save_pending::remove(c.data, note("a.zip"));
    CHECK(fs::read(c.file()) == newer);
}

void test_damaged()
{
    Card c;
    fs::write(c.file(), "{ cut");
    CHECK(save_pending::list(c.data).empty());
    CHECK(save_pending::add(c.data, note("a.zip")) == Mark::Made);
    // A name that leaves the folder is no note.
    fs::write(c.file(), R"({"schema":1,"title_id":"0100ABCD00010000","uid0":"0000000000000001","uid1":"0000000000000002","kept":"../x.zip"})");
    CHECK(save_pending::list(c.data).empty());
}
}   // namespace

int main()
{
    test_written_once();
    test_other_versions();
    test_damaged();
    return CHECK_DONE("save pending: written once, newer and damaged left alone");
}
