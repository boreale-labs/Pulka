// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "tab/shelf_choice.hpp"
#include "tab/home_tab.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <format>
#include <map>
#include <utility>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/view/tool_chip.hpp>

#include "action/dev_build_flow.hpp"
#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/homebrew_flow.hpp"
#include "action/library_icons.hpp"
#include "action/message_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/not_interested.hpp"
#include "action/safe_sheet.hpp"
#include "action/wishlist.hpp"
#include "activity/charts_activity.hpp"
#include "activity/search_activity.hpp"
#include "activity/storage_activity.hpp"
#include "activity/tabs.hpp"
#include "library/rows.hpp"
#include "library/seen.hpp"
#include "lantern_kit/servers.hpp"
#include "tab/library_tab.hpp"
#include "titledb/nlib.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/banner_card.hpp"
#include "view/game_parts.hpp"
#include "view/game_tile.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;

namespace
{
constexpr size_t BANNERS = 8;    // games in a row of banners
constexpr size_t CHART = 12;     // the first games of a chart
constexpr float  CARD_W = 440, CARD_H = 220;

bool inside(aurore::View* view, aurore::View* parent)
{
    for (aurore::View* v = view; v; v = v->getParent())
        if (v == parent) return true;
    return false;
}

// Today as YYYYMMDD, `days` from it.
uint32_t day(long days = 0)
{
    const std::time_t t = (std::time_t)dev_build_flow::now() + days * 86400;
    std::tm           local{};
    localtime_r(&t, &local);
    return (uint32_t)((local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday);
}

// The greeting of the hour.
std::string greeting()
{
    const std::time_t now = (std::time_t)dev_build_flow::now();
    std::tm           local{};
    localtime_r(&now, &local);
    if (local.tm_hour >= 5 && local.tm_hour < 12) return "pulka/home/hello_morning"_i18n;
    if (local.tm_hour >= 12 && local.tm_hour < 18) return "pulka/home/hello_afternoon"_i18n;
    return "pulka/home/hello_evening"_i18n;
}

uint32_t date_of(const library::Title& t)
{
    return nlib_flow::facts(t.id).release_date;
}

// "12 November 2026": a day, in the language's words.
// `brief`: the month cut short, for a cover's one line.
std::string day_text(uint32_t date, bool brief = false)
{
    const unsigned d = date % 100, m = date / 100 % 100, y = date / 10000;
    if (m < 1 || m > 12) return std::to_string(y);
    return aurore::getStr("pulka/game/date", d, aurore::getStr(std::format("cadran/{}/{}", brief ? "months_short" : "months", m)), y, m);
}

// A game's first genre, in the language's words ("" when none known).
std::string genre_of(uint64_t id)
{
    for (const std::string& g : nlib_flow::facts(id).categories)
        if (g != "Other") return nlib_flow::genre_name(g);
    return "";
}

// X on a suggestion's cover or banner: not for me (no longer suggested, nor
// much like it, and out of the rows that pick for the player).
void put_away(aurore::View* view, const insights::Pick& p)
{
    const uint64_t    game_id = p.title().id;
    const std::string name = p.title().name;
    view->registerAction("pulka/not_interested/action"_i18n, aurore::BUTTON_X, [game_id, name](aurore::View*) {
        klog::info("home", "X: {:016X} put away (not interested)", game_id);
        not_interested::add(game_id, name);
        return true;
    });
}

constexpr int      COVER_SIZE = 256;    // IGDB's cover asked for a tile without an icon, a square this size

bool on_console(const insights::Pick& p)
{
    return library::state_of(p.title(), p.data->fetch.catalog, *library_flow::installed()).base;
}

// What the rows show, to build them again only when it changed (the focus
// may be on one of them).
std::string key_of(const insights::Snapshot& s)
{
    std::string key = std::format("{} {} {} {} {} {} {} {} {} {}|", s.console_games, s.server_games, s.updates, s.dlcs,
                                  s.downloads, s.space.free / 100000000, s.loading, lantern_kit::load_servers().size(),
                                  popular_flow::size(), config::get().nlib_api) + config::get().home_kinds + std::to_string(s.home_titles) +
                      std::to_string(homebrew_flow::updates_count()) + "|";
    for (const auto* list : { &s.to_get, &s.added, &s.month, &s.newest }) {
        for (const insights::Pick& p : *list) key += std::format("{:x},", p.title().id);
        key += '|';
    }
    if (const auto lists = charts_flow::lists(); const charts_flow::List* chart = charts_flow::shown(*lists)) {
        key += chart->id() + ":";
        for (size_t i = 0; i < chart->games.size() && i < CHART; i++) {
            const charts_flow::Entry& e = chart->games[i];
            key += std::format("{:x}.{}.{},", e.pick.title().id, e.value, on_console(e.pick));
        }
        key += '|';
    }
    for (const insights::Suggested& l : s.like) key += std::format("{:x}.{}.{:x}.{},", l.pick.title().id, std::to_underlying(l.reason.kind), l.reason.because, l.reason.hours);
    for (const insights::InSeries& l : s.series) key += std::format("{:x},", l.pick.title().id);
    for (const insights::Played& p : s.recent) key += std::format("{:x}.{},", p.game.game.id, p.game.last_played);
    for (const insights::Played& p : s.together) key += std::format("{:x}.{},", p.game.game.id, p.figure);
    for (const insights::Played& p : s.tonight) key += std::format("{:x}.{},", p.game.game.id, p.figure);
    for (const insights::Wished& w : s.wished) key += std::format("{:x}.{}{},", w.id, w.found.data != nullptr, w.installed);
    for (const insights::Coming& c : s.coming) key += std::format("{:x},", c.id);
    for (const insights::SeriesGap& g : s.gaps) key += std::format("{:x},", g.id);
    return key;
}
}   // namespace

HomeTab::HomeTab()
    : TabBase("xml/tab/home.xml")
{
    const cadran::List margins(this);
    (void)margins;
    // A server's message above it all, kept when the rows are made again.
    aurore::Box* message = message_flow::slot();
    message->setMarginBottom(16);
    page->addView(message, 0);
    klog::debug("home", "home tab built");
    // What insights made again: the rows, unless the focus is on one of
    // them and only facts came (build() keeps the focus otherwise).
    this->insights_listener = insights::listen(ui::guarded(this->alive, [this]() {
        klog::verbose("home", "insights changed, tab shown {}", this->shown());
        if (this->shown()) this->build(false);
    }));
}

HomeTab::~HomeTab()
{
    klog::debug("home", "home tab deleted");
    insights::unlisten(this->insights_listener);
}

void HomeTab::refresh()
{
    perf::Timed timed("Home refresh");   // the diagnostic report's timings
    klog::debug("home", "refresh asked");
    download_flow::show_pill();
    this->build(false);
    installed_flow::read(ui::guarded(this->alive, [](const std::shared_ptr<const std::vector<installed_flow::Game>>&) {
        insights::refresh();
    }));
}

void HomeTab::build(bool force)
{
    perf::Timed timed("Home build");   // the diagnostic report's timings
    const auto             snap = insights::now();
    const insights::Snapshot& s = *snap;
    const std::string      key = key_of(s);
    if (!force && key == this->built_key) {
        klog::verbose("home", "build skipped: nothing changed");
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    klog::debug("home", "building: {} console game(s), {} on servers, {} update(s), {} DLC(s), loading {}, forced {}", s.console_games,
                s.server_games, s.updates, s.dlcs, s.loading, force);
    this->built_key = key;

    aurore::View* focus = aurore::Application::getCurrentFocus();
    const bool    had_focus = inside(focus, content);
    // The row and the place in it the focus is on, if one.
    std::string at_row;
    size_t      at = 0;
    for (const auto& [title, row] : this->rows)
        for (size_t i = 0; i < row->getChildren().size(); i++)
            if (inside(focus, row->getChildren()[i])) at_row = title, at = i;
    if (had_focus) aurore::Application::giveFocus(this);
    content->clearViews(true);
    this->cards.clear();
    this->tiles.clear();
    this->rows.clear();
    this->charts_chip = nullptr;
    this->generation++;

    if (!s.console_games && lantern_kit::load_servers().empty()) {
        klog::debug("home", "no game and no server: welcome shown");
        return this->add_welcome();
    }
    this->add_hero(s);
    this->add_pills(s);
    this->add_played("pulka/home/recent"_i18n, "pulka/home/recent_line"_i18n, s.recent,
                     [](const insights::Played& p) { return installed_flow::play_text(p.game.play_s); });
    this->add_played("pulka/home/tonight"_i18n, "pulka/home/tonight_line"_i18n, s.tonight,
                     [](const insights::Played& p) { return aurore::getStr("pulka/game/critics_score", p.figure); });
    this->add_played("pulka/home/together"_i18n, "pulka/home/together_line"_i18n, s.together, [](const insights::Played& p) {
        return p.figure == (int)std::to_underlying(library::Together::SameScreen) ? "pulka/filters/mode_same_screen"_i18n
                                                                                  : "pulka/filters/mode_coop"_i18n;
    });
    const bool online = config::get().nlib_api;
    if (online) this->add_banners("pulka/installed/featured"_i18n, s.to_get, true);
    // For the player, each with the reason that weighed most; then the
    // games of their series.
    {
        std::vector<Pick>                  picks;
        std::map<uint64_t, library::Reason> why;
        for (const insights::Suggested& l : s.like) {
            picks.push_back(l.pick);
            why[l.pick.title().id] = l.reason;
        }
        this->add_covers("pulka/home/for_you"_i18n, "pulka/home/for_you_line"_i18n, picks, [why](const Pick& p) {
            const auto it = why.find(p.title().id);
            if (it == why.end()) return Detail{};
            const auto [text, ink] = insights::reason_text(it->second);
            return Detail{ text, ink };
        }, [](GameTile* tile, const Pick& p) {
            put_away(tile, p);
        });
        std::vector<Pick>                  in_series;
        std::map<uint64_t, std::string>    series_of;
        for (const insights::InSeries& l : s.series) {
            in_series.push_back(l.pick);
            series_of[l.pick.title().id] = l.series;
        }
        this->add_covers("pulka/home/series"_i18n, "pulka/home/series_line"_i18n, in_series, [series_of](const Pick& p) {
            const auto it = series_of.find(p.title().id);
            return Detail{ it == series_of.end() ? "" : it->second, "cadran/teal" };
        }, [](GameTile* tile, const Pick& p) { put_away(tile, p); });
    }
    this->add_gaps(s.gaps);
    this->add_wished(s.wished);
    this->add_covers("pulka/home/added"_i18n, "pulka/home/added_line"_i18n, s.added, [](const Pick& p) {
        return Detail{ game_parts::added_text(insights::first_seen(p)), "cadran/teal" };
    }, [](GameTile* tile, const Pick& p) { put_away(tile, p); });
    this->add_chart();
    if (online) {
        if (s.month.size() >= 3) this->add_banners("pulka/home/month"_i18n, s.month, false);
        else this->add_banners("pulka/home/newest"_i18n, s.newest, false);
    }
    this->add_coming(s.coming);
    klog::debug("home", "built: {} row(s), {} cover(s), {} banner(s), {} ms", this->rows.size(), this->tiles.size(), this->cards.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    if (!had_focus) {
        // Built again on the way back from the charts, before the focus is given back.
        if (this->in_charts && this->charts_chip) content->setLastFocusedView(this->charts_chip);
        this->in_charts = false;
        return;
    }
    // Back where it was (a game put away: the next one), else the first.
    for (const auto& [title, row] : this->rows)
        if (title == at_row && !row->getChildren().empty()) {
            aurore::View* item = row->getChildren()[std::min(at, row->getChildren().size() - 1)];
            if (aurore::View* to = item->getDefaultFocus()) {
                aurore::Application::giveFocus(to);
                return;
            }
        }
    if (aurore::View* first = content->getDefaultFocus()) aurore::Application::giveFocus(first);
}

void HomeTab::add_welcome()
{
    kit::Empty empty = kit::empty("home");
    empty.title->setText("pulka/home/welcome_title"_i18n);
    empty.text->setText("pulka/home/welcome_text"_i18n);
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
            klog::info("home", "A: welcome button pressed");
            run();
            return true;
        });
        row->addView(b);
        kit::fit_button(b);
    };
    // Saved: the Catalogue, on its catalogue.
    auto saved = [](const std::string&) { ui::open_tab(tabs::catalogue); };
    button("pulka/library/add_server"_i18n, [saved]() { library_flow::add(saved); });
    button("pulka/library/discover"_i18n, [saved]() { library_flow::discover(saved); });
    kit::wrap(row);
    empty.box->addView(row);
    empty.box->setMarginTop(40);
    content->addView(empty.box);
}

