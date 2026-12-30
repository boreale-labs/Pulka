// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "tab/downloads_tab.hpp"

#include "core/led.h"

#include <algorithm>
#include <format>

#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/ui/format_text.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/sheet_flow.hpp"
#include "action/download_actions.hpp"
#include "action/download_flow.hpp"
#include "action/download_tips.hpp"
#include "action/installed_flow.hpp"
#include "action/progress_dialog.hpp"
#include "action/space_logic.hpp"
#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "titledb/nlib.hpp"
#include "ui/ui.hpp"
#include "view/game_parts.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "util/title_id.hpp"
#include "view/banner_card.hpp"
#include "view/cover_placeholder.hpp"

using namespace aurore::literals;

namespace
{
constexpr float ICON = 72;

}   // namespace

DownloadsTab::DownloadsTab()
    : TabBase("xml/tab/downloads.xml", false)
{
    cadran::kit::Empty empty = cadran::kit::empty("download");
    empty.title->setText("pulka/downloads/empty_title"_i18n);
    empty.text->setText("pulka/downloads/empty_text"_i18n);
    empty_box->addView(empty.box);
    klog::debug("downloads", "downloads tab built");

    this->listener = download_flow::listen(ui::guarded(this->alive, [this]() {
        klog::verbose("downloads", "queue changed, tab shown {}", this->shown());
        if (this->shown()) this->update();
    }));
}

DownloadsTab::~DownloadsTab()
{
    klog::debug("downloads", "downloads tab deleted");
    download_flow::unlisten(this->listener);
}

void DownloadsTab::willAppear(bool resetState)
{
    TabBase::willAppear(resetState);
    led_ack();
}

void DownloadsTab::refresh()
{
    perf::Timed timed("Downloads refresh");   // the diagnostic report's timings
    download_flow::show_pill();
    this->update();
}

aurore::View* DownloadsTab::create()
{
    return new DownloadsTab();
}

void DownloadsTab::set_hints()
{
    const auto& jobs = download_flow::jobs();
    const bool  any_paused = std::any_of(jobs.begin(), jobs.end(), [](const download::Job& j) { return j.state == download::State::Paused; });
    const bool  any_done = std::any_of(jobs.begin(), jobs.end(), [](const download::Job& j) { return j.state == download::State::Done; });
    const bool  any_active = download::pending(jobs) > (size_t)std::count_if(jobs.begin(), jobs.end(), [](const download::Job& j) {
                                return j.state == download::State::Paused;
                            });
    aurore::View* root = this;
    const std::string x_hint = any_active ? "pulka/downloads/pause_all"_i18n : any_paused ? "pulka/downloads/resume_all"_i18n : "";
    klog::verbose("downloads", "hints: {} job(s), active {}, paused {}, done {}", jobs.size(), any_active, any_paused, any_done);
    root->registerAction(x_hint, aurore::BUTTON_X, [](aurore::View*) {
                             const auto& all = download_flow::jobs();
                             const bool  active = std::any_of(all.begin(), all.end(), [](const download::Job& j) {
                                 return j.state == download::State::Waiting || j.state == download::State::Running;
                             });
                             klog::info("downloads", "X: {}", active ? "pause all" : "resume all");
                             if (active) download_flow::pause_all();
                             else download_flow::resume_all();
                             return true;
                         }, x_hint.empty());
    root->registerAction("pulka/downloads/clear"_i18n, keys::CLEAR, [](aurore::View*) {
        klog::info("downloads", "ZL: clear finished downloads");
        download_flow::ask_clear_finished();
        return true;
    }, !any_done);
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
}

