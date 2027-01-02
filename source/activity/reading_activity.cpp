// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/reading_activity.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/ui/horizon.hpp>
#include <aurore/cadran/ui/mosaic.hpp>
#include <aurore/cadran/ui/motion.hpp>

#include "action/installed_flow.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/reading_card.hpp"

using namespace aurore::literals;
using library::ReadShown;

namespace
{
constexpr aurore::Time EVERY_MS = 250;
constexpr aurore::Time SHARE_MS = 50;     // the whole screen's: its figure runs with the ring
constexpr int          READ_EVERY = 5;    // ticks of it: where the read is
constexpr int          COVER_EVERY = 15;  // ticks of it: a cover rests before the next one comes
constexpr int          WHOLE_FOR = 24;    // ticks of it: the ring closes and spreads before the screen leaves
constexpr float        COVERS_Y = 206;    // the middle of the covers, where the stars leave from
constexpr float        SHORE = 634;   // as the loading screen's: under the texts, over the hints
constexpr float        RIGHT = 54, BOTTOM = 92;   // the card's, over the footer
constexpr float        SKY_TOP = 104;   // ...and in the sky of a landscape: the covers are at its foot

bool s_screen_offered = false;   // once a run, whatever main screen asks
}   // namespace

ReadingActivity::~ReadingActivity()
{
    if (this->following) aurore::Application::getThemeChangedEvent()->unsubscribe(this->theme_changed);
}

void ReadingActivity::take_theme()
{
    const aurore::ThemeVariant variant = aurore::Application::getPlatform()->getThemeVariant();
    // The theme's picture behind the screens shows through this one too
    this->root->setThemeColor("backgroundColor", aurore::Theme::getBackground(variant).hasImage() ? "cadran/none" : "aurore/background");
}

void ReadingActivity::onContentAvailable()
{
    klog::info("library", "the read of the games shown on a whole screen");
    for (aurore::Label* label : { this->name.getView(), this->share.getView() }) cadran::mosaic::make_strong(label);
    if (cadran::horizon::wanted()) {
        this->shore = new horizon_scene::Hills(SHORE, 0.0f);
        this->root->addView(this->shore, 0);
    }
    this->sky = new ReadingSky();
    this->sky->setPositionType(aurore::PositionType::ABSOLUTE);
    this->sky->setPositionTop(0);
    this->sky->setPositionLeft(0);
    this->sky->setWidth(aurore::Application::contentWidth);
    this->sky->setHeight(aurore::Application::contentHeight);
    this->sky->set_source(640, COVERS_Y);
    this->root->addView(this->sky, this->shore ? 1 : 0);   // over the landscape, which has a sky of its own
    this->covers->on_color([this](NVGcolor color) { this->sky->set_tint(color); });
    this->take_theme();
    this->theme_changed = aurore::Application::getThemeChangedEvent()->subscribe([this](aurore::ThemeVariant) { this->take_theme(); });
    this->following = true;
    const auto go_on = [this](aurore::View*) {
        this->leave("asked");
        return true;
    };
    this->getContentView()->registerAction("hints/continue"_i18n, aurore::BUTTON_A, go_on);
    this->getContentView()->registerAction("", aurore::BUTTON_B, go_on, true);
    this->timer.setCallback([this]() { this->tick(); });
    this->timer.start(SHARE_MS);
    this->tick();
}

void ReadingActivity::tick()
{
    const int now = this->ticks++;
    if (now % READ_EVERY == 0) {
        this->progress = installed_flow::read_progress();
        const library::ReadProgress& p = this->progress;
        ui::set_text(this->name, p.name);
        const std::string left = reading_left(p);
        ui::set_text(this->count, left.empty() ? reading_count(p) : reading_count(p) + " · " + left);
        this->covers->set_left(p.total - std::min(p.done + 1, p.total));
        const float done = (float)library::percent(p) / 100;
        this->covers->set_share(done);
        this->sky->set_read(p.done, p.total, done);
        if (this->shore) this->shore->set_lit(done);   // someone is coming home, as on the loading screen
    }
    if (!this->progress.reading || now % COVER_EVERY == 0) {
        const installed_flow::LastRead last = installed_flow::last_read();
        this->covers->come(last.id, last.icon);
    }
    ui::set_text(this->share, std::format("{} %", (int)std::lround(this->covers->ring() * 100)));
    if (this->progress.reading || this->covers->ring() < 0.99f) return;
    if (!this->whole++) {
        this->covers->finish();
        this->sky->finish();
    }
    if (this->whole > WHOLE_FOR) this->leave("read");
}

void ReadingActivity::leave(const char* why)
{
    if (this->leaving || !ui::on_top(this)) return;   // not on top yet, or under another: at the next tick
    this->leaving = true;
    this->timer.stop();
    klog::info("library", "the read's screen left: {}", why);
    aurore::sync([]() { aurore::Application::popActivity(aurore::TransitionAnimation::FADE); });
}

ReadingWatch::ReadingWatch(aurore::Activity* screen) : main(screen)
{
    this->timer.setCallback([this]() { this->tick(); });
    this->timer.start(EVERY_MS);
}

ReadingWatch::~ReadingWatch()
{
    *this->alive = false;
    this->timer.stop();
}

void ReadingWatch::tick()
{
    const library::ReadProgress p = installed_flow::read_progress();
    if (!p.reading) {
        if (ReadingCard* gone = std::exchange(this->card, nullptr)) {
            gone->set(p);
            motion::dismiss(gone, ui::guarded(this->alive, [gone]() { ui::set_visible(gone, false); }));
        }
        if (installed_flow::games() && !installed_flow::progress().reading) this->timer.stop();   // later reads say nothing
        return;
    }
    const ReadShown now = library::read_shown(p, this->shown);
    if (now == ReadShown::NOTHING) return;
    if (now == ReadShown::SCREEN && !s_screen_offered) {
        // Not over the choice of a look, a message, or where the player already went
        if (!ui::on_top(this->main) || aurore::Application::isInputBlocks()) return;
        s_screen_offered = true;
        this->shown = ReadShown::CARD;   // once that screen is left
        aurore::Application::pushActivity(new ReadingActivity(), aurore::TransitionAnimation::FADE);
        return;
    }
    this->shown = ReadShown::CARD;
    if (!this->card) {
        klog::info("library", "the read of the games shown on a card");
        this->card = new ReadingCard();
        this->card->setPositionType(aurore::PositionType::ABSOLUTE);
        if (cadran::horizon::wanted()) {
            this->card->setPositionRight(aurore::dp(horizon_scene::SIDES));
            this->card->setPositionTop(aurore::dp(SKY_TOP));
        } else {
            this->card->setPositionRight(aurore::dp(RIGHT));
            this->card->setPositionBottom(aurore::dp(BOTTOM));
        }
        static_cast<aurore::Box*>(this->main->getContentView())->addView(this->card);
        motion::reveal(this->card);
    }
    this->card->set(p);
}
