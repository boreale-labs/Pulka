// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/game_activity.hpp"

#include <algorithm>
#include <ctime>
#include <format>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/horizon.hpp>
#include <aurore/cadran/ui/live_prefs.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "action/download_flow.hpp"
#include "action/game_answer.hpp"
#include "action/group_progress.hpp"
#include "action/info_prefs.hpp"
#include "action/insights.hpp"
#include "action/installed_flow.hpp"
#include "action/library_icons.hpp"
#include "action/nlib_flow.hpp"
#include "action/charts_flow.hpp"
#include "action/play_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/sheet_flow.hpp"
#include "action/wishlist.hpp"
#include "activity/shore_page.hpp"
#include "activity/tabs.hpp"
#include "core/capabilities.h"
#include "library/catalog.hpp"
#include "lantern_kit/servers.hpp"
#include "tab/catalogue_tab.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/patches.hpp"
#include "util/perf.hpp"
#include "util/title_id.hpp"
#include "view/cover_placeholder.hpp"
#include "view/game_parts.hpp"
#include "view/game_tile.hpp"

using namespace aurore::literals;
using namespace game_parts;

namespace
{
namespace kit = cadran::kit;

constexpr float ICON = 112;
constexpr int      SHOTS_PER_ROW = 3;
constexpr size_t   MAX_OTHERS = 12;        // games in a row of more like it

enum Tab : size_t { OVERVIEW, UPDATES, DLCS, DETAILS };

// The field a credit is about, as the player reads it; a later version's word as it is.
std::string about_word(const std::string& about)
{
    if (about == "summary") return "pulka/game/about_summary"_i18n;
    if (about == "description") return "pulka/game/about_description"_i18n;
    if (about == "screenshots") return "pulka/game/screenshots"_i18n;
    if (about == "scores") return "pulka/game/section_reviews"_i18n;
    if (about == "icon") return "pulka/game/about_icon"_i18n;
    if (about == "banner") return "pulka/game/about_banner"_i18n;
    return about;
}

}   // namespace

void GameActivity::show(Page page)
{
    if (cadran::horizon::wanted()) return ShorePage::show(std::move(page));
    show_whole(std::move(page));
}

void GameActivity::show_whole(Page page)
{
    klog::info("game", "opening game {:016X}, installed {}, {} update(s), {} DLC(s)", page.title_id, page.lines.installed,
               page.lines.update_count, page.lines.dlc_count);
    aurore::Application::pushActivity(new GameActivity(std::move(page)));
}

GameActivity::~GameActivity()
{
    klog::debug("game", "game screen closed: {:016X}", this->page.title_id);
    download_flow::unlisten(this->downloads_listener);
    insights::unlisten(this->insights_listener);
    *this->alive = *this->shots_alive = *this->others_alive = false;
}

void GameActivity::onContentAvailable()
{
    perf::Timed timed("Game screen open");   // the diagnostic report's timings
    klog::debug("game", "game screen content ready: {:016X}", this->page.title_id);
    if (auto* applet = dynamic_cast<aurore::AppletFrame*>(this->getContentView())) applet->setTitle(this->page.name);
    this->banner = new Banner();
    hero->addView(this->banner, 0);
    cadran::List::section(screens_header);
    cadran::List::section(about_header);
    this->sheet = sheet_flow::kept(this->page.title_id);
    this->add_head();
    this->add_tabs();
    this->fill_details_tab();
    // The focus on its first line, as the sheet had it (A, A installs
    // everything); the tabs above it.
    if (!lines_box->getChildren().empty()) {
        aurore::View* first = lines_box->getChildren()[0]->getDefaultFocus();
        ui::Weak    weak(this->alive);
        if (first)
            aurore::sync([weak, first]() {
                const ui::Alive held = weak.lock();
                if (held && *held) aurore::Application::giveFocus(first);
            });
    }

    // What its server's sheet says of it, before Nlib API answers (or when it knows nothing), and asked of
    // its servers again: its popularity changes without their change feed saying so.
    this->show_about();
    this->show_banner();
    ui::Weak asked(this->alive);
    sheet_flow::read(this->page.title_id, [this, asked](const library::Sheet& fresh) {
        const ui::Alive held = asked.lock();
        if (held && *held) this->take_sheet(fresh);
    });

    // What Nlib API knows of it: asked once the page is up.
    if (this->page.title_id) {
        klog::debug("game", "asking the Nlib details of {:016X}", this->page.title_id);
        ui::Weak weak(this->alive);
        nlib_flow::details(this->page.title_id, [this, weak](std::shared_ptr<const titledb::Details> d) {
            const ui::Alive held = weak.lock();
            if (held && *held && !d) klog::debug("game", "no Nlib details for this game");
            if (held && *held && d) this->show_details(d);
        });
    }
}