void HomeTab::add_hero(const insights::Snapshot& s)
{
    // The greeting and its line at the left, the search at the right.
    auto* hero = new aurore::Box(aurore::Axis::ROW);
    hero->setAlignItems(aurore::AlignItems::CENTER);
    auto* words = new aurore::Box(aurore::Axis::COLUMN);
    words->setGrow(1);
    words->addView(kit::display(greeting(), 34));
    std::string line = shelf_choice::home_count(shown_kinds::of_word(config::get().home_kinds), s.home_titles);
    if (s.server_games) line += " · " + aurore::getStr("pulka/home/server_games", s.server_games);
    if (s.loading) line += " · " + "pulka/library/loading"_i18n;
    aurore::Label* under = kit::label(line, 18, "cadran/text2");
    under->setMarginTop(4);
    words->addView(under);
    hero->addView(words);
    auto* search = new ToolChip("search", "pulka/home/search"_i18n);
    search->set_value("pulka/home/search_where"_i18n);
    search->registerClickAction([](aurore::View*) {
        klog::info("home", "A: search");
        aurore::sync([]() { SearchActivity::ask(); });
        return true;
    });
    hero->addView(search);
    content->addView(hero);
}

// What there is to get or to look at, a pill each, on one line most of the time: only what says
// something now. The games' count is under the greeting.
void HomeTab::add_pills(const insights::Snapshot& s)
{
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setMarginTop(16);
    const auto pill = [row](const char* icon_name, const std::string& what, const std::string& value, std::function<void()> run) {
        auto* chip = new ToolChip(icon_name, what);
        chip->set_value(value);
        chip->registerClickAction([run = std::move(run), said = what.empty() ? value : what](aurore::View*) {
            klog::info("home", "A: pill \"{}\"", said);
            aurore::sync(run);
            return true;
        });
        row->addView(chip);
    };
    const auto library_with = [](library::Filter::State state) {
        return [state]() {
            LibraryTab::preset(state);
            ui::open_tab(tabs::library);
        };
    };
    // The updates: all at once, or the Library with those games.
    if (s.updates)
        pill("download", "pulka/installed/stat_updates"_i18n, std::to_string(s.updates), [see = library_with(library::Filter::State::ToUpdate)]() {
            safe_sheet::open("pulka/installed/stat_updates"_i18n,
                             { ui::Choice("pulka/home/update_all"_i18n, []() {
                                   klog::info("home", "action: update all");
                                   insights::update_all();
                               }, "download"),
                               ui::Choice("pulka/home/see_list"_i18n, see, "list") });
        });
    if (s.dlcs) pill("plus", "pulka/installed/stat_dlcs"_i18n, std::to_string(s.dlcs), library_with(library::Filter::State::DlcsMissing));
    // The server's homebrew with an update
    if (const size_t updates = homebrew_flow::updates_count())
        pill("download", "pulka/home/stat_homebrew"_i18n, std::to_string(updates), []() {
            LibraryTab::preset_homebrew();
            ui::open_tab(tabs::library);
        });
    if (s.downloads) pill("history", "pulka/home/stat_downloads"_i18n, std::to_string(s.downloads), []() { ui::open_tab(tabs::downloads); });
    if (s.space.known) pill("folder", "", aurore::getStr("pulka/shore/free", library_flow::size_text(s.space.free)), []() { StorageActivity::open(); });
    if (row->getChildren().empty()) return delete row;
    kit::wrap(row);
    content->addView(row);
}

