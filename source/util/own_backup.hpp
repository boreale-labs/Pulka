// own_backup — what a backup of Pulka holds and how it comes back: the
// settings, the wishlist and the games put away, as one file of several (the
// kit's util/backup_pack). Never in one: the servers, a token, a key, an
// address the user typed, what this console fetched, saw or has under way.
// Plain C++ (nothing here touches the SD card or the screen), host-tested
// (tests/own_backup). action/server_backup_flow sends and restores them.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <vector>

#include "util/backup_pack.hpp"

namespace own_backup
{

constexpr int         SCHEMA      = 1;   // of settings.json (docs/contributing/formats.md)
constexpr size_t      MAX_GAMES   = 500;   // of each list, as action/wishlist and action/not_interested keep
constexpr const char* APP         = "Pulka";
constexpr const char* SETTINGS    = "settings.json";
constexpr const char* WISHLIST    = "wishlist.txt";
constexpr const char* PUT_AWAY    = "not_interested.txt";

struct Held
{
    std::string           shared;          // config.json, as config::snapshot gives it
    std::vector<uint64_t> wishlist, put_away;   // the latest first
};

// The backup, "" when it cannot be made. `print`: the same as long as nothing
// it holds changed, whatever the date and the version.
std::string make(const std::tm& now, const std::string& version, const Held& held, std::string* print);

struct Contents
{
    std::string           created, version;
    std::string           settings;        // settings.json, "" when the backup has none
    std::optional<std::vector<uint64_t>> wishlist, put_away;   // none when the backup has none
};
// Read whole or not at all: on anything but Ok `out` is left as it was. A part
// the backup does not have is not an error (what the console has stays), one
// with none of them is Damaged. An entry this build does not know is passed over.
backup_pack::Status read(const std::string& bytes, Contents* out);

// What a backup holds, for its screen: each entry's size in clear, and for the
// two lists how many games. Empty when the backup is not read.
struct Part
{
    std::string entry;       // SETTINGS, WISHLIST, PUT_AWAY
    uint64_t    size = 0;
    size_t      games = 0;   // of a list
};
std::vector<Part> parts(const std::string& bytes);

// The settings a backup carries, out of config.json; "" when it is not read.
std::string settings_from(const std::string& shared);
// config.json with the settings of `kept` in it, the rest untouched; "" when
// one of the two is not read. `changes`: how many differed.
std::string settings_into(const std::string& current, const std::string& kept, size_t* changes = nullptr);

}   // namespace own_backup