// Its icon, its name, its facts; what Nlib API knows of it under them.
void GameActivity::add_head()
{
    auto* cover = new aurore::Box(aurore::Axis::ROW);
    cover->setWidth(ICON);
    cover->setHeight(ICON);
    cover->setShrink(0);
    cover->setCornerRadius(12);
    cover->setThemeColor("backgroundColor", "cadran/well");
    cover->setAlignItems(aurore::AlignItems::CENTER);
    cover->setJustifyContent(aurore::JustifyContent::CENTER);
    cover->setMarginRight(24);
    cover->setShadowType(aurore::ShadowType::GENERIC);
    cover->setShadowVisibility(true);
    auto* placeholder = new CoverPlaceholder(ICON, 48, 12);
    cover->addView(placeholder);
    this->icon = new aurore::Image();
    this->icon->setWidth(ICON);
    this->icon->setHeight(ICON);
    this->icon->setCornerRadius(12);
    this->icon->setScalingType(aurore::ImageScalingType::FIT);
    this->icon->setVisibility(aurore::Visibility::GONE);
    cover->addView(this->icon);
    head->addView(cover);

    auto* text = new aurore::Box(aurore::Axis::COLUMN);
    text->setGrow(1);
    text->setShrink(1);
    this->title = kit::display(this->page.name, 32);
    text->addView(this->title);
    this->meta = kit::label("", 17, "cadran/text2");
    this->meta->setMarginTop(6);
    this->meta->setVisibility(aurore::Visibility::GONE);
    text->addView(this->meta);
    auto* stands = new aurore::Box(aurore::Axis::ROW);
    stands->setAlignItems(aurore::AlignItems::CENTER);
    stands->setMarginTop(6);
    this->answer_icon = kit::icon("info", 20, "cadran/text2");
    this->answer_icon->setShrink(0);
    this->answer_icon->setMarginRight(8);
    stands->addView(this->answer_icon);
    this->answer = kit::label("", 19, "cadran/text2");
    stands->addView(this->answer);
    text->addView(stands);
    this->show_answer();
    const auto changed = ui::guarded(this->alive, [this]() { this->show_answer(); });
    this->downloads_listener = download_flow::listen(changed);
    this->insights_listener = insights::listen(changed);
    std::string    state = this->page.lines.facts;
    if (const std::string played = played_text(this->page.title_id); !played.empty())
        state += (state.empty() ? "" : " · ") + played;
    aurore::Label* facts_line = kit::label(state, 16, "cadran/text3");
    facts_line->setMarginTop(4);
    text->addView(facts_line);
    if (!this->page.note.empty()) {
        aurore::Label* note = kit::label(this->page.note, 16, "cadran/amber");
        note->setMarginTop(6);
        text->addView(note);
    }
    this->chips = new aurore::Box(aurore::Axis::ROW);
    this->chips->setMarginTop(10);
    this->chips->setVisibility(aurore::Visibility::GONE);
    text->addView(this->chips);
    head->addView(text);

    if (this->page.icon) {
        ui::Weak weak(this->alive);
        this->page.icon([this, weak, placeholder](const library_icons::Picture& p) {
            const ui::Alive held = weak.lock();
            if (!held || !*held || !library_icons::show(this->icon, p)) return;
            this->icon->setVisibility(aurore::Visibility::VISIBLE);
            placeholder->setVisibility(aurore::Visibility::GONE);
        });
    }
    this->show_chips();
}

void GameActivity::show_answer()
{
    const game_answer::Answer said = game_answer::of({ this->page.title_id, this->page.lines, this->page.data, this->page.index });
    ui::set_text(this->answer, said.text);
    this->answer->setThemeColor("textColor", said.ink);
    this->answer_icon->setIcon(said.icon);
    this->answer_icon->setThemeColor("color", said.ink);
}