aurore::Box* HomeTab::add_row(const std::string& title, const std::string& line, float inset, float height, aurore::View* end)
{
    auto* head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::FLEX_END);
    head->setMarginTop(26);
    klog::verbose("home", "row \"{}\"", title);
    head->addView(kit::display(title, 24));
    if (!line.empty()) {
        aurore::Label* under = kit::label(line, 15, "cadran/text3");
        under->setMarginLeft(14);
        under->setMarginBottom(3);
        head->addView(under);
    }
    aurore::Box* in = content;
    if (end) {
        head->addView(new aurore::Padding());
        head->addView(end);
        // Coming from the row above or below, the covers have the focus: the pill is one press up from them.
        in = new aurore::Box(aurore::Axis::COLUMN);
        in->setAlignItems(aurore::AlignItems::STRETCH);
        in->setDefaultFocusedIndex(1);
        content->addView(in);
    }
    in->addView(head);
    auto* frame = new aurore::HScrollingFrame();
    frame->setScrollingBehavior(aurore::ScrollingBehavior::CENTERED);   // a cover a press
    // Its first cover or card starts under the title, its own margin left of it.
    frame->setMarginLeft(-inset);
    frame->setWidth(GameTile::room() + inset);
    frame->setHeight(height);
    auto* row = new aurore::Box(aurore::Axis::ROW);
    frame->addView(row);
    in->addView(frame);
    this->rows.push_back({ title, row });
    return row;
}

