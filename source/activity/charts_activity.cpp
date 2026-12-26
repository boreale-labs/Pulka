// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "activity/charts_activity.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <set>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/view/tool_chip.hpp>

#include "action/game_page.hpp"
#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "action/nlib_flow.hpp"
#include "tab/filter_sheet.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/chart_line.hpp"
#include "view/game_tile.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;

namespace
{
constexpr size_t COLUMNS = 5;           // covers a line, beside the column
constexpr size_t PAGE = 4 * COLUMNS;    // covers built at a time

// The filters stay for this run, as the Catalogue's do.
library::Filter s_filter;

bool inside(aurore::View* view, aurore::View* parent)
{
    for (aurore::View* v = view; v; v = v->getParent())
        if (v == parent) return true;
    return false;
}

// The one Home shows, else a server's line that says why there is none.
const charts_flow::List* first_of(const std::vector<charts_flow::List>& lists)
{
    const charts_flow::List* shown = charts_flow::shown(lists);
    return shown || lists.empty() ? shown : &lists.front();
}

library::TitleState state_of(const insights::Pick& p)
{
    return library::state_of(p.title(), p.data->fetch.catalog, *library_flow::installed());
}
}   // namespace

ChartsActivity::~ChartsActivity()
{
    klog::debug("charts", "charts screen closed");
    *this->alive = false;
    insights::unlisten(this->listener);
}

void ChartsActivity::open()
{
    klog::info("charts", "charts screen opened");
    aurore::Application::pushActivity(new ChartsActivity());
}

void ChartsActivity::onContentAvailable()
{
    root->setPadding(0, 72, 0, 72);
    filter_chip = new ToolChip("tools", "pulka/filters/row"_i18n);
    filter_chip->setMargins(0, 8, 6, 16);
    filter_chip->registerClickAction([this](aurore::View*) {
        klog::info("charts", "A: filter sheet");
        this->pick_filter();
        return true;
    });
    head->addView(filter_chip);
    cadran::style_button(more);
    more->registerClickAction([this](aurore::View*) {
        const size_t first = this->tiles.size();
        klog::info("charts", "A: more covers, {} of {} shown so far", first, this->places.size());
        this->add_page();
        if (first < this->tiles.size()) aurore::Application::giveFocus(this->tiles[first]);
        return true;
    });
    this->getContentView()->registerAction("pulka/filters/row"_i18n, keys::SORT_FILTER, [this](aurore::View*) {
        klog::info("charts", "Y: filter sheet");
        this->pick_filter();
        return true;
    });

    this->lists = charts_flow::lists();
    if (const charts_flow::List* first = first_of(*this->lists)) this->selected = first->id();
    this->refresh();
    for (const auto& [id, view] : this->lines)
        if (id == this->selected) aurore::Application::giveFocus(view);
    // Under a page or the filters, once back (onResume): the cover the focus goes back to would be gone.
    this->listener = insights::listen(ui::guarded(this->alive, [this]() {
        if (ui::on_top(this)) this->refresh();
        else klog::debug("charts", "insights changed under another screen: read once back");
    }));
}

void ChartsActivity::onResume()
{
    // Once the focus is back.
    aurore::sync(ui::guarded(this->alive, [this]() {
        if (ui::on_top(this)) this->refresh();
    }));
}

const charts_flow::List* ChartsActivity::list() const
{
    return charts_flow::find(*this->lists, this->selected);
}

void ChartsActivity::refresh()
{
    this->lists = charts_flow::lists();
    if (!this->list()) {
        const charts_flow::List* other = first_of(*this->lists);
        klog::debug("charts", "the chart shown is not there any more: {}", other ? "another one" : "none left");
        this->selected = other ? other->id() : "";
    }
    this->build_nav();
    this->build_grid();
}

