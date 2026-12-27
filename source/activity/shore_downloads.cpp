// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "activity/shore_downloads.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/download_actions.hpp"
#include "action/download_flow.hpp"
#include "action/download_tips.hpp"
#include "action/group_progress.hpp"
#include "action/insights.hpp"
#include "action/library_flow.hpp"
#include "activity/tabs.hpp"
#include "core/led.h"
#include "lantern_kit/servers.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/line_text.hpp"
#include "view/game_parts.hpp"
#include "view/horizon_feast.hpp"
#include "view/horizon_parts.hpp"

using namespace aurore::literals;
namespace scene_ = horizon_scene;
using download::State;
using group_progress::failed_of;
using group_progress::held_of;
using group_progress::only_retry;
using group_progress::place_of;
using group_progress::size_of;

namespace
{
constexpr float KEYS_TOP = 112, CARDS_TOP = 524;
constexpr float CARD_W = 276, CARD_H = 100, CARD_COVER = 68, CARD_PAD = 14;
constexpr float TIP_GAP = 11, TIP_PAD = 10, TIP_W = 580;
constexpr float HOUSE_ROOM = 190;       // at the end of the line, for the house
constexpr float TREE_ROOM  = 290;       // and for the great tree beside it, on the days of Christmas

bool any(State state)
{
    return std::ranges::any_of(download_flow::jobs(), [state](const download::Job& j) { return j.state == state; });
}

// The one running was asked to pause, and has not stopped yet.
bool pausing()
{
    return download_flow::live().pausing;
}

bool active()
{
    return any(State::Waiting) || (any(State::Running) && !pausing()) ||
           std::ranges::any_of(download_flow::jobs(), [](const download::Job& j) { return download_flow::retry_in(j) >= 0; });
}

void toggle_all()
{
    const bool stop = active();
    klog::info("downloads", "shore: {}", stop ? "pause all" : "resume all");
    if (stop) download_flow::pause_all();
    else download_flow::resume_all();
}

// In what order the games come: the one running, what follows it by itself, what waits for the user, the installed ones.
enum Rank : int { RUNNING_RANK, WAITING_RANK, AGAIN_RANK, HELD_RANK, PAUSED_RANK, FAILED_RANK, DONE_RANK };
constexpr int NEXT_RANK = HELD_RANK;   // up to there it goes on by itself
int rank_of(const download::Group& group)
{
    if (held_of(group)) return HELD_RANK;
    switch (download::group_state(group, download_flow::jobs())) {
        case State::Running: return RUNNING_RANK;
        case State::Waiting: return WAITING_RANK;
        case State::Failed: return download_flow::retry_in(*failed_of(group)) >= 0 ? AGAIN_RANK : FAILED_RANK;
        case State::Paused: return PAUSED_RANK;
        case State::Done: return DONE_RANK;
    }
    return DONE_RANK;
}

std::string packages(size_t count)
{
    return count == 1 ? "pulka/downloads/packages_one"_i18n : aurore::getStr("pulka/downloads/packages", count);
}
}   // namespace

ShoreDownloads::ShoreDownloads(shore_parts::Home, horizon_scene::Canvas& laid, horizon_scene::Scene&)
    : canvas(laid)
{
    this->listener = download_flow::listen(ui::guarded(this->alive, [this]() { this->refresh(); }));
    led_ack();
    this->refresh();
}

ShoreDownloads::~ShoreDownloads()
{
    download_flow::unlisten(this->listener);
    *this->alive = false;
}

