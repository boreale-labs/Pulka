// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_catalogue.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <utility>

#include <aurore/cadran/ui/guarded.hpp>

#include "action/charts_flow.hpp"
#include "action/game_page.hpp"
#include "action/library_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/safe_sheet.hpp"
#include "activity/camp_activity.hpp"
#include "activity/charts_activity.hpp"
#include "activity/homebrew_sources.hpp"
#include "activity/maintenance_sheet.hpp"
#include "activity/without_server_screen.hpp"
#include "kit_text.hpp"
#include "library/titles.hpp"
#include "tab/filter_sheet.hpp"
#include "tab/homebrew_origin.hpp"
#include "tab/shelf_choice.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/maintenance_text.hpp"

using namespace aurore::literals;

namespace
{
constexpr size_t SHELF_MAX = 12;   // covers a shelf, "See all" after them
constexpr size_t FACTS = 40;       // games whose facts are asked at a time

LastGame s_game;   // the one last under the focus

shelf_choice::Catalogue& choice()
{
    return shelf_choice::catalogue();
}

using State = library::Filter::State;

std::string filter_key(const library::Filter& f)
{
    return std::format("{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}", f.genre, f.publisher, f.language, f.series, f.studio, f.mode, f.theme, f.players,
                       std::to_underlying(f.state), f.hide_demos);
}
}   // namespace

ShoreCatalogue::ShoreCatalogue(shore_parts::Home, horizon_scene::Canvas& laid, horizon_scene::Scene&) : ShoreShelf(laid, s_game), servers([this]() { this->refresh(); }, [&laid]() { return laid.getParentActivity() && ui::on_top(laid.getParentActivity()); })
{
    this->set_keys("pulka/library/search"_i18n);
    this->nlib_listener = nlib_flow::listen(ui::guarded(this->alive, [this]() { this->facts_came(); }));
    this->maintenance_listener = maintenance_flow::listen(ui::guarded(this->alive, [this]() { this->refresh(); }));
    this->refresh();
}

ShoreCatalogue::~ShoreCatalogue()
{
    nlib_flow::unlisten(this->nlib_listener);
    maintenance_flow::unlisten(this->maintenance_listener);
}

// ---- Read

void ShoreCatalogue::refresh()
{
    this->servers.refresh();
    std::string now = this->state_key();
    if (now == this->key && installed_flow::games() == this->games) return;
    this->key = std::move(now);
    this->read();
    this->present();
}

std::string ShoreCatalogue::state_key() const
{
    const shelf_choice::Catalogue& c = choice();
    return std::format("{} {} {} {} {} {}|{}\n{}\n{}\n{}|", c.homebrew, c.homebrew_order, c.homebrew_from, c.homebrew_category, c.order,
                       (const void*)library_flow::installed().get(), c.query, c.section, c.open_homebrew, filter_key(c.filter)) + this->servers.key();
}

bool ShoreCatalogue::needs_facts() const
{
    return filter_sheet::needs_facts(choice().filter) || this->servers.order() == shelf_choice::SHELVES ||
           shelf_choice::sort_of(this->servers.order()) == library::Sort::Publisher;
}

std::vector<uint64_t> ShoreCatalogue::ids() const
{
    std::vector<uint64_t> out;
    out.reserve(this->all.size());
    for (const Entry& e : this->all)
        if (e.id) out.push_back(e.id);
    // A row a server: one that two have is there twice
    if (this->servers.by_server()) {
        std::ranges::sort(out);
        const auto twice = std::ranges::unique(out);
        out.erase(twice.begin(), twice.end());
    }
    return out;
}

void ShoreCatalogue::read()
{
    perf::Timed timed("Games list");   // the diagnostic report's timings
    this->read_console();
    this->all.clear();
    this->titles.clear();
    const auto installed = library_flow::installed();
    if (const auto& l = this->servers.games())
        for (size_t i = 0; i < l->titles.size(); i++) {
            const library::Title& t = l->titles[i];
            Entry e;
            e.id = t.id;
            e.found = { l, i };
            e.own = this->own_of(t.id);
            e.state = library::state_of(t, l->fetch.catalog, *installed);
            e.name = t.name;
            e.size = t.size;
            this->all.push_back(std::move(e));
            this->titles.push_back(t);
        }
    klog::debug("catalogue", "shore: {} game(s) of {} catalogue(s)", this->all.size(), this->servers.read());
}

