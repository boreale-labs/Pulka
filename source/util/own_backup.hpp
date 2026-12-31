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
// The kinds of data a backup may hold (app_backup::Part), as the person ticks
// them and as a server that asks is told them (SPEC.md § 9.5): never changed.
constexpr const char* PART_SETTINGS = "settings";
constexpr const char* PART_WISHLIST = "wishlist";
constexpr const char* PART_PUT_AWAY = "put_away";

struct Held
{
    std::string           shared;          // config.json, as config::snapshot gives it
    std::vector<uint64_t> wishlist, put_away;   // the latest first
    bool                  switch2 = false;              // the console it is read on
};

// The backup, "" when it cannot be made. `print`: the same as long as nothing
// it holds changed, whatever the date and the version. `parts`: the ids the
// person wants in it (null: all); an empty list is left out of it and of
// `parts`, so that restoring keeps the console's, unless nothing else is left.
std::string make(const std::tm& now, const std::string& version, const Held& held, std::string* print,
                 std::vector<std::string>* parts = nullptr);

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

// The parts a file of a backup belongs to, for a restore of some of them; none
// for an entry this build does not know, which every restore takes.
std::vector<std::string> parts_of(const std::string& entry);

// What a backup holds, for its screen: each entry's size in clear, and for the
// two lists how many games. Empty when the backup is not read.
struct Part
{
    std::string entry;       // SETTINGS, WISHLIST, PUT_AWAY
    uint64_t    size = 0;
    size_t      games = 0;   // of a list
};
std::vector<Part> parts(const std::string& bytes);

// Some settings mean something on one console model alone (the NUP folder on a Switch 2, compression on a
// Switch 1…): a backup holds those of the console it is made on and says its model, and one is only put back on
// the same model.

// The settings a backup carries, out of config.json; "" when it is not read.
std::string settings_from(const std::string& shared, bool switch2);
// config.json with the settings of `kept` in it, the rest untouched; "" when one of the two is not read.
// `changes`: how many differed. `left_out`: how many differed and were not taken, being of one model and the
// backup made on the other, or by a Pulka that did not say which.
std::string settings_into(const std::string& current, const std::string& kept, bool switch2, size_t* changes = nullptr,
                          size_t* left_out = nullptr);

}   // namespace own_backup