void HomeTab::open_charts()
{
    this->in_charts = true;
    aurore::sync([]() { ChartsActivity::open(); });
}

void HomeTab::add_chart()
{
    const charts_flow::Lists lists = charts_flow::lists();
    const charts_flow::List* chart = charts_flow::shown(*lists);
    if (!chart) {
        klog::debug("home", "no chart to show");
        return;
    }
    std::vector<Pick>          picks;
    std::map<uint64_t, size_t> places;
    for (size_t i = 0; i < chart->games.size() && i < CHART; i++) {
        picks.push_back(chart->games[i].pick);
        places[picks.back().title().id] = i;
    }
    auto* all = new ToolChip("activity", "");
    all->set_value("pulka/charts/all"_i18n);
    all->setMargins(0, 8, 0, 14);
    all->registerClickAction([this](aurore::View*) {
        klog::info("home", "A: all charts");
        this->open_charts();
        return true;
    });
    this->charts_chip = all;
    this->add_covers(charts_flow::title(*chart), charts_flow::source_text(*chart) + " · " + charts_flow::line(*chart), picks, [lists, chart, places](const Pick& p) {
        const charts_flow::Entry& e = chart->games[places.at(p.title().id)];
        return Detail{ charts_flow::value_text(*chart, e), charts_flow::value_ink(*chart, e) };
    }, [this, places](GameTile* tile, const Pick& p) {
        tile->set_rank(places.at(p.title().id) + 1);
        if (on_console(p)) tile->set_badge("check", "cadran/teal");
        tile->registerAction("pulka/charts/all"_i18n, keys::VIEW, [this](aurore::View*) {
            klog::info("home", "L3: all charts");
            this->open_charts();
            return true;
        });
    }, all);
}