std::vector<size_t> ShoreCatalogue::select() const
{
    const shelf_choice::Catalogue& c = choice();
    library::Selection             by = filter_sheet::selection(c.filter, nullptr, library_flow::installed());
    by.state = [this](const library::Title& t) { return this->all[(size_t)(&t - this->titles.data())].state; };
    return library::select_titles(this->titles, c.query, shelf_choice::sort_of(this->servers.order()), this->servers.sections() ? c.section : "", by);
}

// ---- Shown

void ShoreCatalogue::present()
{
    shelf_choice::Catalogue& c = choice();
    if (c.homebrew) {
        this->show_homebrew(homebrew_origin::shown());
        if (!c.open_homebrew.empty()) this->homebrew->open(std::exchange(c.open_homebrew, ""));
        return;
    }
    std::vector<size_t> kept = this->select();
    if (this->needs_facts()) {
        std::vector<uint64_t> unknown;
        for (const uint64_t id : this->ids())
            if (nlib_flow::waiting(id) && unknown.size() < FACTS) unknown.push_back(id);
        nlib_flow::enrich(unknown);
    }
    if (this->servers.order() == shelf_choice::SHELVES && !kept.empty()) return this->show_genres(kept);
    if (this->servers.by_server() && !kept.empty()) return this->show_servers(kept);

    Why              reason{ "pulka/shore/none_kept"_i18n, "" };
    std::vector<Way> offered;
    if (this->servers.all().empty()) {
        reason = { "pulka/library/empty_title"_i18n, "pulka/library/empty_text"_i18n };
        const auto saved = ui::guarded(this->alive, [this](const std::string& id) { this->servers.saved(id); });
        offered.push_back({ "add_server", "server", "pulka/library/add_server"_i18n, [saved]() { library_flow::add(saved); } });
        offered.push_back({ "discover", "search", "pulka/library/discover"_i18n, [saved]() { library_flow::discover(saved); } });
    } else if (const std::string none = this->servers.no_games(); !none.empty()) {
        reason = { none, "" };
    } else if (this->all.empty()) {
        if (this->servers.reading() || library_flow::loading()) reason.title = "pulka/library/loading"_i18n;
        else if (const ShelfServers::Unread* unread = this->servers.first_unread()) {
            reason = { unread->line(), unread->silent ? "pulka/library/why_no_answer_help"_i18n : "" };
            // Never read yet, and nothing failed: its operator's words
            if (const auto closed = this->servers.closed(); unread->maintenance && !closed.empty())
                reason.text = maintenance_text::quote(maintenance_flow::said(closed.front()).value_or(maintenance::Said{}));
            // What it requires, when that is what keeps its games away
            if (unread->terms) reason.text = this->servers.terms_note();
            if (unread->terms)
                offered.push_back({ "terms", "eye", kit_text::str("terms/see"), ui::guarded(this->alive, [this, id = this->servers.terms_server()]() {
                                       this->servers.see_terms(id);
                                   }) });
            else offered.push_back({ "again", "refresh", "pulka/downloads/retry"_i18n, ui::guarded(this->alive, [this]() { this->reload(); }) });
        }
    } else {
        offered.push_back({ "clear", "restore", "pulka/filters/clear"_i18n, ui::guarded(this->alive, [this]() {
            klog::info("catalogue", "shore: filters cleared");
            choice().filter = {};
            choice().query.clear();
            choice().choose_section("");
            this->refresh();
        }) });
    }
    this->show(std::move(kept), false, reason, std::move(offered));
}

void ShoreCatalogue::show_genres(const std::vector<size_t>& kept)
{
    // The games of each genre, on each of its genres' shelves, the fullest first; "Other", then those not known yet, last
    std::map<std::string, std::vector<size_t>> by_genre;
    std::vector<size_t>                        unknown;
    for (const size_t i : kept) {
        const library::Facts facts = nlib_flow::facts(this->all[i].id);
        if (facts.categories.empty()) unknown.push_back(i);
        for (const std::string& genre : facts.categories) by_genre[genre].push_back(i);
    }
    std::vector<std::pair<std::string, std::vector<size_t>>> sorted(by_genre.begin(), by_genre.end());
    std::ranges::stable_sort(sorted, [](const auto& a, const auto& b) {
        if ((a.first == "Other") != (b.first == "Other")) return b.first == "Other";
        return a.second.size() > b.second.size();
    });
    if (!unknown.empty()) sorted.emplace_back("", std::move(unknown));
    std::vector<Shelf> shelves;
    for (auto& [genre, of] : sorted) {
        Shelf shelf;
        shelf.name = genre.empty() ? "pulka/library/shelf_unknown"_i18n : nlib_flow::genre_name(genre);
        shelf.about = std::to_string(of.size());
        if (of.size() > SHELF_MAX) {
            of.resize(SHELF_MAX);
            if (!genre.empty())
                shelf.see_all = ui::guarded(this->alive, [this, genre]() {
                    klog::info("catalogue", "A: whole genre \"{}\" opened", genre);
                    choice().filter.genre = genre;
                    choice().order = 0;
                    this->refresh();
                });
        }
        shelf.games = std::move(of);
        shelves.push_back(std::move(shelf));
    }
    this->ShoreShelf::show(std::move(shelves));
    this->shown = kept;
}

