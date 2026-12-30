// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_library.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include <aurore/cadran/ui/guarded.hpp>

#include "action/export_lists.hpp"
#include "action/game_page.hpp"
#include "action/library_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/safe_sheet.hpp"
#include "activity/camp_activity.hpp"
#include "activity/search_activity.hpp"
#include "lantern_kit/servers.hpp"
#include "library/titles.hpp"
#include "tab/filter_sheet.hpp"
#include "tab/shelf_choice.hpp"
#include "ui/shown_kinds_text.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;
using shelf_choice::Order;

namespace
{
LastGame s_game;   // the one last under the focus
size_t   s_homebrew_count = 0;   // how many homebrew were shown last, 0: not read yet

shelf_choice::Library& choice()
{
    return shelf_choice::library();
}

library::Sort score_of(Order order)
{
    return order == Order::BestKnown ? library::Sort::BestKnown : order == Order::BestReviewed ? library::Sort::BestReviewed : library::Sort::BestRated;
}

bool scored(Order order)
{
    return order == Order::BestKnown || order == Order::BestReviewed || order == Order::BestRated;
}

bool needs_facts()
{
    return filter_sheet::needs_facts(choice().filter) || choice().order == Order::Publisher || choice().order == Order::Newest;
}

bool as_lines()
{
    return config::get().library_view == "list";
}

}   // namespace

ShoreLibrary::ShoreLibrary(shore_parts::Home, horizon_scene::Canvas& laid, horizon_scene::Scene&) : ShoreShelf(laid, s_game)
{
    this->set_keys("pulka/home/search"_i18n);
    this->nlib_listener = nlib_flow::listen(ui::guarded(this->alive, [this]() { this->facts_came(); }));
    // The console's games as their first read goes: refresh() makes the list again when they changed.
    this->installed_listener = installed_flow::listen(ui::guarded(this->alive, [this]() { this->refresh(); }));
    this->refresh();
}

ShoreLibrary::~ShoreLibrary()
{
    nlib_flow::unlisten(this->nlib_listener);
    installed_flow::unlisten(this->installed_listener);
}

void ShoreLibrary::refresh()
{
    const auto  snap = insights::now();
    const auto  now_games = installed_flow::games();
    std::string now = std::format("{} {} {} {} {}|", snap->updates, snap->dlcs, snap->servers.size(), choice().homebrew, choice().games_only);
    now += std::format("{} {} {} {} {}", std::to_underlying(choice().order), choice().to_get, filter_sheet::summary(choice().filter), as_lines(),
                       (const void*)library_flow::installed().get());
    if (!choice().homebrew && now == this->key && now_games == this->games) return;
    this->key = std::move(now);
    this->read();
    this->present();
}

void ShoreLibrary::read()
{
    perf::Timed timed("Games list");   // the diagnostic report's timings
    this->read_console();
    this->all.clear();
    if (!this->games) return;
    const auto installed = library_flow::installed();
    for (const installed_flow::Game& g : *this->games) {
        Entry e;
        e.id = g.game.id;
        e.own = &g;
        e.found = insights::found_of(e.id);
        e.name = insights::name_of(e.id, g.name);
        if (e.found.data) e.state = library::state_of(e.found.title(), e.found.data->fetch.catalog, *installed);
        e.size = g.size;
        this->all.push_back(std::move(e));
    }
    klog::debug("library", "shore: {} game(s) on the console", this->all.size());
}

