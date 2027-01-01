// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "kit_text.hpp"
#include "tab/catalogue_tab.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <iterator>
#include <map>
#include <numeric>
#include <utility>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/view/tool_chip.hpp>

#include "action/charts_flow.hpp"
#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/library_icons.hpp"
#include "action/maintenance_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "activity/charts_activity.hpp"
#include "activity/tabs.hpp"
#include "lantern_kit/servers.hpp"
#include "tab/filter_sheet.hpp"
#include "tab/homebrew_origin.hpp"
#include "tab/shelf_choice.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_tile.hpp"

using namespace aurore::literals;

namespace
{
constexpr size_t PAGE = 40;   // covers built at a time

// What is chosen stays for this run (a tab is made again each time it opens): tab/shelf_choice.
std::string&     s_server_id = shelf_choice::catalogue().server_id;
std::string&     s_query = shelf_choice::catalogue().query;
size_t&          s_order = shelf_choice::catalogue().order;
std::string&     s_section = shelf_choice::catalogue().section;
bool&            s_homebrew = shelf_choice::catalogue().homebrew;
size_t&          s_horder = shelf_choice::catalogue().homebrew_order;
std::string&     s_open_homebrew = shelf_choice::catalogue().open_homebrew;
library::Filter& s_filter = shelf_choice::catalogue().filter;
CatalogueTab*    s_live = nullptr;   // the one on screen, when there is one

constexpr size_t SHELF_MAX = 12;   // covers a shelf, "See all" after them

void choose_section(const std::string& id)
{
    shelf_choice::catalogue().choose_section(id);
}

// What a cover says under the name: installed (an update to get, in
// amber), else its size and what the server has besides the base game.
void show_detail(GameTile* tile, const library::Title& t, const library::Catalog& catalog,
                 const library_flow::Installed& installed)
{
    const library::TitleState st = library::state_of(t, catalog, installed);
    if (st.base) {
        tile->set_detail(st.update_available ? "pulka/library/update_available"_i18n : "pulka/library/installed"_i18n);
        tile->set_detail_color(st.update_available ? "cadran/amber" : "cadran/teal");
        tile->set_badge(st.update_available ? "download" : "check", st.update_available ? "cadran/amber" : "cadran/teal");
        return;
    }
    tile->set_badge(nullptr, nullptr);
    tile->set_detail_color("cadran/text3");
    std::string text = library_flow::size_text(t.size);
    if (library::game_item(t) < 0) text = "pulka/library/no_base"_i18n;   // alone: both do not fit under a cover
    else if (t.dlcs.size() == 1) text += " · " + "pulka/library/dlc_count_one"_i18n;
    else if (!t.dlcs.empty()) text += " · " + aurore::getStr("pulka/library/dlc_count", t.dlcs.size());
    tile->set_detail(text);
}


bool inside(aurore::View* view, aurore::View* parent)
{
    for (aurore::View* v = view; v; v = v->getParent())
        if (v == parent) return true;
    return false;
}
}   // namespace