void ShoreDownloads::refresh()
{
    perf::Timed timed("Downloads list");   // the diagnostic report's timings
    const auto& jobs = download_flow::jobs();
    auto        groups = download::groups(jobs);
    std::ranges::stable_sort(groups, {}, rank_of);
    const long  subject = groups.empty() || rank_of(groups.front()) == DONE_RANK ? -1 : 0;
    this->stuck = subject >= 0 && failed_of(groups.front()) && download::group_state(groups.front(), jobs) == State::Failed;
    this->serverless = groups.empty() && lantern_kit::load_servers().empty();
    // Nothing goes until its server is back: asked again rather than paused
    const bool held = subject >= 0 && rank_of(groups.front()) == HELD_RANK;
    // Its turn waited for: there may be a pass to use
    const auto  place = held ? place_of(groups.front()) : std::nullopt;
    const int   wait = !place ? 0 : waiting_line::can_pass(*place) ? 2 : 1;
    // What goes on by itself after it
    const bool follows = subject >= 0 && groups.size() > 1 && rank_of(groups[1]) <= NEXT_RANK;
    std::string now = std::format("{}.{}.{}.{}.{}.{}.{}.{}|", subject, held, wait, any(State::Done), this->stuck, this->stuck && only_retry(groups.front()),
                                  this->serverless, follows);   // one to clear: a key more
    for (const download::Group& g : groups) {
        for (size_t i : g.jobs) now += jobs[i].id + ",";
        now += "|";
    }
    if (now != this->key || !this->head) {
        klog::debug("downloads", "shore: laid out for {} game(s), {} first", groups.size(), subject);
        this->key = std::move(now);
        this->build(groups, subject);
    }
    if (subject >= 0) this->show_subject(groups[(size_t)subject]);
    else this->show_nothing();
    for (const Card& card : this->cards)
        for (const download::Group& g : groups) {
            if (jobs[g.jobs.front()].id != card.ids.front()) continue;
            const State state = download::group_state(g, jobs);
            const bool  waits = rank_of(g) == HELD_RANK;    // for a maintenance to end, or for its turn
            const bool  again = rank_of(g) == AGAIN_RANK;   // failed, tried again by itself
            const char* ink = state == State::Done ? "cadran/teal" : state == State::Failed && !again ? "cadran/coral" : state == State::Paused ? "cadran/amber" : "cadran/text2";
            std::string text = state == State::Done     ? "pulka/downloads/state_done"_i18n
                               : state == State::Paused ? "pulka/downloads/state_paused"_i18n
                               : waits                  ? download_flow::held_word(*held_of(g))
                               : again                  ? "pulka/downloads/state_waiting"_i18n
                               : state == State::Failed ? "pulka/shore/failed"_i18n
                                                        : packages(g.jobs.size());
            if (const uint64_t size = size_of(g); size && state != State::Done) text += " · " + library_flow::size_text(size);
            ui::set_text(card.state, text);
            card.state->setThemeColor("textColor", ink);
        }
    this->set_keys();
}