void ShoreCatalogue::show_servers(const std::vector<size_t>& kept)
{
    // Each server's games on a row, the servers' order; one with none that passes the filters has no row, one that did not answer says so
    std::map<std::string, std::vector<size_t>> by_server;
    for (const size_t i : kept) by_server[library_flow::server_of(*this->all[i].found.data, this->all[i].found.index).server.id].push_back(i);
    std::vector<Shelf> shelves;
    for (const lantern_kit::Server& s : this->servers.all()) {
        Shelf shelf;
        shelf.name = s.name;
        if (const auto of = by_server.find(s.id); of != by_server.end()) {
            shelf.games = std::move(of->second);
            shelf.about = library_flow::games_text(*library_flow::loaded(s.id), shelf.games.size());
            if (maintenance_flow::closed(s)) shelf.about = library_flow::games_count(shelf.games.size()) + " · " + maintenance_flow::sentence(s);
            else if (const ShelfServers::Unread* unread = this->servers.unread(s.id); unread && !unread->kept.empty())
                shelf.about = library_flow::games_count(shelf.games.size()) + " · " + unread->text;
            if (shelf.games.size() > SHELF_MAX) {
                shelf.games.resize(SHELF_MAX);
                shelf.see_all = ui::guarded(this->alive, [this, id = s.id]() { this->servers.look_at(id); });
            }
        } else if (const ShelfServers::Unread* unread = this->servers.unread(s.id)) {
            shelf.note = unread->line();
            shelf.failed = !unread->maintenance;
            shelf.again = ui::guarded(this->alive, [this, id = s.id]() { this->servers.again(id); });
        } else if (!library_flow::loaded(s.id)) shelf.note = "pulka/library/loading"_i18n;
        else continue;
        shelves.push_back(std::move(shelf));
    }
    this->ShoreShelf::show(std::move(shelves));
    this->shown = kept;
}