CatalogueTab::CatalogueTab()
    : TabBase("xml/tab/catalogue.xml", false), list(this), servers([this]() { this->refresh(); }, [this]() { return this->getParentActivity() && ui::on_top(this->getParentActivity()); })
{
    s_live = this;
    klog::debug("catalogue", "catalogue tab built");
    homebrew_panel = std::make_unique<HomebrewPanel>(homebrew, status);
    cadran::kit::Empty empty = cadran::kit::empty("shelf");
    empty.title->setText("pulka/library/empty_title"_i18n);
    empty.text->setText("pulka/library/empty_text"_i18n);
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setMarginTop(20);
    row->setJustifyContent(aurore::JustifyContent::CENTER);
    auto button = [row](const std::string& text, const std::function<void()>& run) {
        auto* b = new aurore::Button();
        b->setText(text);
        cadran::style_button(b);
        b->setMarginLeft(8);
        b->setMarginRight(8);
        b->registerClickAction([run](aurore::View*) {
            klog::info("catalogue", "A: empty-state button pressed");
            run();
            return true;
        });
        row->addView(b);
        cadran::kit::fit_button(b);
    };
    auto saved = ui::guarded(this->alive, [this](const std::string& saved_id) { this->servers.saved(saved_id); });
    button("pulka/library/add_server"_i18n, [saved]() { library_flow::add(saved); });
    button("pulka/library/discover"_i18n, [saved]() { library_flow::discover(saved); });
    cadran::kit::wrap(row);
    empty.box->addView(row);
    empty.box->setMarginTop(40);
    empty_box->addView(empty.box);

    // The queue's changes: the header's line, and the covers once an
    // install ended.
    this->downloads_listener = download_flow::listen(ui::guarded(this->alive, [this]() {
        klog::verbose("catalogue", "downloads changed, tab shown {}", this->shown());
        if (this->shown()) this->refresh();
    }));
    // The controls, a pill each.
    server_cell = new ToolChip("server", "");
    kind_cell = new ToolChip("gamepad", "pulka/library/kind"_i18n);
    search_cell = new ToolChip("eye", "pulka/library/search"_i18n);
    sort_cell = new ToolChip("list", "pulka/library/sort"_i18n);
    filter_cell = new ToolChip("tools", "pulka/filters/row"_i18n);
    section_cell = new ToolChip("folder", "pulka/library/section"_i18n);
    charts_cell = new ToolChip("activity", "");
    charts_cell->set_value("pulka/charts/title"_i18n);
    for (ToolChip* c : { server_cell, kind_cell, search_cell, sort_cell, filter_cell, section_cell, charts_cell }) bar->addView(c);
    cadran::kit::wrap(bar);
    server_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: {}", s_homebrew ? "where the homebrew is from" : "server menu");
        if (s_homebrew) homebrew_origin::pick(ui::guarded(this->alive, [this]() { this->refresh(); }));
        else this->servers.open_menu(this->selection.size());
        return true;
    });
    kind_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: kind picker");
        this->pick_kind();
        return true;
    });
    search_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: search");
        this->search();
        return true;
    });
    sort_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: sort picker");
        this->pick_sort();
        return true;
    });
    filter_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: filter sheet");
        this->pick_filter();
        return true;
    });
    // Facts came while a filter or an order needs them: the games again.
    this->nlib_listener = nlib_flow::listen(ui::guarded(this->alive, [this]() { this->facts_came(); }));
    this->maintenance_listener = maintenance_flow::listen(ui::guarded(this->alive, [this]() { this->refresh(); }));
    section_cell->registerClickAction([this](aurore::View*) {
        klog::info("catalogue", "A: section picker");
        if (s_homebrew) homebrew_origin::pick_category(ui::guarded(this->alive, [this]() { this->refresh(); }));
        else this->pick_section();
        return true;
    });
    charts_cell->registerClickAction([](aurore::View*) {
        klog::info("catalogue", "A: charts");
        ChartsActivity::open();
        return true;
    });
    // The charts come once insights are made.
    this->insights_listener = insights::listen(ui::guarded(this->alive, [this]() {
        if (this->shown()) this->show_charts();
    }));
    more->registerClickAction([this](aurore::View*) {
        // The focus stays on the button's place: the first new cover takes it.
        const size_t first = this->built;
        klog::info("catalogue", "A: more covers, {} of {} shown so far", this->built, this->selection.size());
        this->add_page();
        if (first < this->built && this->grid_row) {
            aurore::View* line = this->grid->getChildren()[first / (size_t)GameTile::columns()];
            aurore::Application::giveFocus(dynamic_cast<aurore::Box*>(line)->getChildren()[first % (size_t)GameTile::columns()]);
        }
        return true;
    });
    this->registerAction("pulka/library/search"_i18n, keys::SEARCH, [this](aurore::View*) {
        klog::info("catalogue", "Y: search");
        if (!this->servers.all().empty() || s_homebrew) this->search();
        return true;
    });
    this->registerAction("pulka/library/reload"_i18n, keys::REFRESH, [this](aurore::View*) {
        klog::info("catalogue", "X: reload, {}", s_homebrew ? "homebrew" : "games");
        if (s_homebrew) this->homebrew_panel->reload();
        else if (!this->servers.all().empty()) this->servers.again();
        return true;
    });
    cadran::style_button(more);
}

