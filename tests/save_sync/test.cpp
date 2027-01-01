// source/saves/sync_book.cpp: what is due to a server, the base each save
// follows, the upload kept to resume, and a newer file left alone.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "saves/local_backups.hpp"
#include "saves/sync_book.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

namespace
{
constexpr uint64_t    GAME = 0x0100ABCD00010000;
constexpr const char* NOOR = "00000000000000aa";
constexpr const char* SHARED = "00000000000000bb";

void copy(const std::string& data, const std::string& time, const std::string& tag, const std::string& content, const std::string& kind = "account")
{
    const std::string dir = local_backups::dir_of(data, GAME);
    CHECK(paths::ensure_dir(data + "/saves") && paths::ensure_dir(dir));
    const std::string   name = local_backups::file_name("2026-12-31", time, tag);
    CHECK(paths::atomic_write(dir + "/" + name, "zip"));
    save_history::Index index = save_history::read(dir);
    const std::string   before = save_history::latest_id(index, tag);
    save_history::add(index, { .file = name, .date = "2026-12-31", .time = time, .tag = tag, .kind = kind, .person = "Noor",
                               .content_sha256 = content, .size = 3, .id = save_history::new_id(),
                               .parents = before.empty() ? std::vector<std::string>{} : std::vector<std::string>{ before } });
    CHECK(save_history::write(dir, index, GAME, "Frostline Tales"));
}

void test_identity()
{
    TempDir tmp("save_sync");
    copy(tmp.path(), "10:00:00", NOOR, "aa");
    copy(tmp.path(), "11:00:00", NOOR, "bb");
    const save_history::Index index = save_history::read(local_backups::dir_of(tmp.path(), GAME));
    save_history::Entry       last;
    CHECK(save_history::newest(index, NOOR, &last) && last.content_sha256 == "bb" && last.id.size() == 32);
    CHECK(last.parents.size() == 1 && last.parents[0].size() == 32 && last.parents[0] != last.id);
}

void test_due()
{
    TempDir tmp("save_sync");
    copy(tmp.path(), "10:00:00", NOOR, "aa");
    copy(tmp.path(), "11:00:00", NOOR, "bb");
    copy(tmp.path(), "09:00:00", SHARED, "cc", "device");
    copy(tmp.path(), "12:00:00", "00000000000000cc", "dd", "bcat");
    sync_book::Book book = sync_book::read(tmp.path());
    CHECK(sync_book::due(tmp.path(), book, "").empty());
    auto due = sync_book::due(tmp.path(), book, "u-1");
    // The newest of each user, the oldest first; never the system's own data
    CHECK(due.size() == 2 && due[0].copy.content_sha256 == "cc" && due[1].copy.content_sha256 == "bb" && due[1].game == "Frostline Tales");

    sync_book::choose(book, "u-1");
    sync_book::sent(book, "u-1", GAME, NOOR, due[1].copy.file, "bb", "s_1");
    CHECK(sync_book::write(tmp.path(), book));
    book = sync_book::read(tmp.path());
    CHECK(sync_book::server(book) == "u-1" && sync_book::line(book, "u-1", GAME, NOOR).base == "s_1");
    CHECK(sync_book::due(tmp.path(), book, "u-1").size() == 1);
    CHECK(sync_book::due(tmp.path(), book, "u-2").size() == 2);   // another server was sent nothing
}

void test_restored()
{
    TempDir         tmp("save_sync");
    sync_book::Book book = sync_book::read(tmp.path());
    sync_book::sent(book, "u-1", GAME, NOOR, "first.zip", "aa", "s_1");
    sync_book::sent(book, "u-1", GAME, NOOR, "second.zip", "bb", "s_2");
    sync_book::restored(book, GAME, NOOR, "first.zip");   // sent before: what follows follows it
    CHECK(sync_book::line(book, "u-1", GAME, NOOR).base == "s_1" && sync_book::line(book, "u-1", GAME, NOOR).content.empty());
    sync_book::restored(book, GAME, NOOR, "never.zip");   // never sent: a line of its own
    CHECK(sync_book::line(book, "u-1", GAME, NOOR).base.empty());
    sync_book::restored(book, GAME, SHARED, "first.zip");
    CHECK(!book.doc["servers"]["u-1"]["lines"].contains("0100ABCD00010000/00000000000000bb"));
}

void test_pending()
{
    TempDir            tmp("save_sync");
    sync_book::Book    book = sync_book::read(tmp.path());
    sync_book::Pending p{ .title_id = GAME, .tag = NOOR, .file = local_backups::file_name("2026-12-31", "10:00:00", NOOR),
                          .header = "4c54", .url = "https://x.example.org/u_1", .offset = 5, .chunk = 9, .sha256 = "ab", .content = "cd" };
    sync_book::set_pending(book, "u-1", p);
    CHECK(sync_book::write(tmp.path(), book));
    book = sync_book::read(tmp.path());
    sync_book::Pending q;
    CHECK(sync_book::pending(book, "u-1", &q) && q.title_id == GAME && q.url == p.url && q.offset == 5 && q.chunk == 9 && q.content == "cd");
    sync_book::clear_pending(book, "u-1");
    CHECK(!sync_book::pending(book, "u-1", &q));
    p.file = "../../elsewhere.zip";   // not a copy's name: never opened
    sync_book::set_pending(book, "u-1", p);
    CHECK(!sync_book::pending(book, "u-1", &q));
}

void test_newer()
{
    TempDir tmp("save_sync");
    CHECK(paths::ensure_dir(tmp.path() + "/saves"));
    CHECK(paths::atomic_write(tmp.path() + "/saves/sync.json", R"({"schema":2,"server":"u-1","more":true})"));
    sync_book::Book book = sync_book::read(tmp.path());
    CHECK(book.newer && sync_book::server(book).empty() && !sync_book::write(tmp.path(), book));
    CHECK(paths::atomic_write(tmp.path() + "/saves/sync.json", R"({"schema":1,"server":"u-1","more":true})"));
    book = sync_book::read(tmp.path());
    sync_book::set_person(book, NOOR, std::string(32, 'a'));
    CHECK(sync_book::write(tmp.path(), book));
    book = sync_book::read(tmp.path());
    CHECK(book.doc["more"] == true && sync_book::person(book, NOOR) == std::string(32, 'a'));
}
// A server chosen before saves were a service: its yes is recorded once.
void test_consent_carried()
{
    sync_book::Book book;
    CHECK(!sync_book::consent_to_carry(book));   // no server
    sync_book::choose(book, "u-1");
    CHECK(sync_book::consent_to_carry(book));
    sync_book::consent_recorded(book);
    CHECK(!sync_book::consent_to_carry(book));
    sync_book::choose(book, "");
    sync_book::choose(book, "u-2");
    CHECK(!sync_book::consent_to_carry(book));   // chosen since: asked then
}
}   // namespace

int main()
{
    test_identity();
    test_due();
    test_restored();
    test_pending();
    test_newer();
    test_consent_carried();
    return CHECK_DONE("sync book: copies named after the one before, what is due, the base after a restore, the upload kept, a newer file");
}