void ChartsActivity::build_nav()
{
    std::string key;
    for (const charts_flow::List& l : *this->lists) key += l.id() + "\n" + l.server + "\n";
    if (key == this->nav_key && !this->lines.empty()) return;
    this->nav_key = key;
    klog::debug("charts", "column built: {} chart(s)", this->lists->size());
    const bool had_focus = inside(aurore::Application::getCurrentFocus(), nav);
    if (had_focus) aurore::Application::giveFocus(filter_chip);
    nav->clearViews(true);
    this->lines.clear();
    std::string source;
    for (const charts_flow::List& l : *this->lists) {
        if (l.source != source) {
            source = l.source;
            aurore::Label* group = kit::label(charts_flow::source_text(l), kit::TEXT_META, "cadran/text3");
            group->setMargins(nav->getChildren().empty() ? 4 : 18, 14, 8, 14);
            nav->addView(group);
        }
        auto*             view = new ChartLine(charts_flow::title(l));
        const std::string id = l.id();
        // The games built again once the focus has moved.
        view->on_focus = ui::guarded(this->alive, [this, id]() {
            aurore::sync(ui::guarded(this->alive, [this, id]() { this->show(id); }));
        });
        view->registerClickAction([this, id](aurore::View*) {
            klog::info("charts", "A: chart {}", id.substr(id.find('/') + 1));
            this->show(id);
            if (!this->tiles.empty()) aurore::Application::giveFocus(this->tiles.front());
            return true;
        });
        view->set_active(id == this->selected);
        nav->addView(view);
        this->lines.push_back({ id, view });
        if (id == this->selected) nav->setLastFocusedView(view);
        if (had_focus && id == this->selected) aurore::Application::giveFocus(view);
    }
}

void ChartsActivity::show(const std::string& id)
{
    if (id == this->selected || !charts_flow::find(*this->lists, id)) return;
    klog::debug("charts", "chart shown: {}", id.substr(id.find('/') + 1));
    this->selected = id;
    for (const auto& [of, view] : this->lines) view->set_active(of == id);
    if (!this->list()->waits) charts_flow::choose(id);
    this->build_grid();
    frame->setContentOffsetY(0, false);
}

std::vector<size_t> ChartsActivity::kept(const charts_flow::List& of) const
{
    std::vector<size_t> out;
    if (!s_filter.active()) {
        for (size_t i = 0; i < of.games.size(); i++) out.push_back(i);
        return out;
    }
    // Each server's games through the Catalogue's own selection, then the chart's order.
    const auto installed = library_flow::installed();
    std::map<const library_flow::Loaded*, std::set<size_t>> by_server;
    for (size_t i = 0; i < of.games.size(); i++) {
        const auto& data = of.games[i].pick.data;
        auto        it = by_server.find(data.get());
        if (it == by_server.end()) {
            const std::vector<size_t> titles = library::select_titles(data->titles, "", library::Sort::Name, "",
                                                                      filter_sheet::selection(s_filter, data, installed));
            it = by_server.emplace(data.get(), std::set<size_t>(titles.begin(), titles.end())).first;
        }
        if (it->second.contains(of.games[i].pick.index)) out.push_back(i);
    }
    return out;
}