std::vector<size_t> ShoreLibrary::select() const
{
    const library::Filter&   filter = choice().filter;
    const Order              order = choice().order;
    const library::Selection by = filter_sheet::selection(filter, nullptr, library_flow::installed());
    const bool               asks_traits = !filter.series.empty() || !filter.studio.empty() || !filter.mode.empty() || !filter.theme.empty();
    struct Key
    {
        size_t      index;
        std::string name, publisher;
        uint64_t    figure = 0;   // the largest first
        bool        unnamed = false;   // last, whatever the order
    };
    std::vector<Key> keys;
    for (size_t i = 0; i < this->all.size(); i++) {
        const Entry& e = this->all[i];
        if (choice().to_get && !e.to_get()) continue;
        if (choice().games_only && !title_id_is_game(e.id)) continue;
        using State = library::Filter::State;
        if (filter.state == State::ToUpdate && !e.state.update_available) continue;
        if (filter.state == State::DlcsMissing && !e.state.dlcs_missing) continue;
        if (filter.state == State::NeverPlayed && (!e.own->play_known || e.own->launches || e.own->play_s)) continue;
        const library::Facts facts = by.facts(e.id);
        if (!library::matches(filter, facts) || (asks_traits && !by.traits(e.id, filter))) continue;
        Key k{ i, library::fold(e.name), "" };
        k.unnamed = e.name == shown_kinds::unnamed_text(e.id);
        switch (order) {
            case Order::Publisher: k.publisher = library::fold(facts.publisher); break;
            case Order::Newest: k.figure = facts.release_date; break;
            case Order::Largest: k.figure = e.size; break;
            // Something to get first, the most played of them first
            case Order::ToGetFirst: k.figure = e.to_get() ? e.own->play_s + 1 : 0; break;
            case Order::MostPlayed: k.figure = e.own->play_s; break;
            case Order::RecentlyPlayed: k.figure = e.own->last_played; break;
            case Order::Name: break;
            default: k.figure = (uint64_t)std::max(0, by.score(e.id, score_of(order)));
        }
        keys.push_back(std::move(k));
    }
    std::ranges::stable_sort(keys, [](const Key& a, const Key& b) {
        if (a.unnamed != b.unnamed) return b.unnamed;
        if (a.figure != b.figure) return a.figure > b.figure;
        if (a.publisher != b.publisher) return b.publisher.empty() || (!a.publisher.empty() && a.publisher < b.publisher);
        return a.name < b.name;
    });
    std::vector<size_t> kept;
    for (const Key& k : keys) kept.push_back(k.index);
    return kept;
}

void ShoreLibrary::present()
{
    if (choice().homebrew) {
        HomebrewPanel::What what;
        what.servers        = homebrew_flow::paired();
        what.installed_only = true;
        what.titles         = this->homebrew_titles();
        this->show_homebrew(std::move(what));
        if (const size_t n = this->homebrew->count()) s_homebrew_count = n;
        return;
    }
    std::vector<Way> offered;
    Why              why{ "pulka/shore/none_kept"_i18n, "" };
    if (!this->games) why.title = "pulka/installed/reading"_i18n;
    else if (this->all.empty()) {
        why = { "pulka/installed/empty_title"_i18n, "pulka/installed/empty_text"_i18n };
        if (lantern_kit::load_servers().empty())
            offered.push_back({ "add_server", "server", "pulka/library/add_server"_i18n, ui::guarded(this->alive, [this]() {
                library_flow::add(ui::guarded(this->alive, [this](const std::string&) {
                    insights::refresh();
                    this->key.clear();
                    this->refresh();
                }));
            }) });
    } else {
        offered.push_back({ "clear", "restore", "pulka/filters/clear"_i18n, ui::guarded(this->alive, [this]() {
            klog::info("library", "shore: filters cleared");
            choice().filter = {};
            choice().to_get = false;
            choice().games_only = false;
            this->refresh();
        }) });
    }
    this->show(this->select(), as_lines(), why, std::move(offered));
}