CatalogueTab::~CatalogueTab()
{
    klog::debug("catalogue", "catalogue tab deleted");
    if (s_live == this) s_live = nullptr;
    download_flow::unlisten(this->downloads_listener);
    nlib_flow::unlisten(this->nlib_listener);
    insights::unlisten(this->insights_listener);
    maintenance_flow::unlisten(this->maintenance_listener);
}

void CatalogueTab::browse(const library::Filter& filter)
{
    // A tab is made again when it opens: it reads these.
    klog::info("catalogue", "browse with a filter, tab already shown {}", s_live && s_live->shown());
    s_query.clear();
    choose_section("");
    s_order = 0;
    s_homebrew = false;
    s_filter = filter;
    // The Catalogue already on screen reads them again; another tab opens it anew.
    if (s_live && s_live->shown()) s_live->refresh();
    else ui::open_tab(tabs::catalogue);
}

void CatalogueTab::show_homebrew(const std::string& server_id, const std::string& id)
{
    klog::info("catalogue", "a homebrew's sheet asked, tab already shown {}", s_live && s_live->shown());
    s_server_id = server_id;
    shelf_choice::catalogue().homebrew_from = server_id;
    shelf_choice::catalogue().homebrew_category.clear();
    s_query.clear();
    s_homebrew = true;
    s_open_homebrew = id;
    if (s_live && s_live->shown()) s_live->refresh();
    else ui::open_tab(tabs::catalogue);
}

void CatalogueTab::refresh()
{
    perf::Timed timed("Catalogue refresh");   // the diagnostic report's timings
    download_flow::show_pill();
    this->servers.refresh();
    const lantern_kit::Server* one = this->servers.alone();
    const bool                 some = !this->servers.all().empty();
    klog::debug("catalogue", "refresh: {} server(s), one shown {}, {}, sort {}, query {} char(s)", this->servers.all().size(), one != nullptr,
                s_homebrew ? "homebrew" : "games", s_homebrew ? s_horder : s_order, s_query.size());
    ui::set_visible_all({ { empty_box, !some && !s_homebrew }, { server_cell, some || s_homebrew }, { search_cell, some || s_homebrew },
                          { sort_cell, some || s_homebrew }, { filter_cell, some && !s_homebrew }, { homebrew, s_homebrew } });
    this->show_charts();
    homebrew_kind::show(kind_cell, s_homebrew);   // the homebrew needs no server
    if (!some && !s_homebrew) {
        klog::debug("catalogue", "no server: empty state shown");
        ui::set_visible_all({ { section_cell, false }, { status, false }, { grid, false }, { more, false } });
        this->shown_data = nullptr;
        return;
    }
    server_cell->set_value(s_homebrew                  ? homebrew_origin::text()
                           : one                       ? one->name
                           : this->servers.by_server() ? "pulka/shore/by_server"_i18n
                                                       : "pulka/shore/every_server"_i18n);
    search_cell->set_value(!s_query.empty() ? s_query : s_homebrew ? "pulka/tabs/homebrew"_i18n : "pulka/library/search_all"_i18n);
    search_cell->set_active(!s_query.empty());
    sort_cell->set_value(s_homebrew ? shelf_choice::homebrew_order_text(s_horder) : shelf_choice::catalogue_order_text(this->servers.order()));
    const std::string filtered = filter_sheet::summary(s_filter);
    filter_cell->set_value(filtered.empty() ? "pulka/filters/none"_i18n : filtered);
    filter_cell->set_active(!filtered.empty());
    if (s_homebrew) {
        // The homebrew in place of the games: nothing of the games' view.
        ui::set_visible_all({ { section_cell, true }, { status, true }, { grid, false }, { more, false } });
        const std::string category = homebrew_origin::category_text();
        section_cell->set_value(category.empty() ? "pulka/sources/all_categories"_i18n : category);
        section_cell->set_active(!category.empty());
        this->homebrew_panel->show(homebrew_origin::shown());
        if (!s_open_homebrew.empty()) this->homebrew_panel->open(std::exchange(s_open_homebrew, ""));
        this->list.sync();
        return;
    }
    ui::set_visible_all({ { status, true }, { grid, true } });

    this->shown_data = this->servers.games();
    this->build_grid(false);
    this->show_status();
    this->list.sync();
}