void ShoreCatalogue::make_chips()
{
    shelf_choice::Catalogue& c = choice();
    const bool               missing = c.filter.state == State::Missing;
    const auto pick = [this](bool others, State state) {
        return [this, others, state]() {
            choice().homebrew = others;
            choice().filter.state = state;
            this->refresh();
        };
    };
    const auto again = ui::guarded(this->alive, [this]() { this->refresh(); });
    if (c.homebrew) {
        this->chip("from", homebrew_origin::one_chosen() ? "globe" : "home", homebrew_origin::text(), false, [again]() { homebrew_origin::pick(again); });
        if (!c.query.empty()) this->chip("query", "search", c.query, true, [this]() { this->search(); });
        std::string category = homebrew_origin::category_text();
        // Bivouac's "Games" beside the pill of the servers' games: say which is the category
        if (category == "pulka/library/kind_games"_i18n) category = "pulka/sources/category_of"_i18n + " · " + category;
        this->chip("category", "tag", category.empty() ? "pulka/sources/category_of"_i18n : category, !category.empty(), [again]() { homebrew_origin::pick_category(again); });
        this->chip("all", "", "pulka/library/kind_games"_i18n, false, pick(false, State::Any));
        this->chip("homebrew", "", "pulka/tabs/homebrew"_i18n, true, pick(true, c.filter.state));
        return this->chip("more", "", "…", false, [this]() { this->open_menu(); });
    }
    if (this->servers.all().empty()) {
        // No server: the games say how to add one, the homebrew needs none
        this->chip("all", "", "pulka/library/kind_games"_i18n, true, pick(false, State::Any));
        return this->chip("homebrew", "", "pulka/tabs/homebrew"_i18n, false, pick(true, State::Any));
    }
    // One that did not answer is not missed in silence: the menu says which, and why
    const lantern_kit::Server* one = this->servers.alone();
    const ShelfServers::Unread* unread = this->servers.first_unread();
    const bool                 silent = this->servers.read() && unread && !unread->maintenance;
    if (const std::string owed = this->servers.terms_server(); !owed.empty() && this->servers.read())
        this->chip("terms", "eye", kit_text::str("terms/see"), false, ui::guarded(this->alive, [this, owed]() { this->servers.see_terms(owed); }));
    this->chip("server", silent ? "alert" : "server",
               one ? one->name : this->servers.by_server() ? "pulka/shore/by_server"_i18n : "pulka/shore/every_server"_i18n, false,
               [this]() { this->servers.open_menu(this->select().size()); });
    // In maintenance: what is shown is as it was last read. Until when, what it says of it and "Try again" from there
    if (const auto closed = this->servers.closed(); !closed.empty()) {
        const std::string said = maintenance_flow::sentence(closed.front()), now = kit_text::str("maintenance/now");
        this->chip("maintenance", "tools", one && !said.empty() ? said : closed.size() > 1 ? now + " · " + std::to_string(closed.size()) : closed.front().name + " · " + now, false,
                   [closed]() { maintenance_sheet::open(closed); });
    }
    // Silent, its games as last read, had from its mirrors: until when, and "Try again" from there
    if (const auto away = this->servers.away(); !away.empty())
        this->chip("away", "alert", away.size() > 1 ? "pulka/without/short"_i18n + " · " + std::to_string(away.size()) : (one ? "" : away.front().name + " · ") + "pulka/without/short"_i18n, false,
                   ui::guarded(this->alive, [this, server = away.front()]() {
                       without_server_screen::open(server, ui::guarded(this->alive, [this, id = server.id]() { this->servers.again(id); }));
                   }));
    // What is chosen is said first, and changed from there
    if (!c.query.empty()) this->chip("query", "search", c.query, true, [this]() { this->search(); });
    if (this->servers.sections() && !c.section.empty())
        for (const library::Section& section : this->servers.games()->fetch.catalog.sections)
            if (section.id == c.section) this->chip("section", "folder", charts_flow::section_text(section), true, [this]() { this->pick_section(); });
    library::Filter finer = c.filter;
    if (missing) finer.state = State::Any;
    if (const std::string by = filter_sheet::summary(finer); !by.empty())
        this->chip("filter", "tools", by, true, [this]() { this->sort_and_filter(); });
    std::vector<size_t> every, absent;
    for (size_t i = 0; i < this->all.size(); i++) {
        every.push_back(i);
        if (!this->all[i].state.base) absent.push_back(i);
    }
    const size_t count = this->servers.different(every), missed = this->servers.different(absent);
    // Nothing read: no count to give
    if (!this->all.empty()) this->chip("all", "", aurore::getStr("pulka/shore/chip_all", count), !missing, pick(false, State::Any));
    if (missed || missing) this->chip("missing", "", aurore::getStr("pulka/shore/chip_missing", missed), missing, pick(false, State::Missing));
    this->chip("homebrew", "", "pulka/tabs/homebrew"_i18n, false, pick(true, c.filter.state));
    this->chip("more", "", "…", false, [this]() { this->open_menu(); });
}

std::string ShoreCatalogue::line_of(const Entry& e, const char** ink) const
{
    if (std::string lacking = lacks(e); !lacking.empty()) {
        *ink = "cadran/amber";
        return lacking;
    }
    if (e.state.base) {
        *ink = "cadran/teal";
        return "pulka/library/installed"_i18n;
    }
    const library::Title& t = e.found.title();
    if (library::game_item(t) < 0) return "pulka/library/no_base"_i18n;
    std::string text = e.size ? library_flow::size_text(e.size) : "";
    if (!t.dlcs.empty())
        text += (text.empty() ? "" : " · ") + (t.dlcs.size() == 1 ? "pulka/library/dlc_count_one"_i18n : aurore::getStr("pulka/library/dlc_count", t.dlcs.size()));
    return text;
}

void ShoreCatalogue::open_page(const Entry& e)
{
    klog::info("catalogue", "A: page of {:016X}", e.id);
    // The console's page says it all too, from every server
    if (e.own && insights::found_of(e.id).data == e.found.data) game_page::open_console(e.id);
    else {
        // A row a server: this one's page
        const auto [data, index] = library_flow::own_place(e.found.data, e.found.index);
        game_page::open(data, index);
    }
}