void ShoreLibrary::make_chips()
{
    shelf_choice::Library& c = choice();
    const auto pick = [this](bool others, bool games_only, bool to_get) {
        return [this, others, games_only, to_get]() {
            choice().homebrew = others;
            choice().games_only = games_only;
            choice().to_get = to_get;
            this->refresh();
        };
    };
    const auto lacking = std::ranges::count_if(this->all, &Entry::to_get);
    const auto games_n = std::ranges::count_if(this->all, [](const Entry& e) { return title_id_is_game(e.id); });
    const bool everything = !c.homebrew && !c.games_only && !c.to_get;
    this->chip("all", "", aurore::getStr("pulka/shore/chip_all", this->all.size()), everything, pick(false, false, false));
    this->chip("games", "", aurore::getStr("pulka/shore/chip_games", games_n), !c.homebrew && c.games_only && !c.to_get, pick(false, true, false));
    this->said_homebrew = s_homebrew_count;
    this->chip("homebrew", "", s_homebrew_count ? aurore::getStr("pulka/shore/chip_homebrews", s_homebrew_count) : "pulka/tabs/homebrew"_i18n, c.homebrew,
               pick(true, false, false));
    if (!c.homebrew) {
        // The order and what is filtered are said, and changed from there
        this->chip("order", "list", shelf_choice::order_text(c.order), false, [this]() { this->sort_and_filter(); });
        if (const std::string kept = filter_sheet::summary(c.filter); !kept.empty())
            this->chip("filter", "tools", kept, true, [this]() { this->sort_and_filter(); });
    }
    if (!shelf_choice::is_default(c))
        this->chip("reset", "restore", "pulka/shore/chip_reset"_i18n, false, [this]() {
            klog::info("library", "back to the usual order, nothing filtered");
            shelf_choice::reset(choice());
            this->refresh();
        });
    // After the order: the row is wider than its place, and what is applied stays in sight
    if (lacking || c.to_get) this->chip("to_get", "", aurore::getStr("pulka/shore/chip_to_get", lacking), !c.homebrew && c.to_get, pick(false, c.games_only, true));
    this->chip("more", "", "…", false, [this]() { this->open_menu(); });
}

bool ShoreLibrary::next_order()
{
    if (choice().homebrew) return false;
    const Order to = (Order)((std::to_underlying(choice().order) + 1) % shelf_choice::ORDERS);
    klog::info("library", "ZR: order {} -> {}", shelf_choice::order_word(choice().order), shelf_choice::order_word(to));
    choice().order = to;
    this->sorted_anew();
    return true;
}

bool ShoreLibrary::next_filter()
{
    shelf_choice::Library& c = choice();
    // All, the games, the homebrew, and all again
    const bool to_games = !c.homebrew && !c.games_only, to_homebrew = c.games_only;
    c.games_only = to_games;
    c.homebrew = to_homebrew;
    c.to_get = false;
    klog::info("library", "ZL: shows {}", to_games ? "the games" : to_homebrew ? "the homebrew" : "everything");
    this->refresh();
    // The focus stays on the tiles when they are there at once; on a pill, it goes to the one chosen
    this->focus_chip(c.homebrew ? "homebrew" : c.games_only ? "games" : "all");
    return true;
}

void ShoreLibrary::homebrew_listed(size_t count)
{
    if (!choice().homebrew || !count) return;
    s_homebrew_count = count;
    if (count != this->said_homebrew) this->again_chips();
}

// The facts the order or the filter needs are asked, and the games put again.
void ShoreLibrary::sorted_anew()
{
    if (needs_facts()) {   // asked for the whole Library, while they come
        std::vector<uint64_t> unknown;
        for (const Entry& e : this->all)
            if (nlib_flow::waiting(e.id)) unknown.push_back(e.id);
        nlib_flow::enrich(unknown);
    }
    this->key.clear();
    this->refresh();
}

std::vector<HomebrewPanel::Title> ShoreLibrary::homebrew_titles() const
{
    std::vector<HomebrewPanel::Title> out;
    for (const Entry& e : this->all)
        if (!title_id_is_game(e.id)) out.push_back({ e.id, e.name, e.own->icon });
    return out;
}

std::string ShoreLibrary::line_of(const Entry& e, const char** ink) const
{
    if (std::string lacking = lacks(e); !lacking.empty()) {
        *ink = "cadran/amber";
        return lacking;
    }
    const Order order = choice().order;
    if ((order == Order::MostPlayed || order == Order::RecentlyPlayed) && e.own->play_s) return installed_flow::play_text(e.own->play_s);
    if (order == Order::Largest && e.size) return library_flow::size_text(e.size);
    if (scored(order))
        if (const int score = filter_sheet::selection({}, nullptr, nullptr).score(e.id, score_of(order)); score > 0)
            return aurore::getStr("pulka/game/critics_score", score);
    // Its version; without one worth saying, the room it takes
    if (const std::string version = installed_flow::version_text(*e.own); !version.empty()) return version;
    return e.size ? library_flow::size_text(e.size) : "";
}