void ShoreDownloads::build(const std::vector<download::Group>& groups, long subject)
{
    // The focus, by its place: a card's, or the buttons'
    aurore::View* focus = aurore::Application::getCurrentFocus();
    const bool    focused = this->canvas.isChildFocused();
    long          card = -1;
    for (size_t i = 0; focused && i < this->cards.size(); i++)
        for (aurore::View* v = this->cards[i].state; v; v = v->getParent())
            if (v == focus) card = (long)i;
    this->canvas.clearViews();
    this->cards.clear();
    this->pause = nullptr;
    this->tip = nullptr;
    this->line = nullptr;

    const bool some = subject >= 0;
    this->head = this->canvas.headline(some ? scene_::Headline::Kind::FIGURE : scene_::Headline::Kind::NAME);
    if (!some) this->head->set_room(800);
    this->canvas.house();
    this->sled = new Sled();
    this->canvas.put(this->sled, scene_::SHORE);
    this->sled->setPositionTop(cadran::mosaic::Landscape::down(scene_::SHORE) - aurore::dp(scene_::BAR + Sled::TALL - 6));
    const feasts::Feast* feast = horizon_feast::now();
    this->sled->setPositionRight(aurore::dp(feast && feast->great ? TREE_ROOM : HOUSE_ROOM));

    // Beside the figures; nothing to show, under the words that say so, as in the Library and the Catalogue
    aurore::Box* buttons = nullptr;
    if (some) {
        // One quiet line, there only when there is something to say: A for the details, where it can be turned off
        this->tip = new aurore::Box(aurore::Axis::ROW);
        this->tip->setAlignItems(aurore::AlignItems::CENTER);
        this->tip->setMarginTop(aurore::dp(TIP_GAP));
        this->tip->setMarginLeft(aurore::dp(-TIP_PAD));   // its words under the others, its ring around them
        this->tip->setPadding(aurore::dp(2), aurore::dp(TIP_PAD), aurore::dp(2), aurore::dp(TIP_PAD));
        this->tip->setFocusable(true);
        this->tip->setHighlightCornerRadius(aurore::dp(12));
        this->tip->setVisibility(aurore::Visibility::GONE);
        aurore::View* mark = cadran::kit::icon("bolt", 18, "cadran/teal");
        mark->setMarginRight(aurore::dp(8));
        this->tip->addView(mark);
        this->tip_text = cadran::kit::label(" ", 18, "cadran/text2");
        this->tip_text->setSingleLine(true);
        this->tip_text->setShrinkToFit(true);
        this->tip_text->setMaxWidth(aurore::dp(TIP_W));
        this->tip->addView(this->tip_text);
        this->tip->registerClickAction([this](aurore::View*) {
            klog::info("downloads", "shore: how to go faster");
            // Who gave what, when it comes from more than its server; else where the time goes
            const auto& all = download_flow::jobs();
            const auto  job = std::ranges::find(all, this->tip_job, &download::Job::id);
            if (job != all.end() && (!download_actions::elsewhere_line(*job).empty() || job->held)) download_actions::open_job(this->tip_job);
            else download_actions::open_time_spent(this->tip_job);
            return true;
        });
        this->tip->addGestureRecognizer(new aurore::TapGestureRecognizer(this->tip));
        this->head->addView(this->tip);
        buttons = this->canvas.row(KEYS_TOP);
        buttons->addView(scene_::spacer());
    } else {
        buttons = new aurore::Box(aurore::Axis::ROW);
        buttons->setMarginTop(aurore::dp(26));
        this->head->addView(buttons);
    }
    this->rows = { buttons };
    if (some) {
        this->line = this->canvas.shore_line();
        this->line->set_range(0, 1);
        this->line->set_ends(groups.size() > 1 && rank_of(groups[1]) <= NEXT_RANK ? "pulka/shore/next"_i18n : "", "pulka/shore/on_console"_i18n);
        std::vector<std::string> ids;
        for (size_t i : groups[(size_t)subject].jobs) ids.push_back(download_flow::jobs()[i].id);
        this->beside_tip = scene_::button("packages", "file", "pulka/shore/packages"_i18n, [ids]() { download_actions::open_game(ids); });
        buttons->addView(this->beside_tip);
        this->tip->setCustomNavigationRoute(aurore::FocusDirection::RIGHT, this->beside_tip);
        aurore::Box* all = nullptr;
        if (const auto way = group_progress::way_on(groups[(size_t)subject])) {
            all = shore_parts::filled(way->id, way->icon, way->text, way->run);   // what it needs first; pausing stays on X
        } else {
            all = shore_parts::filled("pause", "", "pulka/downloads/pause_all"_i18n, toggle_all);
            for (aurore::View* part : all->getChildren())
                if (auto* label = dynamic_cast<aurore::Label*>(part)) this->pause = label;
        }
        buttons->addView(all);
        buttons->setLastFocusedView(all);
        library_icons::Done shown = ui::guarded(this->alive, [this, now = this->key](const library_icons::Picture& p) {
            if (this->key == now) this->sled->set_picture(p);
        });
        const uint64_t game = download_flow::jobs()[groups[(size_t)subject].jobs.front()].game_id;
        library_icons::cached(groups[(size_t)subject].icon_url, [shown, game](const library_icons::Picture& p) {
            if (p || !game) shown(p);
            else library_icons::local(game, shown, 128, 128);
        }, 128, 128);
    } else if (this->serverless) {
        buttons->addView(shore_parts::filled("add_server", "server", "pulka/library/add_server"_i18n, [this]() {
            library_flow::add(ui::guarded(this->alive, [this](const std::string&) {
                insights::refresh();
                this->refresh();
            }));
        }));
    } else {
        buttons->addView(shore_parts::filled("games", "server", "pulka/shore/see"_i18n, []() {
            ui::open_tab(tabs::catalogue);   // once this press is over
        }));
    }

    if (groups.size() > (some ? 1u : 0u)) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setGap(aurore::dp(16));
        row->setPadding(aurore::dp(8), aurore::dp(scene_::SIDES), aurore::dp(8), aurore::dp(scene_::SIDES));
        for (size_t i = 0; i < groups.size(); i++)
            if ((long)i != subject) this->add_card(row, groups[i]);
        auto* scroll = new aurore::HScrollingFrame();
        scroll->setHeight(aurore::dp(CARD_H + 16));
        scroll->setScrollingIndicatorVisible(false);
        scroll->setContentView(row);
        this->canvas.put(scroll, CARDS_TOP - 8);
        this->rows.push_back(scroll);
        if (this->tip) this->tip->setCustomNavigationRoute(aurore::FocusDirection::DOWN, scroll);
        scroll->setPositionLeft(0);
        scroll->setPositionRight(0);
    }
    if (this->tip) this->rows.push_back(this->tip);   // the same keys on it
    // Without one, Y stays the bell's
    if (any(State::Done))
        for (aurore::View* row : this->rows)
            row->registerAction("pulka/downloads/clear"_i18n, keys::CLEAR, [](aurore::View*) {
                klog::info("downloads", "ZL: clear finished downloads");
                download_flow::ask_clear_finished();
                return true;
            });
    if (!some) this->canvas.setLastFocusedView(this->head);
    else this->canvas.setLastFocusedView(buttons);
    if (!focused) return;
    if (card >= 0 && !this->cards.empty())
        aurore::Application::giveFocus(this->cards[std::min((size_t)card, this->cards.size() - 1)].state->getParent()->getParent());
    else aurore::Application::giveFocus(buttons);
}