// The tabs, each a soft chip that A (or L and R) shows; Updates and
// Add-ons only when it has some. The panes' lines.
void GameActivity::add_tabs()
{
    const library_flow::GameLines& l = this->page.lines;
    const std::pair<Tab, std::string> TABS[] = {
        { OVERVIEW, "pulka/game/tab_overview"_i18n },
        { UPDATES, aurore::getStr("pulka/game/tab_updates", l.update_count) },
        { DLCS, aurore::getStr("pulka/game/tab_dlcs", l.dlc_count) },
        { DETAILS, "pulka/game/tab_details"_i18n },
    };
    this->panes = { overview, updates, dlcs, facts };
    for (const auto& [tab, label] : TABS) {
        auto* box = new aurore::Box(aurore::Axis::ROW);
        box->setPadding(10, 22, 10, 22);
        box->setMarginRight(10);
        box->setCornerRadius(22);
        box->setHighlightCornerRadius(24);
        box->setFocusable(true);
        box->addView(kit::label(label, 18, "cadran/text2"));
        const size_t index = tab;
        box->registerClickAction([this, index](aurore::View*) {
            klog::info("game", "tab {} chosen", index);
            this->select(index, true);
            return true;
        });
        const bool shown = tab == OVERVIEW || tab == DETAILS || (tab == UPDATES && l.update_count) || (tab == DLCS && l.dlc_count);
        box->setVisibility(shown ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
        tab_bar->addView(box);
        this->tabs.push_back(box);
    }
    // L and R: the tab before and after, of those shown.
    auto step = [this](int by) {
        return [this, by](aurore::View*) {
            size_t at = this->current;
            for (size_t n = 0; n < this->tabs.size(); n++) {
                at = (at + this->tabs.size() + (size_t)by) % this->tabs.size();
                if (this->tabs[at]->getVisibility() == aurore::Visibility::VISIBLE) break;
            }
            klog::info("game", "tab {} chosen with {}", at, by < 0 ? "L" : "R");
            this->select(at, true);
            return true;
        };
    };
    this->getContentView()->registerAction("pulka/game/tab_previous"_i18n, aurore::BUTTON_LB, step(-1));
    this->getContentView()->registerAction("pulka/game/tab_next"_i18n, aurore::BUTTON_RB, step(1));
    // X: on the wishlist (Home shows it, the bell says when a server has
    // it), or off it. A game on the console has nothing to wish for.
    if (this->page.title_id && (!l.installed || wishlist::has(this->page.title_id))) {
        const uint64_t    game_id = this->page.title_id;
        const std::string name = this->page.name;
        auto hint = [game_id]() { return wishlist::has(game_id) ? "pulka/wishlist/remove"_i18n : "pulka/wishlist/add"_i18n; };
        this->getContentView()->registerAction(hint(), aurore::BUTTON_X, [this, game_id, name, hint](aurore::View*) {
            klog::info("game", "X: wishlist toggled for {:016X} (was {})", game_id, wishlist::has(game_id));
            wishlist::toggle(game_id, name);
            this->getContentView()->updateActionHint(aurore::BUTTON_X, hint());
            aurore::Application::getGlobalHintsUpdateEvent()->fire();
            return true;
        });
    }

    // Overview: everything missing and the base game, then the caller's.
    std::vector<ui::Choice> main = l.main;
    const game_stand::Known known = game_answer::known({ this->page.title_id, l, this->page.data, this->page.index });
    if (game_stand::can_play(known)) {
        // First when there is nothing to get, else after what gets it
        const auto at = game_stand::first(known) == game_stand::First::Get && !main.empty() ? main.begin() + 1 : main.begin();
        main.insert(at, ui::Choice("pulka/play/play"_i18n, [id = this->page.title_id, name = this->page.name]() { play_flow::play(id, name); }, "gamepad"));
    }
    if (known.queued) main.insert(main.begin(), ui::Choice("pulka/shore/in_downloads"_i18n, []() { ui::open_tab(tabs::downloads); }, "download"));
    main.insert(main.end(), l.more.begin(), l.more.end());
    this->add_lines(lines_box, main);
    // Where it is to be had: a chip a server (Details says what each has).
    const std::vector<library_flow::Source> sources = library_flow::sources(this->page.title_id);
    klog::debug("game", "{:016X}: {} source(s), {} main line(s), {} update line(s), {} DLC line(s)", this->page.title_id,
                sources.size(), main.size(), l.updates.size(), l.dlcs.size());
    if (!sources.empty()) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setAlignItems(aurore::AlignItems::CENTER);
        row->setMarginTop(14);
        aurore::Label* label = kit::label("pulka/game/sources"_i18n, 15, "cadran/text3");
        label->setMarginRight(12);
        label->setMarginBottom(6);
        row->addView(label);
        for (const library_flow::Source& src : sources)
            row->addView(chip(src.server, "server", "cadran/text2", "cadran/surf2"));
        kit::wrap(row);
        lines_box->addView(row);
    }

    // A game that is not installed yet, on a console where nothing patches signature checks: said before
    // anyone installs it (the game installs all the same). Not where nothing installs (a Switch 2).
    if (!l.installed && sys_capable(SysCap_Installer) && patches::status(ui::patch_report()) == patches::Status::None)
        lines_box->addView(status_card("pulka/game/no_sigpatches"_i18n, "pulka/game/no_sigpatches_body"_i18n, "alert",
                                       "cadran/amber", "cadran/amber_surf"));

    // Updates: the versions installed and newest, then the lines.
    if (l.update_count) {
        const std::string own = l.installed ? installed_flow::version_of(this->page.title_id) : "";
        std::string       line = own.empty() ? "" : aurore::getStr("pulka/game/version_installed", own);
        // As the game names it, its number for want of a name
        if (l.latest_version)
            line += (line.empty() ? "" : " · ") +
                    aurore::getStr("pulka/game/version_latest", l.latest_version_name.empty() ? std::to_string(l.latest_version) : l.latest_version_name);
        const bool behind = l.installed && l.installed_version < l.latest_version;
        if (!l.installed) updates->addView(status_card("pulka/game/not_installed"_i18n, line, "gamepad", "cadran/text2", "cadran/surf2"));
        else if (behind)
            updates->addView(status_card("pulka/library/update_available"_i18n, line, "download", "cadran/amber", "cadran/amber_surf"));
        else updates->addView(status_card("pulka/library/installed"_i18n, line, "check", "cadran/teal", "cadran/teal_soft"));
        this->add_lines(updates, l.updates);
    }
    // Add-ons: how many the console has, then the lines.
    if (l.dlc_count) {
        const std::string count = aurore::getStr("pulka/game/dlcs_installed", l.dlcs_installed, l.dlc_count);
        if (l.dlcs_installed == l.dlc_count)
            dlcs->addView(status_card(count, l.dlcs_size ? library_flow::size_text(l.dlcs_size) : "", "check", "cadran/teal", "cadran/teal_soft"));
        else
            dlcs->addView(status_card(count, l.dlcs_size ? library_flow::size_text(l.dlcs_size) : "", "plus",
                                      l.installed ? "cadran/amber" : "cadran/text2", l.installed ? "cadran/amber_surf" : "cadran/surf2"));
        this->add_lines(dlcs, l.dlcs);
    }
    this->select(OVERVIEW, false);
}