void HomeTab::add_banners(const std::string& title, const std::vector<Pick>& picks, bool to_get)
{
    if (picks.empty()) return;
    klog::debug("home", "banners \"{}\": {} pick(s), showing at most {}", title, picks.size(), BANNERS);
    aurore::Box*     row = this->add_row(title, "", BannerCard::LEFT, CARD_H + 16);
    const auto     installed = library_flow::installed();
    const uint32_t recent = day(-365);
    const int      gen = this->generation;
    size_t         shown = 0;
    for (const Pick& p : picks) {
        if (shown++ >= BANNERS) break;
        const library::Title&     t = p.title();
        const library::Facts      f = nlib_flow::facts(t.id);
        const library::TitleState st = library::state_of(t, p.data->fetch.catalog, *installed);
        auto*                     card = new BannerCard(CARD_W, CARD_H);
        card->set_title(t.name);
        std::string line = f.publisher;
        if (date_of(t)) line += (line.empty() ? "" : " · ") + std::to_string(date_of(t) / 10000);
        const std::string genre = genre_of(t.id);
        if (!genre.empty()) line += (line.empty() ? "" : " · ") + genre;
        card->set_line(line);
        if (to_get)
            card->set_kicker(st.update_available ? "pulka/library/update_available"_i18n
                             : st.dlcs_missing == 1 ? "pulka/installed/dlcs_missing_one"_i18n
                                                    : aurore::getStr("pulka/installed/dlcs_missing", st.dlcs_missing),
                             "cadran/amber");
        else if (date_of(t) >= recent)
            card->set_kicker("pulka/library/new"_i18n, "cadran/teal");
        const auto   data = p.data;
        const size_t index = p.index;
        card->registerClickAction([data, index](aurore::View*) {
            klog::info("home", "A: banner {} opened", index);
            game_page::open(data, index);
            return true;
        });
        row->addView(card);
        this->cards.push_back(card);
        const size_t at = this->cards.size() - 1;
        library_icons::picture(titledb::nlib_banner_url(t.id), 854, 480,
                               [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& pic) {
                                   const ui::Alive held = weak.lock();
                                   if (pic && held && *held && gen == this->generation && at < this->cards.size())
                                       this->cards[at]->set_picture(pic->rgba.data(), pic->width, pic->height);
                               });
    }
}

