// history — what a game's copies on the SD card (saves/local_backups) are:
// data_dir()/saves/<TITLE ID>/history.json, one entry a copy with when it was
// made, whose save it is, the game's version and what it holds
// (save_archive::Content). That digest is how a copy that would hold nothing
// new is not made, and what a sync sends later (lantern SPEC.md § 9.6). A
// file of a newer schema is read as absent and never written over; unknown
// keys are kept. A copy has an identifier drawn at random and names the copy
// it follows, so that two consoles can tell their lines apart without a
// server to number them. Plain C++, host-tested (tests/save_history).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>

namespace save_history
{

constexpr int         SCHEMA = 1;
constexpr const char* NAME = "history.json";

struct Entry
{
    std::string file{};          // the zip's name beside the index
    std::string date{}, time{};  // "2026-11-14", "11:12:54"
    std::string tag{};           // local_backups::user_tag
    std::string kind{};          // "account", "device" or "bcat"
    std::string person{};        // the user's nickname ("" for a shared save)
    uint32_t    version = 0;     // the game's, 0 when unknown
    std::string content_sha256{};
    uint64_t    size = 0;        // the zip's bytes
    std::string source{};        // "jksv" or "checkpoint" when taken from that app, else ""
    std::string id{};            // new_id(), "" for a copy from before they had one
    std::vector<std::string> parents{};   // the ids of the copies it follows
};

struct Index
{
    nlohmann::json doc;          // as read, its unknown keys with it
    bool           newer = false;   // a later version wrote it: never written over
};

// The index of the game's folder `dir`; an empty one when missing or unreadable.
Index read(const std::string& dir);
// Writes it, with the game's name (kept for a game deleted since). False when
// it cannot, or a later version wrote what is there.
[[nodiscard]] bool write(const std::string& dir, Index& index, uint64_t title_id, const std::string& game);

// 32 lower-case hex digits, drawn at random.
std::string new_id();
void add(Index& index, const Entry& entry);
// The id of the newest copy of `tag` made here, "" when it has none.
std::string latest_id(const Index& index, const std::string& tag);
// The entry of the newest copy of `tag` made here; false when there is none.
bool newest(const Index& index, const std::string& tag, Entry* out);
// The entry of the copy `file`; an empty one (no file) when it has none.
Entry entry_of(const Index& index, const std::string& file);
// The tags of the users with a copy made here.
std::vector<std::string> users(const Index& index);
// The entries whose file is not in `files` dropped.
void prune(Index& index, const std::vector<std::string>& files);
// Whether a copy of `tag` holds `content`, whatever made it.
bool holds(const Index& index, const std::string& tag, const std::string& content);
// Whether `file` has an entry.
bool knows(const Index& index, const std::string& file);
// What the newest copy of `tag` holds, "" when there is none. The copy kept
// before a restore (local_backups::safety_name) is not one.
std::string latest(const Index& index, const std::string& tag);
// The game's name as written, "" when none.
std::string game_of(const Index& index);

// The games with copies under data_dir()/saves, and the room their folders take.
struct Title
{
    uint64_t    id = 0;
    std::string game;            // "" when never written
    size_t      copies = 0;
    uint64_t    bytes = 0;
};
std::vector<Title> titles(const std::string& data_dir);

}   // namespace save_history
