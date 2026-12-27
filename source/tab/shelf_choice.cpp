// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/shelf_choice.hpp"

#include <aurore.hpp>

#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace shelf_choice
{

namespace
{
constexpr const char* LIBRARY_WORDS[] = { "name", "publisher", "newest", "to_get_first", "most_played", "recently_played", "best_known",
                                          "best_reviewed", "best_rated" };   // then the largest, said as in the Catalogue
constexpr const char* CATALOGUE_WORDS[CATALOGUE_ORDERS] = { "name", "newest", "largest", "publisher", "best_known", "best_reviewed", "best_rated",
                                                            "shelves", "section" };
constexpr const char* TOGETHER = "all";    // config catalogue_servers
constexpr const char* APART = "each";
constexpr const char* HOMEBREW_WORDS[HOMEBREW_ORDERS] = { "name", "updates", "largest", "best_level", "newest" };
}   // namespace

std::string order_text(Order order)
{
    if (order == Order::Largest) return "pulka/library/sort_values/largest"_i18n;
    return aurore::getStr(std::string("pulka/installed/order_values/") + LIBRARY_WORDS[(size_t)order]);
}

std::string home_count(shown_kinds::Kinds kinds, size_t n)
{
    if (kinds == shown_kinds::Kinds::Homebrews) return aurore::getStr("pulka/shore/count_homebrews", n);
    if (kinds == shown_kinds::Kinds::Both) return aurore::getStr("pulka/shore/count_both", n);
    return aurore::getStr("pulka/shore/count_games", n);
}

std::string home_more(shown_kinds::Kinds kinds)
{
    if (kinds == shown_kinds::Kinds::Homebrews) return "pulka/shore/more_console_homebrews"_i18n;
    if (kinds == shown_kinds::Kinds::Both) return "pulka/shore/more_console_both"_i18n;
    return "pulka/shore/more_console_games"_i18n;
}

std::string home_all(shown_kinds::Kinds kinds)
{
    if (kinds == shown_kinds::Kinds::Homebrews) return "pulka/shore/all_homebrews"_i18n;
    if (kinds == shown_kinds::Kinds::Both) return "pulka/shore/all_both"_i18n;
    return "pulka/shore/all_games"_i18n;
}

const char* order_word(Order order)
{
    return order == Order::Largest ? "largest" : LIBRARY_WORDS[(size_t)order];
}

Order default_order()
{
    for (size_t i = 0; i < ORDERS; i++)
        if (config::get().library_order == order_word((Order)i)) return (Order)i;
    return Order::MostPlayed;
}

bool is_default(const Library& chosen)
{
    return chosen.order == default_order() && !chosen.filter.active() && !chosen.homebrew && !chosen.games_only && !chosen.to_get;
}

void reset(Library& chosen)
{
    chosen = {};
    chosen.order = default_order();
}

std::string catalogue_order_text(size_t order)
{
    return aurore::getStr(std::string("pulka/library/sort_values/") + CATALOGUE_WORDS[order]);
}

std::string homebrew_order_text(size_t order)
{
    return aurore::getStr(std::string("pulka/library/sort_values/") + HOMEBREW_WORDS[order]);
}

library::Sort sort_of(size_t order)
{
    if (order == IN_SECTION) return library::Sort::Section;
    return order == SHELVES ? library::Sort::Name : (library::Sort)order;
}

void Catalogue::choose_section(const std::string& id)
{
    this->section = id;
    if (!id.empty()) this->order = IN_SECTION;
    else if (this->order == IN_SECTION) this->order = 0;
}

void Catalogue::choose_servers(const std::string& id, bool apart)
{
    if (id != this->server_id) this->choose_section("");
    this->server_id = id;
    this->by_server = id.empty() && apart;
    const std::string kept = !id.empty() ? id : apart ? APART : TOGETHER;
    if (config::get().catalogue_servers == kept) return;
    klog::debug("catalogue", "the servers shown are kept: {}", id.empty() ? kept : "one");
    config::get().catalogue_servers = kept;
    ui::save_config();
}

void restore()
{
    const std::string& kept = config::get().catalogue_servers;
    catalogue().by_server = kept == APART;
    catalogue().server_id = kept == APART || kept == TOGETHER ? "" : kept;
    library().order = default_order();
    klog::debug("catalogue", "the servers shown last time: {}", catalogue().server_id.empty() ? kept : "one");
}

Library& library()
{
    static Library chosen;
    return chosen;
}

Catalogue& catalogue()
{
    static Catalogue chosen;
    return chosen;
}

}   // namespace shelf_choice
