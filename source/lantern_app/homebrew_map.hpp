// A Lantern server's homebrew catalogue (SPEC.md § 8) for the Homebrew tab:
// the entries paged from `GET /homebrew`, each kept whole (the install needs
// the package and its manifest) with the texts a screen shows made safe and
// the address of its file made absolute (https only). An entry with a bad
// id or a file that is not https:// is counted in `skipped` and left out.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <lantern/lantern.hpp>

namespace lantern_app
{

struct HomebrewItem
{
    lantern::Homebrew entry;
    std::string       name, author, summary, description, version;
    std::string       url;    // the chosen package's file, absolute
    std::string       chunks_url;   // its chunk index (SPEC.md 22.1), absolute https://, or ""
    std::string       icon;   // https:// or ""
    uint64_t          size = 0;
    bool              apart = false;   // on a Switch 2: listed for another console alone, shown apart (L-8.2-15)
};

struct HomebrewList
{
    std::vector<HomebrewItem> items;
    size_t                    skipped = 0;
    bool                      truncated = false;
};

constexpr size_t MAX_HOMEBREW = 2000;

// Adds `entries` to `list`; `origin` makes a relative file absolute and
// `arch` ("" when the platform has none) picks the package, and `console`
// ("switch1", "switch2", "" when it cannot be told) picks the one listed for
// it (L-8.2-13): that one is then the entry's `package`.
void add_homebrew(HomebrewList& list, std::span<const lantern::Homebrew> entries, const std::string& origin,
                  const std::string& arch, const std::string& console = "");

// The entries of `list` that are the same app as `index` under another id, as
// a server lists its Switch 1 and Switch 2 versions: the same name and
// author, case aside, and an author at all; the first MAX_SAME_APP of them.
// Not a proof: what each was built for is read from its own bytes.
constexpr size_t MAX_SAME_APP = 4;
std::vector<size_t> same_app(const HomebrewList& list, size_t index);

// The firmware `e` states it needs (`requires.min.firmware`, SPEC.md 8.7) when
// this console's `here` is older; "" when it is met, or either is not a dotted
// version. A warning, never a reason to refuse.
std::string firmware_needed(const lantern::Homebrew& e, std::string_view here);

// The homebrew of several servers as one list: each id once, its highest build,
// at the same build one that is not apart, then the earlier list's; and which list each entry is from, and
// its place there.
struct HomebrewOrigin
{
    size_t list = 0, item = 0;
};
struct HomebrewTogether
{
    HomebrewList                list;
    std::vector<HomebrewOrigin> from;
};
HomebrewTogether together(const std::vector<const HomebrewList*>& lists);

// Every page of the catalogue of `client` for `platform`, up to the bounds;
// an empty string when it was read, else why not.
std::string fetch_homebrew(lantern::Client& client, const std::string& platform, const std::string& origin,
                           const std::string& arch, const std::string& console, HomebrewList& out);

}   // namespace lantern_app