void ChartsActivity::build_grid()
{
    perf::Timed               timed("Charts games");   // the diagnostic report's timings
    const charts_flow::List*  of = this->list();
    const std::string         filtered = filter_sheet::summary(s_filter);
    const std::vector<size_t> now = of ? this->kept(*of) : std::vector<size_t>();
    std::string               key = this->selected + "\n" + filtered + "\n" + (of ? of->day : "") + "\n";
    if (of)
        for (const size_t i : now) {
            const library::TitleState st = state_of(of->games[i].pick);
            key += std::format("{}.{:x}.{}.{}{},", i, of->games[i].pick.title().id, of->games[i].value, st.base, st.update_available);
        }
    if (s_filter.active()) this->ask_facts();
    if (key == this->grid_key) {
        klog::verbose("charts", "games kept: nothing changed");
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    this->grid_key = key;
    ui::set_text(line, of ? charts_flow::line(*of) : " ");
    ui::set_text(about, of ? charts_flow::about(*of) : " ");
    filter_chip->set_value(filtered.empty() ? "pulka/filters/none"_i18n : filtered);
    filter_chip->set_active(!filtered.empty());
    ui::set_visible(head, of != nullptr);

    // The place the focus is on, to have it back there.
    aurore::View* focus = aurore::Application::getCurrentFocus();
    size_t        at = this->tiles.size();
    for (size_t i = 0; i < this->tiles.size(); i++)
        if (inside(focus, this->tiles[i])) at = i;
    const bool had_focus = at < this->tiles.size() || inside(focus, more);
    if (had_focus) aurore::Application::giveFocus(filter_chip);
    // As many covers as before, when the focus is far down.
    const size_t wanted = had_focus ? this->tiles.size() : 0;
    grid->clearViews(true);
    this->tiles.clear();
    library_icons::drop_pending();
    this->generation++;
    this->places = now;
    do this->add_page();
    while (this->tiles.size() < std::min(wanted, this->places.size()));
    if (this->places.empty()) {
        kit::Empty empty = kit::empty("list");
        const bool waits = of && of->waits;
        empty.title->setText(of && !waits ? "pulka/charts/none_kept"_i18n : "pulka/charts/empty_title"_i18n);
        empty.text->setText(waits ? charts_flow::empty_text(*of) : of ? "pulka/charts/none_kept_text"_i18n : "pulka/charts/empty_text"_i18n);
        empty.box->setMarginTop(20);
        empty.box->setAlignSelf(aurore::AlignSelf::STRETCH);
        grid->addView(empty.box);
    }
    klog::debug("charts", "games built: {}, {} of {} kept, {} cover(s), {} ms", this->selected.substr(this->selected.find('/') + 1), now.size(), of ? of->games.size() : 0,
                this->tiles.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    // From the column, → goes to the games, not to the filters above them.
    if (!this->tiles.empty()) games->setLastFocusedView(this->tiles.front());
    if (had_focus && !this->tiles.empty()) aurore::Application::giveFocus(this->tiles[std::min(at, this->tiles.size() - 1)]);
}

void ChartsActivity::add_page()
{
    const charts_flow::List* of = this->list();
    const size_t             end = of ? std::min(this->places.size(), this->tiles.size() + PAGE) : 0;
    std::vector<uint64_t>    shown;
    aurore::Box*             row = nullptr;
    for (size_t i = this->tiles.size(); i < end; i++) {
        if (i % COLUMNS == 0 || !row) {
            row = new aurore::Box(aurore::Axis::ROW);
            grid->addView(row);
        }
        row->addView(this->make_tile(*of, this->places[i]));
        shown.push_back(of->games[this->places[i]].pick.title().id);
    }
    ui::set_visible(more, this->tiles.size() < this->places.size());
    // What Nlib API knows of them, gathered meanwhile (the ones a filter needs are asked instead: ask_facts()).
    if (!filter_sheet::needs_facts(s_filter)) nlib_flow::enrich(shown);
}

GameTile* ChartsActivity::make_tile(const charts_flow::List& of, size_t place)
{
    const charts_flow::Entry& entry = of.games[place];
    const library::Title&     t = entry.pick.title();
    const library::TitleState st = state_of(entry.pick);
    auto*                     tile = new GameTile();
    tile->set_name(t.name);
    tile->set_rank(place + 1);
    tile->set_detail(charts_flow::value_text(of, entry));
    tile->set_detail_color(charts_flow::value_ink(of, entry));
    if (st.base) tile->set_badge(st.update_available ? "download" : "check", st.update_available ? "cadran/amber" : "cadran/teal");
    const insights::Pick pick = entry.pick;
    tile->registerClickAction([pick, place](aurore::View*) {
        klog::info("charts", "A: number {} opened", place + 1);
        game_page::open(pick.data, pick.index);
        return true;
    });
    this->tiles.push_back(tile);
    const size_t at = this->tiles.size() - 1;
    const int    gen = this->generation;
    library_icons::local(t.id, [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& p) {
        const ui::Alive held = weak.lock();
        if (p && held && *held && gen == this->generation && at < this->tiles.size())
            this->tiles[at]->set_icon(p->rgba.data(), p->width, p->height);
    }, GameTile::COVER_PX, GameTile::COVER_PX);
    return tile;
}

void ChartsActivity::ask_facts() const
{
    // The chart's games not known yet, a few at a time: they come with insights' next change.
    const charts_flow::List* of = this->list();
    if (!of || !filter_sheet::needs_facts(s_filter)) return;
    std::vector<uint64_t> unknown;
    for (const charts_flow::Entry& e : of->games)
        if (nlib_flow::waiting(e.pick.title().id) && unknown.size() < 2 * PAGE) unknown.push_back(e.pick.title().id);
    klog::debug("charts", "asking the facts of {} game(s) the filters need", unknown.size());
    nlib_flow::enrich(unknown);
}

void ChartsActivity::pick_filter()
{
    const charts_flow::List* of = this->list();
    if (!of || of->waits) return;
    std::vector<uint64_t> ids;
    for (const charts_flow::Entry& e : of->games) ids.push_back(e.pick.title().id);
    // Each choice builds the covers again under the sheet: the focus comes back to the pill, which stays.
    aurore::Application::giveFocus(filter_chip);
    filter_sheet::open(&s_filter, std::move(ids), filter_sheet::States::Catalogue, {},
                       ui::guarded(this->alive, [this]() { this->build_grid(); }));
}