// ---- Chosen

void ShoreCatalogue::search()
{
    if (this->servers.all().empty() && !choice().homebrew) return;
    ui::prompt_text("pulka/library/search"_i18n, choice().query, 64, ui::guarded(this->alive, [this](const std::string& query) {
        klog::info("catalogue", "search set: {} char(s)", query.size());
        choice().query = query;
        this->refresh();
    }));
}

void ShoreCatalogue::sort_and_filter()
{
    shelf_choice::Catalogue& c = choice();
    if (c.homebrew) return homebrew_origin::pick_order(ui::guarded(this->alive, [this]() { this->refresh(); }));
    if (this->servers.all().empty()) return;
    filter_sheet::Order order;
    const size_t        orders = this->servers.sections() && !c.section.empty() ? shelf_choice::CATALOGUE_ORDERS
                                 : this->servers.by_server()                    ? shelf_choice::SHELVES
                                                                                : shelf_choice::IN_SECTION;
    for (size_t i = 0; i < orders; i++) order.labels.push_back(shelf_choice::catalogue_order_text(i));
    order.chosen = (int)std::min(this->servers.order(), orders - 1);
    const auto changed = ui::guarded(this->alive, [this]() { this->refresh(); });
    order.pick = [changed](int i) {
        klog::info("catalogue", "order {} -> {}", choice().order, i);
        choice().order = (size_t)i;
        changed();
    };
    filter_sheet::open(&c.filter, this->ids(), filter_sheet::States::Catalogue, std::move(order), changed);
}

void ShoreCatalogue::pick_section()
{
    std::vector<std::string> labels = { "pulka/library/section_all"_i18n }, ids = { "" };
    int                      selected = 0;
    for (const library::Section& section : this->servers.games()->fetch.catalog.sections) {
        if (section.id == choice().section) selected = (int)ids.size();
        labels.push_back(charts_flow::section_text(section));
        ids.push_back(section.id);
    }
    ui::pick("pulka/library/section"_i18n, labels, selected, ui::guarded(this->alive, [this, ids](int i) {
        klog::info("catalogue", "section {} chosen", i);
        choice().choose_section(ids[(size_t)i]);
        this->refresh();
    }));
}

void ShoreCatalogue::open_menu()
{
    std::vector<ui::Choice> choices;
    if (!choice().homebrew && this->servers.sections())
        choices.emplace_back("pulka/library/section"_i18n, ui::guarded(this->alive, [this]() { this->pick_section(); }), "folder");
    if (choice().homebrew) {
        choices.emplace_back("pulka/library/sort"_i18n, ui::guarded(this->alive, [this]() { this->sort_and_filter(); }), "list",
                             shelf_choice::homebrew_order_text(choice().homebrew_order));
        if (auto camp = CampActivity::choice()) choices.push_back(std::move(*camp));
        choices.emplace_back("pulka/sources/title"_i18n, []() { homebrew_sources::open(); }, "globe");
    }
    if (!choice().homebrew && !charts_flow::lists()->empty())
        choices.emplace_back("pulka/charts/title"_i18n, []() {
            klog::info("catalogue", "A: charts");
            ChartsActivity::open();
        }, "activity");
    choices.emplace_back("pulka/library/reload"_i18n, ui::guarded(this->alive, [this]() { this->reload(); }), "refresh");
    safe_sheet::open(choice().homebrew ? "pulka/tabs/homebrew"_i18n : "pulka/tabs/catalogue"_i18n, choices);
}

void ShoreCatalogue::reload()
{
    klog::info("catalogue", "reload, {}", choice().homebrew ? "homebrew" : "games");
    if (choice().homebrew) return this->homebrew->reload();
    this->servers.again();
}

void ShoreCatalogue::built(const std::vector<uint64_t>& ids)
{
    if (!this->needs_facts()) nlib_flow::enrich(ids);
}

void ShoreCatalogue::facts_came()
{
    if (this->sources_seen != nlib_flow::generation()) {
        this->sources_seen = nlib_flow::generation();
        if (!choice().homebrew && !this->all.empty()) this->present();
        return;
    }
    // Made again only when what it shows changed: a cover may have the focus
    if (choice().homebrew || !this->needs_facts() || this->all.empty()) return;
    if (this->servers.order() == shelf_choice::SHELVES || this->select() != this->shown) this->present();
}