void DownloadsTab::update()
{
    perf::Timed timed("Downloads list");   // the diagnostic report's timings
    const auto& jobs = download_flow::jobs();
    const auto  groups = download::groups(jobs);
    bool        same = groups.size() == this->rows.size();
    for (size_t i = 0; same && i < groups.size(); i++) {
        same = groups[i].jobs.size() == this->rows[i].ids.size();
        for (size_t k = 0; same && k < groups[i].jobs.size(); k++) same = jobs[groups[i].jobs[k]].id == this->rows[i].ids[k];
    }
    if (!same) {
        klog::debug("downloads", "list rebuilt: {} job(s) in {} game(s), was {} row(s)", jobs.size(), groups.size(), this->rows.size());
        // The focus moves off the cards first (to the rail): they are made
        // again, and it comes back to the first one.
        bool on_cards = false;
        for (aurore::View* v = aurore::Application::getCurrentFocus(); v; v = v->getParent()) on_cards |= v == list;
        if (on_cards) {
            for (aurore::View* v = this; v; v = v->getParent())
                if (aurore::View* rail = v->getView("aurore/tab_frame/sidebar")) {
                    aurore::Application::giveFocus(rail);
                    break;
                }
        }
        list->clearViews(true);
        this->rows.clear();
        this->generation++;
        for (const download::Group& g : groups) {
            Row r;
            for (size_t i : g.jobs) r.ids.push_back(jobs[i].id);
            r.card = cadran::kit::card(true, false);
            r.card->setAxis(aurore::Axis::ROW);
            r.card->setAlignItems(aurore::AlignItems::CENTER);
            r.card->setPadding(16, 24, 16, 16);
            r.card->setMarginBottom(12);
            // The game's banner behind its right half, once it came.
            auto* backdrop = new BannerBackdrop();
            backdrop->setPositionTop(0);
            backdrop->setPositionBottom(0);
            backdrop->setPositionRight(0);
            backdrop->setWidthPercentage(55);
            r.card->addView(backdrop);
            r.backdrop = backdrop;
            // The game's icon, on the well until (and unless) the cache has it.
            auto* cover = new aurore::Box(aurore::Axis::ROW);
            cover->setWidth(ICON);
            cover->setHeight(ICON);
            cover->setShrink(0);
            cover->setCornerRadius(cadran::kit::RADIUS_ICON);
            cover->setThemeColor("backgroundColor", "cadran/well");
            cover->setAlignItems(aurore::AlignItems::CENTER);
            cover->setJustifyContent(aurore::JustifyContent::CENTER);
            cover->setMarginRight(20);
            cover->addView(new CoverPlaceholder(ICON, 36, cadran::kit::RADIUS_ICON));
            r.icon = new aurore::Image();
            r.icon->setWidth(ICON);
            r.icon->setHeight(ICON);
            r.icon->setCornerRadius(cadran::kit::RADIUS_ICON);
            r.icon->setScalingType(aurore::ImageScalingType::FIT);
            r.icon->setVisibility(aurore::Visibility::GONE);
            cover->addView(r.icon);
            r.card->addView(cover);
            auto* text = new aurore::Box(aurore::Axis::COLUMN);
            text->setGrow(1.0f);
            text->setWidth(0);
            r.name = cadran::kit::label(g.game, cadran::kit::TEXT_BODY);
            r.name->setSingleLine(true);
            text->addView(r.name);
            r.state = cadran::kit::label(" ", cadran::kit::TEXT_NOTE, "cadran/text3");
            r.state->setSingleLine(true);
            r.state->setMarginTop(6);
            text->addView(r.state);
            r.tip = cadran::kit::label(" ", cadran::kit::TEXT_NOTE, "cadran/text2");
            r.tip->setSingleLine(true);
            r.tip->setMarginTop(4);
            text->addView(r.tip);
            r.timeline = new Timeline();
            r.timeline->setMarginTop(10);
            text->addView(r.timeline);
            r.card->addView(text);
            const std::vector<std::string> ids = r.ids;
            r.card->registerClickAction([ids](aurore::View*) {
                klog::info("downloads", "A: download of {} package(s) chosen", ids.size());
                download_actions::open_game(ids);
                return true;
            });
            list->addView(r.card);
            const size_t at = this->rows.size();
            const int    gen = this->generation;
            // The cache's (a cover shown before), else the title database's.
            const uint64_t game_id = g.jobs.empty() ? 0 : jobs[g.jobs.front()].game_id;
            auto           shown = ui::guarded(this->alive, [this, at, gen](const library_icons::Picture& p) {
                if (gen != this->generation || at >= this->rows.size()) return;
                Row& row = this->rows[at];
                if (!library_icons::show(row.icon, p)) return;
                row.icon->setVisibility(aurore::Visibility::VISIBLE);
                row.icon->getParent()->getChildren()[0]->setVisibility(aurore::Visibility::GONE);
            });
            library_icons::cached(g.icon_url, [shown, game_id](const library_icons::Picture& p) {
                if (p || !game_id) shown(p);
                else library_icons::local(game_id, shown);
            });
            if (game_id)
                game_parts::banner_of(library::base_of(game_id), sheet_flow::kept(game_id).banner_url,
                                       ui::guarded(this->alive, [this, at, gen](const library_icons::Picture& p) {
                                           if (p && gen == this->generation && at < this->rows.size())
                                               this->rows[at].backdrop->set_picture(p->rgba.data(), p->width, p->height);
                                       }));
            this->rows.push_back(r);
        }
        if (!this->rows.empty() && (on_cards || !aurore::Application::getCurrentFocus()->isFocusable()))
            aurore::Application::giveFocus(this->rows.front().card);
    }
    ui::set_visible(empty_box, jobs.empty());
    for (Row& r : this->rows) this->fill(r);
    this->set_hints();
}

