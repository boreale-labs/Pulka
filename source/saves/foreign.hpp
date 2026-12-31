// foreign — the save copies JKSV and Checkpoint left on the SD card, taken into Pulka's own history
// (saves/history) as zips beside its copies (saves/local_backups), where "Restore a saved copy" finds
// them. Their files are only ever read; no save of the console is written. A copy whose game or
// owner cannot be told, or that cannot be read, is said, never guessed. Plain C++, host-tested
// (tests/save_foreign).
//
//   JKSV        <sd>/JKSV/<game>/<name>[.zip], or the folder its WorkingDirectory setting names.
//               The game and the owner come from .nx_save_meta.bin when the copy has one.
//               Without it: a folder named by the title id, by JKSV's Paths.json or after one
//               installed game; a copy named "<nickname> - <date>", as JKSV names it.
//   Checkpoint  <sd>/switch/Checkpoint/saves/0x<title id> <game>/<date> <nickname>/, and device/
//               for the console's shared saves.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace save_foreign
{

struct User
{
    uint64_t    uid0 = 0, uid1 = 0;
    std::string name;             // the nickname
    bool        device = false;   // the console's shared save, of no account
};

struct Env
{
    std::string                     sd;      // the SD card's root
    std::string                     data;    // Pulka's folder
    std::vector<User>               users;
    std::map<uint64_t, std::string> games;   // the installed games' names, by title id

    // The rest may be left empty. `room`: whether the card can take that many more bytes.
    std::function<bool(uint64_t bytes)>            room = {};
    std::function<bool()>                          stop = {};
    std::function<void(size_t done, size_t total)> progress = {};
    std::mutex*                                    writing = nullptr;   // held while a game's folder is written
};

enum class Why
{
    UnknownGame,
    UnknownOwner,    // nothing says whose save it is
    OtherProfile,    // a profile this console does not have
    Unreadable,
    Empty,           // no file: restoring it would empty the save
    NoRoom,
    NewerHistory,    // a later Pulka wrote the game's history: left alone
    NotWritten,
};

struct Skipped
{
    std::string path;   // from the SD card's root
    Why         why;
};

struct Report
{
    size_t               imported = 0;
    size_t               already = 0;   // the history holds that content for that owner
    std::vector<Skipped> skipped;
};

Report run(const Env& env);

// A name as JKSV writes it in a path: accents folded, the characters it forbids dropped; "" when it
// holds one JKSV cannot write (it then names the folder by the title id).
std::string jksv_safe(const std::string& name);

}   // namespace save_foreign
