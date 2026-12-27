// shelf_choice — what is chosen in the Library and in the Catalogue (the order,
// the filter, the search, the homebrew in place of the games), whichever look
// shows them: the tabs (tab/library_tab, tab/catalogue_tab) or the places of
// the "horizon" one (activity/shore_library, activity/shore_catalogue). It
// stays for this run; which servers the Catalogue shows, from one run to the next.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <string>

#include "library/facts.hpp"
#include "library/titles.hpp"
#include "util/shown_kinds.hpp"

namespace shelf_choice
{

// The Library's orders.
enum class Order : int { Name, Publisher, Newest, ToGetFirst, MostPlayed, RecentlyPlayed, BestKnown, BestReviewed, BestRated, Largest };
constexpr size_t ORDERS = 10;
std::string order_text(Order order);

struct Library
{
    Order           order = Order::MostPlayed;   // restore() puts the player's own
    library::Filter filter;
    bool            homebrew = false;   // the homebrew the console has shown, not its games
    bool            games_only = false;   // the console's games, without its homebrew's icons
    bool            to_get = false;     // only the games with something to get (the places' chip)
};
Library& library();
// What Home says of the console's titles it shows (util/shown_kinds): how many
// there are, what the tile to the others says under its number, and its title.
std::string home_count(shown_kinds::Kinds kinds, size_t n);
std::string home_more(shown_kinds::Kinds kinds);
std::string home_all(shown_kinds::Kinds kinds);
// The order the Library opens in (config library_order), and its word kept.
Order       default_order();
const char* order_word(Order order);
// Whether the Library shows everything in its usual order.
bool is_default(const Library& chosen);
// Back to it: the usual order, no filter, games and homebrew.
void reset(Library& chosen);

// The Catalogue's orders, as library::Sort's, then the shelves (a row of covers a
// genre, by name) and the server's own order, with a section chosen only.
constexpr size_t SHELVES = 7, IN_SECTION = 8, CATALOGUE_ORDERS = 9;
std::string catalogue_order_text(size_t order);
library::Sort sort_of(size_t order);

// The homebrew's, as HomebrewPanel::Order: by name, the updates first, the largest first, the best
// rated by their source first, the newest first.
constexpr size_t HOMEBREW_ORDERS = 5, HOMEBREW_BEST = 3;
std::string homebrew_order_text(size_t order);

struct Catalogue
{
    std::string     server_id;           // "": every one
    bool            by_server = false;   // every one, each server's games on a row of their own
    std::string     query;
    size_t          order = 0;
    std::string     section;
    bool            homebrew = false;    // the homebrew shown, not the games
    size_t          homebrew_order = HOMEBREW_BEST;
    std::string     homebrew_from;       // "" everywhere, a server's id or a source's address
    std::string     homebrew_category;   // of the sources', "" all
    std::string     open_homebrew;       // the one whose sheet opens once they are read
    library::Filter filter;

    // A section is shown in the server's order until another one is chosen.
    void choose_section(const std::string& id);
    // What the player chose to see: a server (`id`), or every one, `apart` or together. Kept (config catalogue_servers).
    void choose_servers(const std::string& id, bool apart);
};
Catalogue& catalogue();
// The order and the servers chosen in an earlier run. Once, after config::load().
void restore();

}   // namespace shelf_choice