void ShoreDownloads::add_card(aurore::Box* row, const download::Group& group)
{
    const auto& jobs = download_flow::jobs();
    Card        card;
    for (size_t i : group.jobs) card.ids.push_back(jobs[i].id);
    auto* box = new horizon_parts::Glass(aurore::Axis::ROW);
    box->setWidth(aurore::dp(CARD_W));
    box->setHeight(aurore::dp(CARD_H));
    box->setShrink(0);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setPadding(aurore::dp(CARD_PAD));
    box->setFocusable(true);
    box->setHighlightCornerRadius(aurore::dp(20));
    auto* cover = new shore_parts::Cover(CARD_COVER, 10);
    cover->show_cached(group.icon_url, jobs[group.jobs.front()].game_id);
    cover->setMarginRight(aurore::dp(14));
    box->addView(cover);
    auto* text = new aurore::Box(aurore::Axis::COLUMN);
    text->setGrow(1);
    text->setWidth(0);
    // Two lines: the games of a series differ by the end of their names
    aurore::Label*  name = cadran::kit::label("", aurore::Label::getFontScale() > 1.2f ? 14 : 17);
    constexpr float TEXT_W = CARD_W - 2 * CARD_PAD - CARD_COVER - 14;
    name->setSingleLine(false);
    name->setShrinkToFit(false);
    name->setLineHeight(1.2f);
    name->setMaxWidth(aurore::dp(TEXT_W));
    game_parts::set_lines(name, group.game, aurore::dp(TEXT_W), 2);
    text->addView(name);
    card.state = cadran::kit::label(" ", 16, "cadran/text2");
    card.state->setSingleLine(true);
    card.state->setShrinkToFit(true);
    card.state->setMarginTop(aurore::dp(3));
    text->addView(card.state);
    box->addView(text);
    box->registerClickAction([ids = card.ids](aurore::View*) {
        klog::info("downloads", "A: download of {} package(s) chosen", ids.size());
        download_actions::open_game(ids);
        return true;
    });
    box->addGestureRecognizer(new aurore::TapGestureRecognizer(box));
    row->addView(box);
    this->cards.push_back(std::move(card));
}