void HomeTab::show_icon(uint64_t game_id)
{
    const int    gen = this->generation;
    const size_t at = this->tiles.size() - 1;
    auto shown = [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& pic) {
        const ui::Alive held = weak.lock();
        if (pic && held && *held && gen == this->generation && at < this->tiles.size())
            this->tiles[at]->set_icon(pic->rgba.data(), pic->width, pic->height);
    };
    library_icons::local(game_id, [shown, game_id, gen, weak = ui::Weak(this->alive), this](const library_icons::Picture& pic) {
        if (pic) {
            shown(pic);
            return;
        }
        // Neither the title database nor Nlib API has an icon: IGDB's cover, by Atlas' name for it, asked of
        // wsrv.nl (see the game page's banner: it gets the console's address and the picture's, IGDB
        // never does). Only with config popular_online (the Atlas data) and atlas_pictures, and for a row
        // still on screen.
        const ui::Alive held = weak.lock();
        if (!held || !*held || gen != this->generation) return;
        if (!config::get().popular_online || !config::get().atlas_pictures) {
            klog::verbose("home", "no icon for {:016X}: Atlas pictures off", game_id);
            return;
        }
        const library::GameSignals* sig = popular_flow::signals()->find(library::base_of(game_id));
        const std::string           url = sig ? library::cover_url(*sig, COVER_SIZE) : "";
        if (!url.empty()) library_icons::picture(url, COVER_SIZE, COVER_SIZE, shown);
    }, GameTile::COVER_PX, GameTile::COVER_PX);
}