void ShoreLibrary::open_page(const Entry& e)
{
    klog::info("library", "A: game {:016X} opened, in a catalogue {}", e.id, e.found.data != nullptr);
    game_page::open_console(e.id, ui::guarded(this->alive, [this](const game_page::Games&) { this->refresh(); }));
}

void ShoreLibrary::search()
{
    SearchActivity::ask();
}

void ShoreLibrary::sort_and_filter()
{
    if (choice().homebrew) return this->open_menu();
    std::vector<uint64_t> ids;
    for (const Entry& e : this->all) ids.push_back(e.id);
    filter_sheet::Order order;
    for (size_t i = 0; i < shelf_choice::ORDERS; i++) order.labels.push_back(shelf_choice::order_text((Order)i));
    order.chosen = std::to_underlying(choice().order);
    const auto again = ui::guarded(this->alive, [this]() { this->sorted_anew(); });
    order.pick = [again](int i) {
        klog::info("library", "order {} -> {}", std::to_underlying(choice().order), i);
        choice().order = (Order)i;
        again();
    };
    filter_sheet::open(&choice().filter, std::move(ids), filter_sheet::States::Library, std::move(order), again);
}

void ShoreLibrary::reload()
{
    if (choice().homebrew) return this->homebrew->reload();
    installed_flow::read(ui::guarded(this->alive, [this](const std::shared_ptr<const std::vector<installed_flow::Game>>&) {
        insights::refresh();
        this->refresh();
    }));
}

void ShoreLibrary::built(const std::vector<uint64_t>& ids)
{
    if (!needs_facts()) nlib_flow::enrich(ids);
}

void ShoreLibrary::facts_came()
{
    if (this->sources_seen != nlib_flow::generation()) {
        this->sources_seen = nlib_flow::generation();
        if (!choice().homebrew) {
            this->read();
            this->present();
        }
        return;
    }
    if (choice().homebrew) return;
    // A game known only by its title id has a name, or what is kept or its order changed
    const bool named = std::ranges::any_of(this->all, [](const Entry& e) {
        return e.name == shown_kinds::unnamed_text(e.id) && insights::name_of(e.id, e.own->name) != e.name;
    });
    if (named) this->read();
    if (named || (needs_facts() && this->select() != this->shown)) this->present();
}

void ShoreLibrary::open_menu()
{
    const bool              homebrew_shown = choice().homebrew;
    std::vector<ui::Choice> choices;
    choices.emplace_back("pulka/hints/refresh"_i18n, ui::guarded(this->alive, [this]() { this->reload(); }), "refresh");
    if (!homebrew_shown)
        choices.emplace_back(as_lines() ? "pulka/installed/as_grid"_i18n : "pulka/installed/as_list"_i18n, ui::guarded(this->alive, [this]() {
            const std::string to = as_lines() ? "grid" : "list";
            klog::info("library", "view {} -> {}", config::get().library_view, to);
            config::get().library_view = to;
            ui::save_config();
            this->refresh();
        }), as_lines() ? "gamepad" : "list");
    else if (auto camp = CampActivity::choice()) choices.push_back(std::move(*camp));
    choices.emplace_back("pulka/export/button"_i18n, ui::guarded(this->alive, [this]() {
        if (choice().homebrew) export_lists::homebrew();
        else this->export_games();
    }), "download");
    safe_sheet::open(homebrew_shown ? "pulka/tabs/homebrew"_i18n : "pulka/tabs/library"_i18n, choices);
}

// The games as they are shown, every one, not only the covers built.
void ShoreLibrary::export_games() const
{
    std::vector<export_logic::Game> rows;
    for (const size_t i : this->shown) rows.push_back(export_lists::row_of(*this->all[i].own, this->all[i].name, this->all[i].state, this->all[i].found.data != nullptr));
    export_lists::choose(std::move(rows));
}