void CatalogueTab::show_charts()
{
    ui::set_visible(charts_cell, !this->servers.all().empty() && !s_homebrew && !charts_flow::lists()->empty());
}

bool CatalogueTab::rows() const
{
    return this->servers.by_server() || this->servers.order() == shelf_choice::SHELVES;
}

// A filter or an order that needs the games' facts (Nlib API's, gathered
// as games show): the ones not known yet are asked meanwhile.
bool CatalogueTab::needs_facts() const
{
    const size_t order = this->servers.order();
    return filter_sheet::needs_facts(s_filter) || shelf_choice::sort_of(order) == library::Sort::Publisher || order == shelf_choice::SHELVES;
}

void CatalogueTab::show_status()
{
    if (s_homebrew) return;   // the homebrew view has its own line
    std::string       text;
    const char*       color = "cadran/text3";
    const std::string why = this->servers.why();
    const bool        reading = this->servers.reading() || library_flow::loading();
    const lantern_kit::Server*  one = this->servers.alone();
    const ShelfServers::Unread* unread = this->servers.first_unread();
    const bool                  failed = unread && !unread->maintenance;
    if (!this->shown_data) {
        text = reading ? "pulka/library/loading"_i18n : one && unread && !failed ? maintenance_flow::sentence_and_words(*one) : why;
        if (!reading && failed) color = unread->terms ? "cadran/amber" : "cadran/coral";
    } else {
        std::vector<size_t> every(this->shown_data->titles.size());
        std::iota(every.begin(), every.end(), 0);
        const size_t                shown_count = this->servers.different(this->selection), games = this->servers.different(every);
        const lantern_app::Fetched& f = this->shown_data->fetch;
        text = this->servers.alone() ? aurore::getStr(f.on_lan ? "pulka/library/count_lan" : "pulka/library/count_wan", shown_count, games)
                                     : aurore::getStr("pulka/library/count_every", shown_count, games);
        // No server shown has a game to give: why, in place of a count of none
        if (const std::string none = this->servers.no_games(); !none.empty()) text = none;
        if (f.catalog.truncated) text += "\n" + "pulka/library/truncated"_i18n;
        if (this->needs_facts()) {
            std::vector<size_t> known;
            for (const size_t i : every)
                if (const uint64_t title = this->shown_data->titles[i].id; title && nlib_flow::known(title)) known.push_back(i);
            text += "\n" + aurore::getStr("pulka/filters/known", this->servers.different(known), games);
        }
        if (this->servers.alone() && !f.catalog.motd.empty()) text += "\n" + f.catalog.motd;
        // Each on a row of its own: said there
        if (!this->servers.by_server()) {
            if (reading) text += "\n" + "pulka/library/loading"_i18n;
            if (!why.empty()) text += "\n" + why;
            if (failed) color = "cadran/amber";
        }
        // Under way, or planned
        if (const std::string now = one ? maintenance_flow::sentence_and_words(*one) : ""; !now.empty()) text = now + "\n" + text;
    }
    status->setThemeColor("textColor", color);
    ui::set_text(status, text.empty() ? " " : text);
}