void HomeTab::add_covers(const std::string& title, const std::string& line, const std::vector<Pick>& picks,
                         const std::function<Detail(const Pick&)>& detail,
                         const std::function<void(GameTile*, const Pick&)>& each, aurore::View* end)
{
    if (picks.empty()) return;
    klog::debug("home", "covers \"{}\": {} pick(s)", title, picks.size());
    aurore::Box* row = this->add_row(title, line, GameTile::COVER_LEFT, GameTile::HEIGHT, end);
    for (const Pick& p : picks) {
        const library::Title& t = p.title();
        auto*                 tile = new GameTile();
        tile->set_name(t.name);
        const Detail d = detail(p);
        tile->set_detail(d.text);
        tile->set_detail_color(d.ink);
        const auto   data = p.data;
        const size_t index = p.index;
        tile->registerClickAction([data, index](aurore::View*) {
            klog::info("home", "A: cover {} opened", index);
            game_page::open(data, index);
            return true;
        });
        if (each) each(tile, p);
        row->addView(tile);
        this->tiles.push_back(tile);
        this->show_icon(t.id);
    }
}

GameTile* HomeTab::lone_tile(uint64_t game_id, const std::string& name, const Detail& detail)
{
    auto* tile = new GameTile();
    tile->set_name(name);
    tile->set_detail(detail.text);
    tile->set_detail_color(detail.ink);
    this->tiles.push_back(tile);
    this->show_icon(game_id);
    return tile;
}

void HomeTab::add_played(const std::string& title, const std::string& line, const std::vector<insights::Played>& games,
                         const std::function<std::string(const insights::Played&)>& detail)
{
    if (games.empty()) return;
    klog::debug("home", "played \"{}\": {} game(s)", title, games.size());
    aurore::Box* row = this->add_row(title, line, GameTile::COVER_LEFT, GameTile::HEIGHT);
    const int  gen = this->generation;
    for (const insights::Played& p : games) {
        auto* tile = new GameTile();
        tile->set_name(p.name);
        tile->set_detail(detail(p));
        tile->set_detail_color("cadran/teal");
        // Its page, from a catalogue that has it or from the console alone
        tile->registerClickAction([id = p.game.game.id](aurore::View*) {
            klog::info("home", "A: played game {:016X} opened", id);
            game_page::open_console(id);
            return true;
        });
        row->addView(tile);
        this->tiles.push_back(tile);
        const size_t at = this->tiles.size() - 1;
        auto shown = [weak = ui::Weak(this->alive), this, at, gen](const library_icons::Picture& pic) {
            const ui::Alive held = weak.lock();
            if (pic && held && *held && gen == this->generation && at < this->tiles.size())
                this->tiles[at]->set_icon(pic->rgba.data(), pic->width, pic->height);
        };
        // The console's own icon, else the title database's or Nlib API's.
        const uint64_t game_id = p.game.game.id;
        if (!p.game.icon) library_icons::local(game_id, shown, GameTile::COVER_PX, GameTile::COVER_PX);
        else
            library_icons::decode(
                p.game.icon,
                [shown, game_id](const library_icons::Picture& pic) {
                    if (pic) shown(pic);
                    else library_icons::local(game_id, shown, GameTile::COVER_PX, GameTile::COVER_PX);
                },
                GameTile::COVER_PX, GameTile::COVER_PX);
    }
}

