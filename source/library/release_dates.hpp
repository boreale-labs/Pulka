// release_dates — when a game of the Switch and the Switch 2 comes out, from
// Atlas' platforms/switch/dates.json (https://github.com/boreale-labs/Atlas,
// schema 1): a day and an id for each eShop region (US, GB for Europe, JP),
// and what was announced (a day, a month, a quarter or a year) for a game no
// eShop dates yet. The rules are lantern-bridge's (wish_releases.py): the
// region of the language, else the earliest day known; only a day is ever
// told; a day 0 is a store's placeholder. A game keyed by a Wikidata item
// (no title id yet) is skipped.
//
// Plain C++ for the host tests (tests/library_releases).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace library
{

enum class Precision : uint8_t { None, Month, Quarter, Year };

// What a game's entry says to who reads one language.
struct Release
{
    uint32_t    day = 0;                       // YYYYMMDD, 0: none known: the only thing told
    Precision   precision = Precision::None;   // without a day, the period announced
    uint32_t    first = 0;                     // and its first day, YYYYMMDD
    std::string url;                           // its page in the eShop, "" without one
};

// A game's page in the eShop of who reads `locale` ("fr", "pt-BR"…).
std::string eshop_page(std::string_view locale, std::string_view nsu_id);

class DatesBook
{
  public:
    static constexpr size_t MAX_GAMES = 5000;

    // From dates.json; false when it is not one (the book is left empty).
    bool from_json(const std::string& text);
    // By a base game's title id; nothing when the file says nothing of it.
    std::optional<Release> release(uint64_t id, std::string_view locale) const;
    // The game's name there, "" without one: for a wish nothing else names.
    std::string        name_of(uint64_t id) const;
    size_t             size() const { return this->games.size(); }
    const std::string& generated() const { return this->day; }

  private:
    struct Store   // a game in one region's eShop
    {
        uint32_t    day = 0;
        std::string nsu_id;
    };
    struct Entry
    {
        std::array<Store, 3> stores;   // US, GB, JP
        std::string          name;
        uint32_t             expected = 0;
        Precision            precision = Precision::None;
    };
    std::unordered_map<uint64_t, Entry> games;
    std::string                         day;
};

}   // namespace library