void CatalogueTab::build_grid(bool force)
{
    perf::Timed timed("Catalogue grid");   // the diagnostic report's timings
    const auto* data = this->shown_data.get();
    const library::Filter& f = s_filter;
    // A row a server says what became of each
    const std::string      key = (this->servers.by_server() ? this->servers.key() : "") + this->servers.terms_server() + std::format("{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}\n{}{}{}", s_query, this->servers.order(), s_section, f.genre, f.publisher,
                                             f.language, f.series, f.studio, f.mode, f.theme, f.players, std::to_underlying(f.state), f.hide_demos);
    // Its sections: a choice only when the server has several.
    const bool sections = this->servers.sections();
    ui::set_visible(section_cell, sections);
    if (sections) {
        std::string name = "pulka/library/section_all"_i18n;
        for (const library::Section& sec : data->fetch.catalog.sections)
            if (sec.id == s_section) name = charts_flow::section_text(sec);
        section_cell->set_value(name);
        section_cell->set_active(!s_section.empty());
    }
    const auto installed = library_flow::installed();
    const auto started = std::chrono::steady_clock::now();
    if (!force && data == this->built_data && key == this->built_key) {
        // Only what is installed changed (an install ended): the covers'
        // lines again, in place (one of them has the focus).
        if (installed != this->built_installed && data) {
            klog::debug("catalogue", "installed list changed: {} cover(s) updated in place", this->tiles.size());
            this->built_installed = installed;
            for (size_t i = 0; i < this->tiles.size(); i++)
                show_detail(this->tiles[i], data->titles[this->tile_titles[i]], data->fetch.catalog, *installed);
        }
        return;
    }
    this->built_data = data;
    this->built_key = key;
    this->built_installed = installed;

    if (inside(aurore::Application::getCurrentFocus(), grid)) aurore::Application::giveFocus(search_cell);
    grid->clearViews(true);
    this->tiles.clear();
    this->tile_titles.clear();
    // The icons of the covers gone are not wanted; one already on its way
    // finds its cover gone (the generation changed) and is dropped.
    library_icons::drop_pending();
    this->generation++;
    this->grid_row = nullptr;
    this->built = 0;
    // The covers centred in the tab's room; a shelf scrolls across it all.
    grid->setPaddingLeft(this->rows() ? 0 : (GameTile::room() - (float)GameTile::columns() * GameTile::WIDTH) / 2);
    this->selection = this->select();
    this->ask_facts();
    if (this->servers.by_server()) this->add_servers();
    else if (this->rows()) this->add_genres();
    else this->add_page();
    // Nothing to show because of what a server requires: said in place, with the way to it
    if (const std::string owed = this->servers.terms_server(); !owed.empty() && !data && !this->servers.by_server())
        this->add_note(this->servers.unread(owed)->text, this->servers.terms_note(), [this, owed]() { this->servers.see_terms(owed); }, kit_text::str("terms/see"));
    this->show_status();
    klog::debug("catalogue", "grid built: {} of {} title(s) selected, {} cover(s) shown, {}, forced {}, {} ms",
                this->selection.size(), data ? data->titles.size() : 0, this->tiles.size(), this->rows() ? "shelves" : "pages", force,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
}

std::vector<size_t> CatalogueTab::select() const
{
    const auto& data = this->shown_data;
    if (!data) return {};
    return library::select_titles(data->titles, s_query, shelf_choice::sort_of(this->servers.order()), this->servers.sections() ? s_section : "",
                                  filter_sheet::selection(s_filter, data, this->built_installed));
}

void CatalogueTab::ask_facts()
{
    // The games not known yet, asked a page at a time while a filter or
    // the order needs their facts.
    const auto* data = this->shown_data.get();
    if (!data || !this->needs_facts()) return;
    std::vector<uint64_t> unknown;
    for (const library::Title& t : data->titles)
        if (t.id && nlib_flow::waiting(t.id) && unknown.size() < PAGE) unknown.push_back(t.id);
    klog::debug("catalogue", "asking Nlib facts for {} game(s) a filter or sort needs", unknown.size());
    nlib_flow::enrich(unknown);
}

void CatalogueTab::facts_came()
{
    if (this->sources_seen != nlib_flow::generation()) {
        this->sources_seen = nlib_flow::generation();
        if (this->shown() && this->shown_data) this->build_grid(true);
        return;
    }
    if (!this->shown() || !this->shown_data) return;
    if (!this->needs_facts()) return;
    // The covers built again only when what they show changed (one may
    // have the focus); the next games asked either way.
    const bool changed = this->select() != this->selection;
    klog::debug("catalogue", "facts came: selection {}", changed ? "changed, grid rebuilt" : "unchanged");
    if (changed) this->build_grid(true);
    else this->ask_facts();
    this->show_status();
}

void CatalogueTab::add_page()
{
    const auto* data = this->shown_data.get();
    const size_t end = data ? std::min(this->selection.size(), this->built + PAGE) : 0;
    const int    per_row = GameTile::columns();
    std::vector<uint64_t> shown_ids;
    for (; this->built < end; this->built++) {
        if (!this->grid_row || (int)this->grid_row->getChildren().size() >= per_row) {
            this->grid_row = new aurore::Box(aurore::Axis::ROW);
            grid->addView(this->grid_row);
        }
        const size_t index = this->selection[this->built];
        if (data->titles[index].id) shown_ids.push_back(data->titles[index].id);
        this->grid_row->addView(this->make_tile(index));
    }
    ui::set_visible(more, data && this->built < this->selection.size());
    klog::debug("catalogue", "page added: {} of {} cover(s) built, {} per row", this->built, this->selection.size(), per_row);
    // What Nlib API knows of the games just shown, gathered meanwhile (the
    // ones a filter needs are asked instead: build_grid()).
    if (!this->needs_facts()) nlib_flow::enrich(shown_ids);
}

TypeToFind::Rows CatalogueTab::find_rows()
{
    if (s_homebrew) return this->homebrew_panel->find_rows();
    Rows rows;
    if (!this->shown_data) return rows;
    // The shelves are all built, a game on each of its genres'; the pages
    // are built up to the game found.
    const bool all_built = this->rows();
    rows.count = (int)(all_built ? this->tile_titles.size() : this->selection.size());
    rows.text = [this, all_built](int i) {
        return this->shown_data->titles[all_built ? this->tile_titles[(size_t)i] : this->selection[(size_t)i]].name;
    };
    rows.view = [this](int i) -> aurore::View* {
        while ((size_t)i >= this->tiles.size() && this->built < this->selection.size() && !this->rows()) this->add_page();
        return (size_t)i < this->tiles.size() ? this->tiles[(size_t)i] : nullptr;
    };
    rows.current = focused_in(this->tiles);
    return rows;
}

GameTile* CatalogueTab::make_tile(size_t index)
{
    const auto*           data = this->shown_data.get();
    const library::Title& t = data->titles[index];
    auto*                 tile = new GameTile();
    tile->set_name(t.name);
    show_detail(tile, t, data->fetch.catalog, *this->built_installed);
    tile->registerClickAction([this, index](aurore::View*) {
        this->open_title(index);
        return true;
    });
    this->tiles.push_back(tile);
    this->tile_titles.push_back(index);
    const size_t at = this->tiles.size() - 1;
    const int    gen = this->generation;
    auto shown = [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& p) {
        const ui::Alive held = weak.lock();
        if (p && held && *held && gen == this->generation && at < this->tiles.size())
            this->tiles[at]->set_icon(p->rgba.data(), p->width, p->height);
    };
    // The server's icon, else the title database's, else Nlib API's.
    library_icons::local(t.id, shown, GameTile::COVER_PX, GameTile::COVER_PX);
    return tile;
}

void CatalogueTab::add_genres()
{
    ui::set_visible(more, false);
    const auto* data = this->shown_data.get();
    if (!data) return;
    // The games of each genre (a game on each of its genres' shelves), the
    // fullest shelf first; the games not known yet on the last one.
    std::map<std::string, std::vector<size_t>> by_genre;
    std::vector<size_t>                        unknown;
    for (size_t index : this->selection) {
        const library::Facts facts = nlib_flow::facts(data->titles[index].id);
        if (facts.categories.empty()) unknown.push_back(index);
        for (const std::string& g : facts.categories) by_genre[g].push_back(index);
    }
    std::vector<std::pair<std::string, std::vector<size_t>>> shelves(by_genre.begin(), by_genre.end());
    klog::debug("catalogue", "{} genre shelf(ves), {} game(s) of no known genre", by_genre.size(), unknown.size());
    std::stable_sort(shelves.begin(), shelves.end(), [](const auto& a, const auto& b) {
        // "Other" with the games not known, at the end.
        if ((a.first == "Other") != (b.first == "Other")) return b.first == "Other";
        return a.second.size() > b.second.size();
    });
    for (const auto& [genre, games] : shelves)
        this->add_shelf(nlib_flow::genre_name(genre), std::to_string(games.size()), false, games, [this, g = genre]() {
            klog::info("catalogue", "A: whole genre \"{}\" opened", g);
            s_filter.genre = g;
            s_order = 0;
            this->refresh();
        });
    if (!unknown.empty()) this->add_shelf("pulka/library/shelf_unknown"_i18n, std::to_string(unknown.size()), true, unknown, nullptr);
}

void CatalogueTab::add_servers()
{
    ui::set_visible(more, false);
    std::map<std::string, std::vector<size_t>> by_server;
    for (const size_t index : this->selection) by_server[library_flow::server_of(*this->shown_data, index).server.id].push_back(index);
    const auto about = [this](const lantern_kit::Server& s, size_t games) {
        const ShelfServers::Unread* unread = this->servers.unread(s.id);
        return unread && !unread->kept.empty() ? library_flow::games_count(games) + " · " + unread->text : library_flow::games_text(*library_flow::loaded(s.id), games);
    };
    // One with no game that passes the filters has no shelf; one that did not answer says so
    for (const lantern_kit::Server& s : this->servers.all())
        if (const auto of = by_server.find(s.id); of != by_server.end())
            this->add_shelf(s.name, about(s, of->second.size()), false, of->second,
                            [this, id = s.id]() { this->servers.look_at(id); });
        else if (const ShelfServers::Unread* unread = this->servers.unread(s.id))
            this->add_note(s.name, unread->line(), [this, id = s.id, terms = unread->terms]() { terms ? this->servers.see_terms(id) : this->servers.again(id); },
                           unread->terms ? kit_text::str("terms/see") : "pulka/downloads/retry"_i18n);
        else if (!library_flow::loaded(s.id)) this->add_note(s.name, "pulka/library/loading"_i18n, nullptr);
}

// Its name in the display face, how many games in a soft chip.
aurore::Box* CatalogueTab::add_header(const std::string& name, const std::string& about, bool quiet)
{
    auto* header = new aurore::Box(aurore::Axis::ROW);
    header->setAlignItems(aurore::AlignItems::CENTER);
    header->setMarginTop(this->grid->getChildren().empty() ? 12 : 28);
    header->setMarginBottom(4);
    aurore::Label* title = cadran::kit::display(name, 24, quiet ? "cadran/text2" : "cadran/text");
    title->setShrink(1);
    header->addView(title);
    grid->addView(header);
    if (about.empty()) return header;
    auto* count = new aurore::Box(aurore::Axis::ROW);
    count->setHeight(26);
    count->setAlignItems(aurore::AlignItems::CENTER);
    count->setPaddingLeft(10);
    count->setPaddingRight(10);
    count->setCornerRadius(13);
    count->setMarginLeft(12);
    count->setShrink(0);
    count->setThemeColor("backgroundColor", quiet ? "cadran/surf2" : "cadran/teal_soft");
    count->addView(cadran::kit::label(about, 15, quiet ? "cadran/text2" : "cadran/teal"));
    header->addView(count);
    return header;
}

void CatalogueTab::open_all(std::function<void()> change)
{
    // The grid built again once this click is over (it frees what was pressed)
    aurore::sync(ui::guarded(this->alive, std::move(change)));
}

void CatalogueTab::add_note(const std::string& name, const std::string& note, std::function<void()> again, const std::string& action)
{
    this->add_header(name, "", false);
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setAlignItems(aurore::AlignItems::CENTER);
    row->setMarginTop(8);
    aurore::Label* label = cadran::kit::label(note, 17, again ? "cadran/amber" : "cadran/text2");
    label->setSingleLine(false);
    label->setShrink(1);
    row->addView(label);
    if (again) {
        auto* button = new aurore::Button();
        button->setText(action);
        cadran::style_button(button);
        button->setMarginLeft(20);
        button->registerClickAction([this, again](aurore::View*) {
            this->open_all(again);
            return true;
        });
        row->addView(button);
        cadran::kit::fit_button(button);
    }
    grid->addView(row);
}

void CatalogueTab::add_shelf(const std::string& name, const std::string& about, bool quiet, const std::vector<size_t>& games, std::function<void()> all)
{
    this->add_header(name, about, quiet);
    auto* frame = new aurore::HScrollingFrame();
    frame->setScrollingBehavior(aurore::ScrollingBehavior::CENTERED);   // a cover a press
    // Its first cover starts under the name, the tile's own margin left of it.
    frame->setMarginLeft(-GameTile::COVER_LEFT);
    frame->setWidth(GameTile::room() + GameTile::COVER_LEFT);
    frame->setHeight(GameTile::HEIGHT);
    auto* row = new aurore::Box(aurore::Axis::ROW);
    frame->addView(row);
    grid->addView(frame);
    std::vector<uint64_t> ids;
    for (size_t i = 0; i < games.size() && i < SHELF_MAX; i++) {
        row->addView(this->make_tile(games[i]));
        if (const uint64_t title = this->shown_data->titles[games[i]].id) ids.push_back(title);
    }
    if (!this->needs_facts()) nlib_flow::enrich(ids);
    if (games.size() <= SHELF_MAX || !all) return;
    // The whole of it
    auto* rest = new GameTile();
    rest->set_name("pulka/library/shelf_all"_i18n);
    rest->set_detail(library_flow::games_count(games.size()));
    rest->set_detail_color("cadran/teal");
    rest->registerClickAction([this, all = std::move(all)](aurore::View*) {
        this->open_all(all);
        return true;
    });
    row->addView(rest);
}

void CatalogueTab::open_title(size_t index)
{
    klog::info("catalogue", "A: title {} opened", index);
    const auto [data, at] = library_flow::own_place(this->shown_data, index);
    game_page::open(data, at);
}

void CatalogueTab::pick_sort()
{
    if (s_homebrew) return homebrew_origin::pick_order(ui::guarded(this->alive, [this]() { this->refresh(); }));
    std::vector<std::string> labels;
    const size_t orders = this->servers.sections() && !s_section.empty() ? shelf_choice::CATALOGUE_ORDERS
                          : this->servers.by_server()                    ? shelf_choice::SHELVES
                                                                         : shelf_choice::IN_SECTION;
    for (size_t i = 0; i < orders; i++) labels.push_back(shelf_choice::catalogue_order_text(i));
    ui::pick("pulka/library/sort"_i18n, labels, (int)std::min(this->servers.order(), orders - 1), ui::guarded(this->alive, [this](int i) {
                 klog::info("catalogue", "sort order {} -> {}", s_order, i);
                 s_order = (size_t)i;
                 this->refresh();
             }));
}

void CatalogueTab::pick_filter()
{
    const auto data = this->shown_data;
    std::vector<uint64_t> games;
    if (data)
        for (const library::Title& t : data->titles)
            if (t.id) games.push_back(t.id);
    // A row a server: one that two have is there twice
    std::ranges::sort(games);
    games.erase(std::ranges::unique(games).begin(), games.end());
    klog::debug("catalogue", "filter sheet over {} game(s)", games.size());
    filter_sheet::open(&s_filter, std::move(games), filter_sheet::States::Catalogue, {},
                       ui::guarded(this->alive, [this]() { this->refresh(); }));
}

void CatalogueTab::pick_section()
{
    const auto data = this->shown_data;
    if (!data) {
        klog::debug("catalogue", "section picker: no catalogue loaded");
        return;
    }
    std::vector<std::string> labels = { "pulka/library/section_all"_i18n };
    std::vector<std::string> ids = { "" };
    int                      selected = 0;
    for (const library::Section& sec : data->fetch.catalog.sections) {
        if (sec.id == s_section) selected = (int)ids.size();
        labels.push_back(charts_flow::section_text(sec));
        ids.push_back(sec.id);
    }
    ui::pick("pulka/library/section"_i18n, labels, selected, ui::guarded(this->alive, [this, ids](int i) {
                 klog::info("catalogue", "section {} chosen", i);
                 choose_section(ids[(size_t)i]);
                 this->refresh();
             }));
}

void CatalogueTab::pick_kind()
{
    homebrew_kind::pick(s_homebrew, ui::guarded(this->alive, [this](bool on) {
                            klog::info("catalogue", "kind chosen: {}", on ? "homebrew" : "games");
                            s_homebrew = on;
                            this->refresh();
                        }));
}

void CatalogueTab::search()
{
    ui::prompt_text("pulka/library/search"_i18n, s_query, 64, ui::guarded(this->alive, [this](const std::string& q) {
                        klog::info("catalogue", "search set: {} char(s)", q.size());
                        s_query = q;
                        this->refresh();
                    }));
}

aurore::View* CatalogueTab::create()
{
    return new CatalogueTab();
}