void HomeTab::add_wished(const std::vector<insights::Wished>& wished)
{
    if (wished.empty()) return;
    klog::debug("home", "wishlist row: {} game(s)", wished.size());
    aurore::Box* row = this->add_row("pulka/home/wishlist"_i18n, "pulka/home/wishlist_line"_i18n, GameTile::COVER_LEFT, GameTile::HEIGHT);
    for (const insights::Wished& w : wished) {
        GameTile* tile = nullptr;
        if (w.found.data) {
            tile = new GameTile();
            tile->set_name(w.name);
            tile->set_detail(w.installed ? "pulka/library/installed"_i18n : library_flow::server_of(*w.found.data, w.found.index).server.name);
            tile->set_detail_color(w.installed ? "cadran/text3" : "cadran/teal");
            const auto   data = w.found.data;
            const size_t index = w.found.index;
            tile->registerClickAction([data, index](aurore::View*) {
                klog::info("home", "A: wished game opened");
                game_page::open(data, index);
                return true;
            });
            this->tiles.push_back(tile);
            this->show_icon(w.id);
        } else {
            // On no server yet: A takes it off the list.
            tile = this->lone_tile(w.id, w.name, { "pulka/home/wish_waiting"_i18n, "cadran/text3" });
            const uint64_t    game_id = w.id;
            const std::string name = w.name;
            tile->registerClickAction([game_id, name](aurore::View*) {
                klog::info("home", "A: wished game {:016X} not on a server yet", game_id);
                safe_sheet::open(name, { ui::Choice("pulka/wishlist/remove"_i18n, [game_id, name]() {
                                             klog::info("home", "action: {:016X} off the wishlist", game_id);
                                             wishlist::toggle(game_id, name);
                                         }, "trash", "", "", ui::Choice::Tone::DANGER) },
                                 "pulka/home/wish_waiting_long"_i18n);
                return true;
            });
        }
        row->addView(tile);
    }
}

void HomeTab::add_coming(const std::vector<insights::Coming>& coming)
{
    if (coming.empty()) return;
    klog::debug("home", "coming row: {} game(s)", coming.size());
    aurore::Box* row = this->add_row("pulka/home/coming"_i18n, "pulka/home/coming_line"_i18n, GameTile::COVER_LEFT, GameTile::HEIGHT);
    for (const insights::Coming& c : coming) {
        GameTile* tile = this->lone_tile(c.id, c.name, { day_text(c.date, true), "cadran/teal" });
        if (wishlist::has(c.id)) tile->set_badge("heart", "cadran/pink");
        // A: on the wishlist (the bell says when a server has it), or off.
        const uint64_t    game_id = c.id;
        const std::string name = c.name;
        const std::string about = c.publisher.empty() ? day_text(c.date) : c.publisher + " · " + day_text(c.date);
        tile->registerClickAction([game_id, name, about](aurore::View*) {
            const bool on = wishlist::has(game_id);
            klog::info("home", "A: {:016X} chosen, on the wishlist {}", game_id, on);
            safe_sheet::open(name,
                             { ui::Choice(on ? "pulka/wishlist/remove"_i18n : "pulka/wishlist/add"_i18n,
                                          [game_id, name]() {
                                              klog::info("home", "action: wishlist toggled for {:016X}", game_id);
                                              wishlist::toggle(game_id, name);
                                          }, "heart") },
                             about);
            return true;
        });
        row->addView(tile);
    }
}

void HomeTab::add_gaps(const std::vector<insights::SeriesGap>& gaps)
{
    if (gaps.empty()) return;
    klog::debug("home", "series gaps row: {} game(s)", gaps.size());
    aurore::Box* row = this->add_row("pulka/home/series_gap"_i18n, "pulka/home/series_gap_line"_i18n, GameTile::COVER_LEFT, GameTile::HEIGHT);
    for (const insights::SeriesGap& g : gaps) {
        GameTile* tile = this->lone_tile(g.id, g.name, { g.series, "cadran/teal" });
        if (wishlist::has(g.id)) tile->set_badge("heart", "cadran/pink");
        // A: on the wishlist (the bell says when a server has it), or off.
        const uint64_t    game_id = g.id;
        const std::string name = g.name, about = g.series;
        tile->registerClickAction([game_id, name, about](aurore::View*) {
            const bool on = wishlist::has(game_id);
            klog::info("home", "A: {:016X} chosen, on the wishlist {}", game_id, on);
            safe_sheet::open(name,
                             { ui::Choice(on ? "pulka/wishlist/remove"_i18n : "pulka/wishlist/add"_i18n,
                                          [game_id, name]() {
                                              klog::info("home", "action: wishlist toggled for {:016X}", game_id);
                                              wishlist::toggle(game_id, name);
                                          }, "heart") },
                             about);
            return true;
        });
        row->addView(tile);
    }
}

aurore::View* HomeTab::create()
{
    return new HomeTab();
}
