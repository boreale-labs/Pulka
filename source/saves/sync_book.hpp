// sync_book — what this console has sent of its games' saves, and what is left
// to send (lantern SPEC.md § 9.6): data_dir()/saves/sync.json. Which server the
// person chose, the identifier drawn for each user of the console, the backup
// each save was last sent as (its base) and the one upload under way. It knows
// nothing of how a copy travels: the server's uploads are lantern_app/save_sync,
// and a link between two consoles would use the same book. A file of a newer
// schema is read as absent and never written over; unknown keys are kept. No
// account id of the console is in it, only local_backups' tags, which stay on
// the card. Plain C++, host-tested (tests/save_sync).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>

#include "saves/history.hpp"

namespace sync_book
{

constexpr int         SCHEMA = 1;
constexpr const char* NAME = "sync.json";

struct Book
{
    nlohmann::json doc;             // as read, its unknown keys with it
    bool           newer = false;   // a later version wrote it: never written over
};

// data_dir()/saves/sync.json; an empty book when missing or unreadable.
Book read(const std::string& data_dir);
[[nodiscard]] bool write(const std::string& data_dir, Book& book);

// The uid of the server the saves go to, "" when none was chosen.
std::string server(const Book& book);
void        choose(Book& book, const std::string& uid);   // "" to stop
// A server chosen before saves were a service (SPEC.md § 5.12): the yes given
// then is to be recorded once. Leaves with the version after the next release.
bool        consent_to_carry(const Book& book);
void        consent_recorded(Book& book);

// The identifier of the user of this tag, "" before one was drawn. Kept whatever the server.
std::string person(const Book& book, const std::string& tag);
void        set_person(Book& book, const std::string& tag, const std::string& person);

// The save of one user for one game, on one server.
struct Line
{
    std::string base;      // the save_id its next backup follows, "" for none
    std::string content;   // the content_sha256 last sent
};
Line line(const Book& book, const std::string& uid, uint64_t title_id, const std::string& tag);
// The copy `file` went as `save_id`: the base of what follows.
void sent(Book& book, const std::string& uid, uint64_t title_id, const std::string& tag, const std::string& file,
          const std::string& content, const std::string& save_id);
// The copy `file` was put back into the save: what follows it follows the backup
// it was sent as, or starts a line of its own when it never was.
void restored(Book& book, uint64_t title_id, const std::string& tag, const std::string& file);

// An upload under way, kept so that it resumes with the same bytes: the header
// its file key is sealed in, and the server's address for it.
struct Pending
{
    uint64_t    title_id = 0;
    std::string tag, file;
    std::string header;    // the 88 bytes of the encrypted backup's header, in hex
    std::string url;       // "" before the server opened it
    uint64_t    offset = 0, chunk = 0;
    std::string sha256;    // of the encrypted bytes, in hex
    std::string content;   // the copy's content_sha256
};
// False when there is none for this server.
bool pending(const Book& book, const std::string& uid, Pending* out);
void set_pending(Book& book, const std::string& uid, const Pending& pending);
void clear_pending(Book& book, const std::string& uid);

// A copy to send.
struct Due
{
    uint64_t            title_id = 0;
    std::string         game;   // "" when never written
    std::string         dir;    // where its file is
    save_history::Entry copy;
};
// Of each game and user, the newest copy made here when it holds something the
// server of `uid` was not sent: the oldest first. The system's own data (bcat)
// and the copies taken from other apps are never sent.
std::vector<Due> due(const std::string& data_dir, const Book& book, const std::string& uid);

}   // namespace sync_book