void DownloadsTab::fill(Row& row)
{
    const auto& jobs = download_flow::jobs();
    download::Group g;
    uint64_t        size = 0;
    for (const std::string& job_id : row.ids)
        for (size_t i = 0; i < jobs.size(); i++)
            if (jobs[i].id == job_id) {
                g.jobs.push_back(i);
                size += jobs[i].size;
            }
    if (g.jobs.empty()) {
        klog::verbose("downloads", "row skipped: its jobs are gone");
        return;
    }
    const download_flow::Live live = download_flow::live();
    row.timeline->set(download::timeline(g, jobs, live.id, live.done, live.total));

    // Where the game stands: the package being installed, else the line's state.
    std::string  text;
    const char*  color = "cadran/text3";
    const size_t count = g.jobs.size();
    const std::string packages = count == 1 ? "pulka/downloads/packages_one"_i18n
                                            : aurore::getStr("pulka/downloads/packages", count);
    switch (download::group_state(g, jobs)) {
    case download::State::Running:
        for (size_t i : g.jobs)
            if (jobs[i].id == live.id) {
                const std::string what = jobs[i].label.empty() ? jobs[i].name : jobs[i].label;
                text = what + " · " + (live.total ? download_actions::running_text(live) : "pulka/downloads/state_starting"_i18n);
            }
        color = "cadran/teal";
        // Nothing comes: said, before the transfer gives up and tries again.
        if (live.held) {
            for (size_t i : g.jobs)
                if (jobs[i].id == live.id) text = download_flow::held_text(jobs[i]) + " · " + packages;
            color = "cadran/text2";
        }
        if (live.pausing) text += " · " + "pulka/downloads/state_pausing"_i18n;
        else if (live.later > 0) text += " · " + aurore::getStr("pulka/downloads/state_later", download_actions::short_duration(live.later));
        else if (live.quiet >= download::QUIET_SHOWN) {
            text += " · " + aurore::getStr("pulka/downloads/state_quiet", download_actions::short_duration(live.quiet));
            color = "cadran/amber";
        }
        break;
    case download::State::Waiting:
        if (const download::Job* held = download::held_job(g, jobs)) {
            text = download_flow::held_text(*held) + " · " + packages;
            color = "cadran/text2";
        } else text = "pulka/downloads/state_waiting"_i18n + " · " + packages;
        // What is fetched ahead of it.
        for (size_t i : g.jobs)
            if (const auto a = download_flow::ahead_of(jobs[i].id)) {
                text += " · " + (a->first >= a->second ? "pulka/downloads/ahead_done"_i18n
                                                        : aurore::getStr("pulka/downloads/ahead", a->first * 100 / a->second));
                break;
            }
        break;
    case download::State::Paused:
        text = "pulka/downloads/state_paused"_i18n + " · " + packages;
        color = "cadran/amber";
        break;
    case download::State::Done:
        // A `nup` is placed in Games, not installed.
        text = (std::ranges::all_of(g.jobs, [&](size_t i) { return jobs[i].place; }) ? "pulka/downloads/state_placed"_i18n
                                                                                      : "pulka/downloads/state_done"_i18n) +
               " · " + packages;
        color = "cadran/teal";
        break;
    case download::State::Failed:
        color = "cadran/coral";
        for (size_t i : g.jobs)
            if (jobs[i].state == download::State::Failed && text.empty()) {
                const std::string what = jobs[i].label.empty() ? jobs[i].name : jobs[i].label;
                text = what + " · " + download_actions::cause_text(jobs[i]);
                // Tried again by itself: not the user's call yet.
                if (download_flow::retry_in(jobs[i]) >= 0) color = "cadran/amber";
            }
        break;
    }
    if (size && download::group_state(g, jobs) != download::State::Running) text += " · " + library_flow::size_text(size);
    row.state->setThemeColor("textColor", color);
    ui::set_text(row.state, text);
    // How to go faster, while it runs: more of it in its package's sheet
    std::string tip;
    for (size_t i : g.jobs)
        if (jobs[i].id == live.id) {
            tip = download_actions::elsewhere_line(jobs[i]);
            if (tip.empty()) tip = download_tips::line(jobs[i]);
        }
    ui::set_text(row.tip, tip);
    ui::set_visible(row.tip, !tip.empty());
}