void ShoreDownloads::show_subject(const download::Group& group)
{
    const auto&                    jobs = download_flow::jobs();
    const download_flow::Live      live = download_flow::live();
    const group_progress::Progress progress = group_progress::of(group);
    const State                    state = progress.state;
    const float                    far = (float)progress.done;
    const download::Job*           held = held_of(group);
    const auto                     place = place_of(group);
    // In a line, the place there: what is done of it stays on the bar
    const std::string rank = place ? line_text::rank(*place) : "";
    this->head->set(!rank.empty() ? rank : std::format("{} %", group_progress::percent(progress)), group.game, group_progress::line(progress));
    const bool stopped = state == State::Paused || state == State::Failed || live.pausing;
    // The note, just before the tip
    this->head->getChildren().rbegin()[1]->setThemeColor("textColor", state == State::Failed ? group_progress::ink(progress) : "cadran/text2");
    const auto running = std::ranges::find(jobs, live.id, &download::Job::id);
    if (place) {
        std::string       where = download_actions::server_name(*held);
        const std::string passes = place->priority ? "" : line_text::passes(*place);
        if (!passes.empty()) where += (where.empty() ? "" : " · ") + passes;
        this->show_tip(held->id, where);
    } else if (running != jobs.end() && !live.pausing && !live.held) {
        // Where the rest comes from, sooner than how to go faster
        const std::string elsewhere = download_actions::elsewhere_line(*running);
        this->show_tip(running->id, elsewhere.empty() ? download_tips::line(*running) : elsewhere);
    }
    else this->show_tip("", "");
    this->line->set_parts({ { 0, far, stopped ? cadran::horizon::Tone::WARN : cadran::horizon::Tone::ACCENT } });
    this->sled->set(state == State::Running && !live.pausing && !live.held ? Sled::How::PULLED : Sled::How::RESTING, far);
}

void ShoreDownloads::show_tip(const std::string& job_id, const std::string& text)
{
    this->tip_job = job_id;
    if (text.empty() && this->tip->getVisibility() == aurore::Visibility::VISIBLE && aurore::Application::getCurrentFocus() == this->tip)
        aurore::Application::giveFocus(this->rows.front());
    if (!text.empty()) ui::set_text(this->tip_text, text);
    ui::set_visible(this->tip, !text.empty());
    // On the left of the buttons; a route cannot be taken back, so to itself without a line
    this->beside_tip->setCustomNavigationRoute(aurore::FocusDirection::LEFT, text.empty() ? this->beside_tip : this->tip);
}

void ShoreDownloads::show_nothing()
{
    const bool some = !download_flow::jobs().empty();   // all of them installed
    this->head->set(some ? "pulka/shore/all_installed"_i18n : "pulka/downloads/empty_title"_i18n,
                    some ? "" : this->serverless ? "pulka/shore/no_server"_i18n : "pulka/shore/no_download"_i18n);
    this->sled->set(Sled::How::EMPTY, 1);
}

void ShoreDownloads::set_keys()
{
    const bool        stop = active(), paused = any(State::Paused);
    const std::string all = stop ? "pulka/downloads/pause_all"_i18n : paused ? "pulka/downloads/resume_all"_i18n : "";
    if (this->pause) {
        ui::set_text(this->pause, all.empty() ? "pulka/downloads/resume_all"_i18n : all);
        ui::set_visible(this->pause->getParent(), !all.empty());
    }
    for (aurore::View* row : this->rows)
        row->registerAction(all, aurore::BUTTON_X, [](aurore::View*) {
            if (active() || any(State::Paused)) toggle_all();
            return true;
        }, all.empty());
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
}
