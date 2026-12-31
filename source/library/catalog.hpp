// catalog — what a Lantern server offers, as the tabs read it: items (a
// package: its address, size, title id, version, kind and SHA-256), sections
// of them, the message of the day. One neutral model, filled by
// lantern_app/catalog_map from the server's apps and sections.
//
// Every address is made absolute against the server's and kept only when it
// is https:// (no package over plain HTTP). Strings are bounded, control
// characters made spaces, so a server's text cannot add lines to a screen.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace library
{

enum class Kind : uint8_t { Unknown, Base, Update, Dlc };

// Whether `url` is an address a server's files are read at: https://, or http://
// for a server of the local network accepted without encryption. What is sent
// there is decided at the connection (the kit's clear_link), not here.
inline bool web_address(std::string_view url)
{
    return (url.size() > 8 && url.starts_with("https://")) || (url.size() > 7 && url.starts_with("http://"));
}

// The list of a file's chunks and their hashes (SPEC.md § 22.1): where the server has it, its own size and SHA-256.
struct ChunkList
{
    std::string url;      // absolute (web_address)
    uint64_t    size = 0;
    std::string sha256;   // lower-case hex
    bool operator==(const ChunkList&) const = default;
    bool usable() const { return web_address(url) && size && sha256.size() == 64; }
};

// Said once at start: whether this console installs packages (true until told).
void set_console_installs(bool installs);
bool console_installs();

struct Item
{
    std::string name;   // shown: the server's, else the file name
    std::string url;    // absolute (web_address)
    uint64_t    size = 0;
    uint64_t    title_id = 0;   // 0: unknown
    uint32_t    version = 0;
    bool        has_version = false;
    Kind        kind = Kind::Unknown;
    std::string sha256;            // lower-case hex of the file as the server serves it ("" when unknown)
    std::string icon_url;          // the game's icon (web_address; "" for none: the server did not say)
    std::string format;            // the package's: "nsp", "nsz", "xci", "nup"... ("" when the server did not say)
    std::string version_name;      // the version as the game shows it ("1.0.3"; "" when the server did not say)
    uint64_t    installed_size = 0;   // what it takes on the console once installed (0: the server did not say)
    std::string min_system;        // the system it asks for ("18.1.0"; "" when the server did not say)
    bool        min_system_exact = false;   // the package states it itself: an older system cannot run it
    std::optional<ChunkList> chunks;   // the file's (nothing: the server does not list them)

    bool        for_launcher = false;   // may be placed for a launcher where nothing installs (L-A.1-7)

    // Placed on the SD card for a launcher, never installed (SPEC.md Annex A.1):
    // a `nup`, and, where nothing installs, a package marked `for_launcher`.
    bool placed() const;
    // Made for a Switch 2 alone, as far as it can be told: a Switch 1 is not shown it (library/titles).
    bool switch2_only() const;
};

struct Section
{
    std::string         id, title;
    std::vector<size_t> items;        // indexes in Catalog::items, in the server's order
    std::string         kind;         // a ranking the server counted: its word ("most-played", library/charts); "" for a shelf
    std::string         calculated;   // the day of that count ("2026-12-21"; "" when not said)
};

// A score a server says of a game (SPEC.md § 7.1), out of 100.
struct Score
{
    std::string source;             // who gave it ("OpenCritic", "IGDB", "Steam")
    bool        players = false;    // players' rather than the critics'
    int         score = 0;          // 0..100
    uint64_t    count = 0;          // how many ratings (0: not said)
    bool operator==(const Score&) const = default;
};

// How much a game is looked at these days (SPEC.md § 7.1).
struct Popularity
{
    int score = 0;    // 1..100 (0: not said)
    int trend = 0;    // the change over the week, in percent (0: not said or none)
    bool operator==(const Popularity&) const = default;
};

// Another store the game is sold on; its page's address is only ever shown, for a phone.
struct Shop
{
    std::string name, url;   // url: https://, "" when not said
    bool operator==(const Shop&) const = default;
};

// Who a field of the sheet comes from (L-7.1-8: shown with the field).
struct Credit
{
    std::string about;     // the field: "summary", "description", "screenshots", "icon", "banner", "scores"
    std::string source;    // "Wikipedia", "IGDB"...
    std::string url;       // https://, "" when not said
    std::string license;   // "CC-BY-SA-4.0", "" when not said
    bool operator==(const Credit&) const = default;
};

// What a server's sheet for a game adds beyond its facts, for the game's page.
// Kept once per game (by its base title id), not on each of its items.
struct Sheet
{
    std::string              banner_url{};    // https:// ("" for none)
    std::string              summary{};       // bounded, one text ("" for none)
    std::string              description{};   // bounded, several lines ("" for none)
    std::vector<std::string> screenshots{};   // https://, at most MAX_SHOTS
    std::vector<Score>       scores{};
    std::optional<Popularity> popularity{};
    std::vector<uint64_t>    similar{};       // the base ids of the games most like it, the most alike first
    std::vector<Shop>        also_on{};
    std::vector<Credit>      credits{};

    bool empty() const
    {
        return banner_url.empty() && summary.empty() && description.empty() && screenshots.empty() && scores.empty() &&
               !popularity && similar.empty() && also_on.empty() && credits.empty();
    }
    // The first credit of a field; nullptr when its server gave none.
    const Credit* credit(std::string_view about) const;
    bool operator==(const Sheet&) const = default;
};

constexpr size_t MAX_SHOTS = 8, MAX_SCORES = 8, MAX_SIMILAR = 24, MAX_STORES = 8, MAX_CREDITS = 16;

// A licence's id as a person reads it: "CC-BY-SA-4.0" -> "CC BY-SA 4.0", anything else as it is.
std::string license_words(const std::string& id);
// An address as shown in a line: no scheme, no "www.", no last slash.
std::string short_address(const std::string& url);
// "CC BY-SA 4.0" first, then who and where: what goes with a text (the licence is never the part cut off).
std::string credit_words(const Credit& credit);

// Each field of `from` that `into` lacks, with the credits of that field: two
// servers' sheets of one game, the first one's word kept.
void merge_sheet(Sheet& into, const Sheet& from);

struct Catalog
{
    std::map<uint64_t, Sheet>      sheets;
    std::vector<Item>              items;
    std::vector<Section>           sections;
    std::string                    motd;
    size_t                         skipped = 0;   // items left out (not https, a bad id)
    bool                           truncated = false;   // the server lists more than was read
};

constexpr size_t MAX_ITEMS = 100000;

// `ref` made absolute against `base` (RFC 3986: an absolute URL, "//host",
// "/path", or a path relative to the base's folder, with "." and ".."
// resolved). "" when the result is not https:// or `ref` is not an address;
// against an http:// base, when it is not on that base's own origin or https://.
std::string resolve(const std::string& base, const std::string& ref);

// A Switch 2 Edition's program (SPEC.md Annex A.1, L-A.1-6): an id in 04 whose lowest 13 bits are 1 to 7FF. It is
// a base game of its own, listed under the first Switch game it is the edition of; only a Switch 2 runs it.
bool is_edition(uint64_t title_id);
// The edition ids a game (a base game's title id) can have: the first and the last, both included.
uint64_t first_edition_of(uint64_t game);
uint64_t last_edition_of(uint64_t game);

// An id in 04: a game made for Switch 2 (its own id, its update and add-ons) or a Switch 2 Edition's program
// (L-A.1-6). Neither runs on a Switch 1.
bool switch2_title(uint64_t title_id);

// What a title id is: a base game ends in 000 with bit 12 clear (or is a Switch 2 Edition's program), its update
// in 800, an add-on has bit 12 set.
Kind kind_of(uint64_t title_id);
// The base game a title id belongs to: a Switch 2 Edition's is the first Switch game, 04 made 01.
uint64_t base_of(uint64_t title_id);

// A server's text for a screen: at most `max` bytes, never cutting a
// UTF-8 sequence, control characters made spaces.
std::string display_text(const std::string& s, size_t max);
// The same for a text of several lines: its line breaks are kept.
std::string display_lines(const std::string& s, size_t max);

// "2026-11-06T10:20:30Z" as POSIX time, 0 when it is not that.
int64_t posix_time(const std::string& iso);

}   // namespace library
