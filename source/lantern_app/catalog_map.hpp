// A Lantern server's apps and sections as the neutral library::Catalog the
// tabs read: an app becomes an item (its title id, version, kind, size and
// the address of its file), a section keeps its apps' order. Names are
// bounded and made safe for a screen; an app whose file is not https://, or
// whose title id is not 16 hex digits, is counted in `skipped` and left out.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <lantern/types.hpp>

#include "library/catalog.hpp"
#include "library/facts.hpp"
#include "library/services.hpp"

namespace lantern_app
{

// The index in Catalog::items of each app, by the app's id.
using AppIndex = std::map<std::string, size_t>;

// Adds `apps` to `catalog`; `origin` makes a relative `file` absolute.
void add_apps(library::Catalog& catalog, AppIndex& index, std::span<const lantern::App> apps, const std::string& origin);

// What a server says of a game (its title sheet, § 7): the facts the pages
// show, kept when Nlib API knows nothing of the game.
struct ServerTitle
{
    uint64_t       base = 0;   // the game's title id
    library::Facts facts;
};

// What a title sheet says for the game's page, bounded, every address made
// https:// or dropped (`origin` makes a relative one absolute).
library::Sheet sheet_of(const lantern::Title& title, const std::string& origin);

// `titles` as ServerTitles added to `out` (a title whose id is not 16 hex
// digits is left out), and each one's icon (https:// only; `origin` makes
// a relative one absolute) on the items of its game.
void add_titles(library::Catalog& catalog, std::vector<ServerTitle>& out, std::span<const lantern::Title> titles,
                const std::string& origin);

// The sections of `sections` over the items already in `catalog`, each in the
// server's order; an app id no item has is left out. A ranking keeps its word
// and the day it was counted (SPEC.md § 6.5).
void add_sections(library::Catalog& catalog, const AppIndex& index, std::span<const lantern::Section> sections);

// A request for a game as the screens read it; the title id is 0 when it is
// not 16 hex digits (another console's game).
library::TitleRequest title_request(const lantern::TitleRequest& request);

// Whether an item's `min_system` lets it on a console whose system is
// `device` ("18.1.0"): a floor the server worked out is only warned about, a
// version the package states itself is refused, and a version that cannot be
// read (either one) says nothing (SPEC.md L-6.1-6 to L-6.1-9).
// From the mildest to the strictest.
enum class SystemFit
{
    Ok,
    Warn,
    Refuse
};
SystemFit system_fit(const library::Item& item, std::string_view device);

}   // namespace lantern_app