void GameActivity::select(size_t tab, bool focus)
{
    if (tab >= this->tabs.size()) return;
    klog::debug("game", "tab {} -> {}, focus {}", this->current, tab, focus);
    this->current = tab;
    for (size_t i = 0; i < this->tabs.size(); i++) {
        const bool on = i == tab;
        this->tabs[i]->setThemeColor("backgroundColor", on ? "cadran/teal_soft" : "cadran/surf2");
        if (auto* label = dynamic_cast<aurore::Label*>(this->tabs[i]->getChildren()[0]))
            label->setThemeColor("textColor", on ? "cadran/teal" : "cadran/text2");
        this->panes[i]->setVisibility(on ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    }
    if (focus) aurore::Application::giveFocus(this->tabs[tab]);
}

// The lines in a card, as the sheet had them: A runs one, the page gone
// first.
void GameActivity::add_lines(aurore::Box* pane, const std::vector<ui::Choice>& given)
{
    const std::vector<ui::Choice> lines = safe_sheet::ordered(given);   // the first has the focus: never one that deletes
    if (lines.empty()) {
        klog::debug("game", "no lines for this pane");
        return;
    }
    klog::debug("game", "{} line(s) in a pane", lines.size());
    auto*       holder = new aurore::Box(aurore::Axis::COLUMN);
    holder->setAlignItems(aurore::AlignItems::STRETCH);
    pane->addView(holder);
    aurore::Box* card = cadran::List::rows_in(holder);
    for (const ui::Choice& c : lines) {
        auto* cell = new aurore::DetailCell();
        cell->setText(c.label);
        cell->setDetailText(c.detail);
        card->addView(cell);
        cadran::List::row(cell, c.icon);
        cell->detail->setSingleLine(true);
        cell->detail->setVisibility(c.detail.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
        const char* tint = c.tone == ui::Choice::Tone::ON     ? "cadran/teal"
                         : c.tone == ui::Choice::Tone::WARN   ? "cadran/amber"
                         : c.tone == ui::Choice::Tone::DANGER ? "cadran/coral"
                                                              : nullptr;
        cell->detail->setThemeColor("textColor", tint ? tint : "cadran/text2");
        if (c.tone == ui::Choice::Tone::DANGER) cell->title->setThemeColor("textColor", "cadran/coral");
        if (tint && c.icon)
            cadran::List::recolor_icon(cell, nullptr, tint,
                                       c.tone == ui::Choice::Tone::DANGER ? "cadran/coral_soft"
                                       : c.tone == ui::Choice::Tone::WARN ? "cadran/amber_surf"
                                                                          : "cadran/teal_soft");
        const std::function<void()> run = c.run;
        const std::string label = c.label;
        cell->registerClickAction([run, label](aurore::View*) {
            klog::info("game", "A: line \"{}\" chosen", label);
            aurore::Application::popActivity(aurore::TransitionAnimation::FADE, [run]() {
                if (run) aurore::sync(run);
            });
            return true;
        });
    }
}

void GameActivity::show_details(std::shared_ptr<const titledb::Details> d)
{
    this->details = d;
    klog::debug("game", "Nlib details in: name {} byte(s), intro {} byte(s)", d->name.size(), d->intro.size());
    // Its name, for a game known only by its title id.
    if (!d->name.empty() && this->page.name == title_id::text(this->page.title_id)) {
        this->title->setText(d->name);
        if (auto* applet = dynamic_cast<aurore::AppletFrame*>(this->getContentView())) applet->setTitle(d->name);
    }
    source->setVisibility(aurore::Visibility::VISIBLE);
    this->show_about();
    this->show_chips();
    this->fill_details_tab();
    this->show_banner();
}

// Its wide picture, from the sources in the user's order (game_parts::banner_of); asked again when the
// server's changes, or once Nlib API's details came.
void GameActivity::show_banner()
{
    const std::string& url = this->sheet.banner_url;
    const std::string  key = url + (this->details ? "+" : "");
    if (key == this->banner_asked) return;
    this->banner_asked = key;
    const int now = ++this->banner_turn;
    ui::Weak  weak(this->alive);
    game_parts::banner_of(library::base_of(this->page.title_id), url, [this, weak, now](const library_icons::Picture& p) {
        const ui::Alive held = weak.lock();
        if (!held || !*held || now != this->banner_turn || !library_icons::show(banner, p)) return;
        banner->setVisibility(aurore::Visibility::VISIBLE);
        this->over_banner();
    });
}

library::About GameActivity::about_now() const
{
    library::Told told;
    if (this->details) {
        told.intro = this->details->intro;
        told.description = this->details->description;
        for (int n = 1; n <= this->details->screens; n++)
            told.screenshots.push_back(titledb::nlib_screen_url(library::base_of(this->page.title_id), n));
    }
    return library::about_of(told, this->sheet, info_prefs::now());
}

namespace
{
void say(aurore::Label* label, const std::string& text)
{
    label->setText(text);
    label->setVisibility(text.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
}
}   // namespace

// The introduction and the description: Nlib API's (in the player's language) or
// its server's, in the user's order (library/about), the server's with who wrote
// it; a credited text Nlib API's introduction displaced is under About.
void GameActivity::show_about()
{
    const library::About a = this->about_now();
    say(intro, a.intro);
    say(intro_credit, a.intro_served ? credit_line(this->sheet, "summary") : "");
    say(summary, a.summary);
    say(summary_credit, a.summary.empty() ? "" : credit_line(this->sheet, "summary"));
    say(description, a.description);
    say(description_credit, a.description_served ? credit_line(this->sheet, "description") : "");
    about_header->setVisibility(a.summary.empty() && a.description.empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
    klog::debug("game", "about: intro served {}, summary beside {}, description served {}", a.intro_served, !a.summary.empty(),
                a.description_served);
    this->show_shots();
    this->show_others();
}

void GameActivity::show_shots()
{
    const library::About a = this->about_now();
    if (a.screenshots != this->shots) this->add_screens(a.screenshots, !a.screenshots_served);
    say(screens_credit, a.screenshots_served && !a.screenshots.empty() ? credit_line(this->sheet, "screenshots") : "");
}

// Its other editions, its series, the games most like it, then more of its
// publisher and of its first genre, from the caller.
void GameActivity::show_others()
{
    const library::Facts f = nlib_flow::facts(this->page.title_id);
    const std::string    publisher = f.publisher;
    const std::vector<std::string> genres = f.categories;
    const auto genre = std::ranges::find_if(genres, [](const std::string& g) { return g != "Other"; });
    std::string from = publisher + "|" + (genre == genres.end() ? "" : *genre);
    for (const uint64_t id : this->sheet.similar) from += "," + std::to_string(id);
    if (from == this->others_of) return;
    this->others_of = from;
    // The pictures still coming for the old rows find them gone.
    *this->others_alive = false;
    this->others_alive = ui::make_alive();
    this->leave(others_box);
    others_box->clearViews(true);
    if (this->page.editions) this->add_others("pulka/game/editions"_i18n, this->page.editions());
    if (this->page.series) this->add_others("pulka/game/same_series"_i18n, this->page.series());
    if (this->page.similar) this->add_others("pulka/game/similar"_i18n, this->page.similar(this->sheet.similar));
    if (this->page.by_publisher && !publisher.empty())
        this->add_others(aurore::getStr("pulka/game/more_publisher", publisher), this->page.by_publisher(publisher));
    if (this->page.by_genre && genre != genres.end())
        this->add_others(aurore::getStr("pulka/game/more_genre", nlib_flow::genre_name(*genre)), this->page.by_genre(*genre));
}

// The focus out of what is about to be made again, onto its tab.
void GameActivity::leave(aurore::View* box)
{
    for (aurore::View* at = aurore::Application::getCurrentFocus(); at; at = at->getParent())
        if (at == box) return aurore::Application::giveFocus(this->tabs[this->current]);
}

void GameActivity::take_sheet(const library::Sheet& fresh)
{
    if (fresh == this->sheet) return;
    klog::debug("game", "{:016X}: its sheet changed", this->page.title_id);
    this->sheet = fresh;
    this->show_about();
    this->show_chips();
    this->fill_details_tab();
    this->show_banner();
}

void GameActivity::over_banner()
{
    head->setPositionType(aurore::PositionType::ABSOLUTE);
    head->setPositionLeft(28);
    head->setPositionRight(28);
    head->setPositionBottom(22);
}

// Publisher · developer · year on top; its genres, how many play, the
// language Pulka speaks when the game has it, a demo, as chips.
void GameActivity::show_chips()
{
    const library::Facts f = nlib_flow::facts(this->page.title_id);
    std::string          line = f.publisher;
    if (!f.developer.empty() && f.developer != f.publisher) line += (line.empty() ? "" : " · ") + f.developer;
    if (f.release_date) line += (line.empty() ? "" : " · ") + std::to_string(f.release_date / 10000);
    if (!line.empty()) {
        this->meta->setText(line);
        this->meta->setVisibility(aurore::Visibility::VISIBLE);
    }
    this->chips->clearViews(true);
    auto add = [this](const std::string& text, const char* icon_name, const char* ink, const char* tint) {
        this->chips->addView(chip(text, icon_name, ink, tint));
    };
    for (const std::string& g : f.categories)
        if (g != "Other") add(nlib_flow::genre_name(g), "tag", "cadran/teal", "cadran/teal_soft");
    if (f.players == 1) add("pulka/game/players_one"_i18n, "user", "cadran/text2", "cadran/surf2");
    else if (f.players > 1)
        add(aurore::getStr("pulka/game/players_many", f.players), "user", "cadran/text2", "cadran/surf2");
    const std::string own = titledb::nlib_language(live_prefs::locale());
    if (std::ranges::contains(f.languages, own))
        add("pulka/game/language_chip"_i18n, "language", "cadran/text2", "cadran/surf2");
    // Its score, tinted by how good it is: what one looks for before installing.
    if (const int score = score_of(this->page.title_id, this->sheet)) {
        add(aurore::getStr("pulka/game/critics_score", score), "sparkle", score_ink(score), score_tint(score));
    }
    if (f.demo) add("pulka/game/demo"_i18n, "flag", "cadran/amber", "cadran/amber_surf");
    kit::wrap(this->chips);
    this->chips->setVisibility(this->chips->getChildren().empty() ? aurore::Visibility::GONE : aurore::Visibility::VISIBLE);
}

// Details: its facts in titled sections (the game, what is said of it, where
// the console stands, where it is to be had, its ids), its eShop page as a
// QR code. A section with nothing to say is left out.
void GameActivity::fill_details_tab()
{
    perf::Timed timed("Game details list");   // the diagnostic report's timings
    this->leave(facts);
    facts->clearViews(true);
    klog::debug("game", "filling the details tab of {:016X}", this->page.title_id);
    const library::Facts           f = nlib_flow::facts(this->page.title_id);
    const library_flow::GameLines& l = this->page.lines;
    const bool                     atlas = info_prefs::uses(info_order::Source::Atlas);
    const library::GameSignals*    sig = atlas ? popular_flow::signals()->find(this->page.title_id) : nullptr;
    // A row: its name and value; what A on it browses the Catalogue by ("publisher", "genre",
    // "series", "theme"), with the label and the filter's word of each of its values.
    struct Row
    {
        std::string                                      name, value, key;
        std::vector<std::pair<std::string, std::string>> picks;
        std::string                                      link;   // A shows it as a QR code, for a phone
        Row(std::string n, std::string v, std::string k = "", std::vector<std::pair<std::string, std::string>> p = {})
            : name(std::move(n)), value(std::move(v)), key(std::move(k)), picks(std::move(p))
        {
        }
        static Row linked(std::string n, std::string v, std::string url)
        {
            Row r(std::move(n), std::move(v));
            r.link = std::move(url);
            return r;
        }
    };
    using Rows = std::vector<Row>;
    // The Catalogue opened on the games that share a publisher, a genre, a series, a theme.
    const bool can_browse = !lantern_kit::load_servers().empty();
    auto       browse = [](const std::string& key, const std::string& word) {
        library::Filter filter;
        if (key == "publisher") filter.publisher = word;
        else if (key == "genre") filter.genre = word;
        else if (key == "series") filter.series = word;
        else if (key == "theme") filter.theme = word;
        aurore::Application::popActivity(aurore::TransitionAnimation::FADE,
                                         [filter]() { aurore::sync([filter]() { CatalogueTab::browse(filter); }); });
    };
    // Two columns: the sections on the left, what is looked up elsewhere (the age rating, the
    // eShop page as a QR code) on the right.
    auto* columns = new aurore::Box(aurore::Axis::ROW);
    columns->setAlignItems(aurore::AlignItems::FLEX_START);
    facts->addView(columns);
    auto* left = new aurore::Box(aurore::Axis::COLUMN);
    left->setGrow(1);
    left->setShrink(1);
    left->setAlignItems(aurore::AlignItems::STRETCH);
    columns->addView(left);
    bool first = true;
    // A section: its title, its rows in a card, then what `extra` holds (chips).
    auto section = [&](const std::string& name_, const Rows& rows, const std::vector<aurore::Box*>& extra = {}) {
        const bool any = std::ranges::any_of(rows, [](const Row& r) { return !r.value.empty(); });
        if (!any && extra.empty()) return;
        auto* header = new aurore::Header();
        header->setTitle(name_);
        header->setMarginTop(first ? 0 : 24);
        header->setMarginBottom(8);
        first = false;
        left->addView(header);
        cadran::List::section(header);
        auto* box = new aurore::Box(aurore::Axis::COLUMN);
        box->setAlignItems(aurore::AlignItems::STRETCH);
        left->addView(box);
        if (any) {
            aurore::Box* card = cadran::List::rows_in(box);
            for (const Row& r : rows) {
                aurore::DetailCell* cell = fact(card, r.name, r.value);
                if (cell && !r.link.empty()) {
                    cell->detail->setThemeColor("textColor", "cadran/teal");
                    cell->registerClickAction([name = r.name, url = r.link](aurore::View*) {
                        show_link(name, url);
                        return true;
                    });
                }
                if (!cell || !can_browse || r.picks.empty()) continue;
                // A on it: the Catalogue by its value, or by the one picked among several.
                cell->detail->setThemeColor("textColor", "cadran/teal");
                const std::string key = r.key, row_name = r.name;
                const auto        picks = r.picks;
                cell->registerClickAction(
                    [this, browse, key, row_name, picks](aurore::View*) {
                        if (picks.size() == 1) {
                            browse(key, picks[0].second);
                            return true;
                        }
                        std::vector<std::string> labels;
                        for (const auto& p : picks) labels.push_back(p.first);
                        ui::pick(row_name, labels, 0, ui::guarded(this->alive, [browse, key, picks](int i) {
                                     if (i >= 0 && i < (int)picks.size()) browse(key, picks[i].second);
                                 }));
                        return true;
                    });
            }
        }
        for (aurore::Box* e : extra) box->addView(e);
    };
    auto join = [](const std::vector<std::string>& items, auto&& name) {
        std::string out;
        for (const std::string& i : items) out += (out.empty() ? "" : ", ") + name(i);
        return out;
    };
    auto traits = [](const std::vector<library::Trait>& items) {
        std::string out;
        for (const library::Trait& t : items)
            if (!t.label.empty()) out += (out.empty() ? "" : ", ") + t.label;
        return out;
    };

    // The game: who made it, when, what kind; its languages and age rating as chips.
    Rows game;
    game.emplace_back("pulka/game/publisher"_i18n, f.publisher, "publisher",
                      std::vector<std::pair<std::string, std::string>>(f.publisher.empty() ? 0 : 1, {f.publisher, f.publisher}));
    game.emplace_back("pulka/game/developer"_i18n, f.developer);
    game.emplace_back("pulka/game/released"_i18n, date_text(f.release_date));
    game.emplace_back("pulka/game/added"_i18n, since_day(l.first_seen));
    std::vector<std::pair<std::string, std::string>> genre_picks;
    for (const std::string& g : f.categories) genre_picks.emplace_back(nlib_flow::genre_name(g), g);
    game.emplace_back("pulka/game/genres"_i18n, join(f.categories, [](const std::string& g) { return nlib_flow::genre_name(g); }),
                      "genre", genre_picks);
    // Its series (Atlas, from Wikidata) and its IGDB themes, by their English names.
    if (sig) {
        auto picks_of = [](const std::vector<library::Trait>& items) {
            std::vector<std::pair<std::string, std::string>> out;
            for (const library::Trait& t : items)
                if (!t.label.empty()) out.emplace_back(t.label, t.label);
            return out;
        };
        game.emplace_back("pulka/game/series"_i18n, traits(sig->series), "series", picks_of(sig->series));
        game.emplace_back("pulka/game/themes"_i18n, traits(sig->themes), "theme", picks_of(sig->themes));
    }
    if (f.players) game.emplace_back("pulka/game/players"_i18n, std::to_string(f.players));
    // The servers' stores or Atlas', whichever the user put first and has some.
    const uint8_t atlas_stores = atlas ? popular_flow::also()->of(library::base_of(this->page.title_id)) : uint8_t{ 0 };
    const bool    atlas_first = info_prefs::before(info_order::Kind::Rank, info_order::Source::Atlas, info_order::Source::Server);
    const bool    server_stores = !this->sheet.also_on.empty() && !(atlas_first && atlas_stores);
    if (atlas_stores && !server_stores)
        game.emplace_back("pulka/game/also_on"_i18n, library::store_names(atlas_stores));
    if (f.demo) game.emplace_back("pulka/game/demo"_i18n, "pulka/game/yes"_i18n);
    std::vector<aurore::Box*> pill_rows;
    if (!f.languages.empty()) {
        const std::string  own = titledb::nlib_language(live_prefs::locale());
        std::vector<Pill> pills;
        for (const std::string& code : f.languages) pills.push_back({language_name(code), code == own});
        std::ranges::stable_partition(pills, [](const Pill& p) { return p.on; });   // the one Pulka speaks first
        pill_rows.push_back(chip_block("pulka/game/languages"_i18n, pills, "cadran/text2", "cadran/surf2"));
    }
    section("pulka/game/section_game"_i18n, game, pill_rows);

    // What is said of it, as tiles: critics (Atlas, from Wikidata: OpenCritic's mostly), IGDB's
    // players from enough of them, Steam's, and where it stands among the games Atlas scores.
    std::vector<aurore::Box*> tiles;
    auto tile = [&](int score, const std::string& value, const std::string& caption, const std::string& sub) {
        tiles.push_back(score_tile(value, caption, sub, score_ink(score), score_tint(score)));
    };
    // Its server's scores or Atlas', whichever the user put first and has some.
    const library::Renown renown = atlas ? popular_flow::of(this->page.title_id) : library::Renown{};
    const bool atlas_scores = renown.critics || (sig && (sig->igdb.count >= PLAYERS_TRUSTED || sig->steam.positive + sig->steam.negative));
    const bool server_scores = !this->sheet.scores.empty() && !(atlas_first && atlas_scores);
    for (const library::Score& score : server_scores ? this->sheet.scores : std::vector<library::Score>{}) {
        const bool        steam = score.source == "Steam";
        const std::string sub = !score.count ? (score.players ? "pulka/game/players_rating"_i18n : "pulka/game/critics"_i18n)
                                : steam      ? aurore::getStr("pulka/game/tile_reviews", library_flow::count_text(score.count))
                                             : aurore::getStr("pulka/game/tile_ratings", library_flow::count_text(score.count));
        tile(score.score, steam ? std::format("{} %", score.score) : aurore::getStr("pulka/game/critics_score", score.score),
             score.source, sub);
    }
    if (!server_scores) {
        if (const int critics = renown.critics)
            tile(critics, aurore::getStr("pulka/game/critics_score", critics), "pulka/game/critics"_i18n, "");
        if (sig && sig->igdb.count >= PLAYERS_TRUSTED)
            tile((int)sig->igdb.rating, aurore::getStr("pulka/game/critics_score", (int)sig->igdb.rating),
                 "pulka/game/players_rating"_i18n, aurore::getStr("pulka/game/tile_ratings", library_flow::count_text(sig->igdb.count)));
        if (sig) {
            const uint64_t votes = sig->steam.positive + sig->steam.negative;
            if (votes) {
                const int share = (int)(sig->steam.positive * 100 / votes);
                tile(share, std::format("{} %", share), "pulka/game/steam"_i18n, aurore::getStr("pulka/game/tile_reviews", library_flow::count_text(votes)));
            }
        }
    }
    if (const auto& p = this->sheet.popularity; p && !(atlas_first && renown.score > 0)) {
        tiles.push_back(score_tile(aurore::getStr("pulka/game/critics_score", p->score), "pulka/game/popularity"_i18n,
                                   p->trend > 0 ? aurore::getStr("pulka/game/trend_up", p->trend) : "", "cadran/text2", "cadran/surf2"));
    } else if (renown.score > 0) {
        const int below = popular_flow::share_below(renown.score);
        tiles.push_back(score_tile(std::format("{} %", below), "pulka/game/renown_rank"_i18n, "pulka/game/tile_renown"_i18n,
                                   "cadran/text2", "cadran/surf2"));
    }
    // Its place in the servers' own charts.
    for (const charts_flow::Place& p : charts_flow::places_of(this->page.title_id))
        tiles.push_back(score_tile(aurore::getStr("pulka/charts/place", p.number), p.title, p.source, "cadran/teal", "cadran/teal_soft"));
    std::vector<aurore::Box*> tile_rows;
    if (!tiles.empty()) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        for (aurore::Box* t : tiles) row->addView(t);
        kit::wrap(row);
        tile_rows.push_back(row);
    }
    section("pulka/game/section_reviews"_i18n, {}, tile_rows);


    // The console: what it has of it, how much it played it (core/play).
    Rows console;
    if (const std::string own = l.installed ? installed_flow::version_of(this->page.title_id) : ""; !own.empty())
        console.emplace_back("pulka/game/installed"_i18n, aurore::getStr("pulka/installed/version", own));
    if (const auto games = installed_flow::games())
        for (const installed_flow::Game& g : *games) {
            if (g.game.id != this->page.title_id || !g.play_s) continue;
            std::string played = installed_flow::play_text(g.play_s);
            played += " · " + (g.launches == 1 ? "pulka/game/launches_one"_i18n : aurore::getStr("pulka/game/launches", g.launches));
            console.emplace_back("pulka/game/play_time"_i18n, played);
            console.emplace_back("pulka/game/last_played"_i18n, since_text(g.last_played));
            break;
        }
    // The room it takes beside the room the console has (what an install would use).
    std::vector<aurore::Box*> bars;
    if (const uint64_t need = l.base_size + l.updates_size + l.dlcs_size) {
        const installed_flow::Space space = installed_flow::space();
        const bool                  over = space.known && need > space.free;
        const std::string           caption =
            !space.known ? aurore::getStr("pulka/game/space_need", library_flow::size_text(need))
            : over       ? aurore::getStr("pulka/game/space_over", library_flow::size_text(need), library_flow::size_text(space.free))
                         : aurore::getStr("pulka/game/space_fits", library_flow::size_text(need), library_flow::size_text(space.free));
        bars.push_back(size_bar({{"pulka/game/size_base"_i18n, l.base_size, "cadran/teal"},
                                 {"pulka/game/size_updates"_i18n, l.updates_size, "cadran/blue"},
                                 {"pulka/game/size_dlcs"_i18n, l.dlcs_size, "cadran/violet"}},
                                space.known ? space.free : 0, caption, over ? "cadran/coral" : "cadran/text3"));
    }
    section("pulka/game/section_console"_i18n, console, bars);

    // The servers that have it, each with what it has of it.
    Rows servers;
    for (const library_flow::Source& src : library_flow::sources(this->page.title_id)) servers.emplace_back(src.server, src.what);
    section("pulka/game/sources"_i18n, servers);

    // The other stores, then who the sheet's texts and pictures come from: A shows an address, for a phone.
    Rows stores;
    for (const library::Shop& store : server_stores ? this->sheet.also_on : std::vector<library::Shop>{})
        stores.push_back(Row::linked(store.name, store.url.empty() ? "pulka/game/yes"_i18n : library::short_address(store.url), store.url));
    section("pulka/game/also_on"_i18n, stores);
    Rows credited;
    for (const library::Credit& c : this->sheet.credits) {
        std::string value = c.source;
        if (!c.license.empty()) value += " \u00B7 " + library::license_words(c.license);
        credited.push_back(Row::linked(about_word(c.about), value, c.url));
    }
    section("pulka/game/section_sources"_i18n, credited);

    // Its ids, last: for whoever looks it up elsewhere.
    Rows ids;
    if (this->page.title_id) ids.emplace_back("pulka/game/title_id"_i18n, title_id::text(this->page.title_id));
    if (f.nsu_id) ids.emplace_back("pulka/game/eshop_id"_i18n, std::to_string(f.nsu_id));
    section("pulka/game/section_ids"_i18n, ids);

    // The right column: its eShop page as a QR code, its age rating as chips (nothing, no column).
    // Atlas' dates.json has the page in this language's eShop, else Nlib API's id.
    const auto        release = release_of(this->page.title_id);
    const std::string shop = release && !release->url.empty() ? release->url : f.nsu_id ? eshop_url(f.nsu_id) : std::string();
    if (!shop.empty() || !f.rating.empty()) {
        auto* right = new aurore::Box(aurore::Axis::COLUMN);
        right->setWidth(280);
        right->setShrink(0);
        right->setMarginLeft(24);
        right->setAlignItems(aurore::AlignItems::STRETCH);
        columns->addView(right);
        if (!shop.empty())
            right->addView(kit::qr(shop, 200, "pulka/game/eshop"_i18n, "pulka/game/eshop_caption"_i18n));
        if (!f.rating.empty()) {
            std::vector<Pill> pills;
            for (const std::string& r : f.rating) pills.push_back({r, false});
            right->addView(chip_block("pulka/game/rating"_i18n, pills, "cadran/amber", "cadran/amber_surf"));
        }
    }
}

// Its screenshots, three a row: each a tile that A shows on the whole
// screen; the tiles there at once, their pictures as they come.
void GameActivity::add_screens(const std::vector<std::string>& urls, bool nlib)
{
    this->shots = urls;
    *this->shots_alive = false;
    this->shots_alive = ui::make_alive();
    this->leave(screens_box);
    screens_box->clearViews(true);
    const int count = (int)urls.size();
    screens_header->setVisibility(count ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
    if (!count) return;
    klog::debug("game", "{} screenshot(s) of {:016X}, from {}", count, this->page.title_id, nlib ? "Nlib" : "its server");
    aurore::Box* row = nullptr;
    for (int n = 1; n <= count; n++) {
        if (!row || (int)row->getChildren().size() >= SHOTS_PER_ROW) {
            row = new aurore::Box(aurore::Axis::ROW);
            row->setMarginBottom(16);
            screens_box->addView(row);
        }
        auto* tile = new aurore::Box(aurore::Axis::ROW);
        tile->setWidth(SHOT_W);
        tile->setHeight(SHOT_H);
        tile->setMarginRight(16);
        tile->setCornerRadius(10);
        tile->setHighlightCornerRadius(12);
        tile->setThemeColor("backgroundColor", "cadran/well");
        tile->setAlignItems(aurore::AlignItems::CENTER);
        tile->setJustifyContent(aurore::JustifyContent::CENTER);
        tile->setFocusable(true);
        auto* image = new aurore::Image();
        image->setWidth(SHOT_W);
        image->setHeight(SHOT_H);
        image->setCornerRadius(10);
        image->setScalingType(aurore::ImageScalingType::FIT);
        tile->addView(image);
        tile->registerClickAction([urls, count, n](aurore::View*) {
            klog::info("game", "A: screenshot {}/{} opened", n, count);
            aurore::Application::pushActivity(new ShotActivity(urls, n), aurore::TransitionAnimation::FADE);
            return true;
        });
        row->addView(tile);
        ui::Weak weak(this->shots_alive);
        library_icons::picture(urls[(size_t)n - 1], SHOT_W, SHOT_H, [weak, image](const library_icons::Picture& p) {
            const ui::Alive held = weak.lock();
            if (held && *held) library_icons::show(image, p);
        });
    }
}

// A row of more games like it, scrolled sideways: each a cover that A
// opens.
void GameActivity::add_others(const std::string& title_text, std::vector<Other> others)
{
    if (others.empty()) return;
    klog::debug("game", "\"{}\": {} similar game(s), showing at most {}", title_text, others.size(), MAX_OTHERS);
    if (others.size() > MAX_OTHERS) others.resize(MAX_OTHERS);
    auto* header = new aurore::Header();
    header->setTitle(title_text);
    header->setMarginTop(24);
    header->setMarginBottom(8);
    others_box->addView(header);
    cadran::List::section(header);
    auto* frame = new aurore::HScrollingFrame();
    frame->setHeight(GameTile::HEIGHT);
    frame->setScrollingBehavior(aurore::ScrollingBehavior::CENTERED);   // a cover a press
    auto* row = new aurore::Box(aurore::Axis::ROW);
    frame->addView(row);
    others_box->addView(frame);
    for (Other& o : others) {
        auto* tile = new GameTile();
        tile->set_name(o.name);
        tile->set_detail("");
        const std::function<void()> open = o.open;
        tile->registerClickAction([open](aurore::View*) {
            klog::info("game", "A: similar game opened");
            if (open) open();
            return true;
        });
        row->addView(tile);
        if (o.icon) {
            ui::Weak weak(this->others_alive);
            o.icon([weak, tile](const library_icons::Picture& p) {
                const ui::Alive held = weak.lock();
                if (held && *held && p) tile->set_icon(p->rgba.data(), p->width, p->height);
            });
        }
    }
}
