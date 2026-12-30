// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_parts.hpp"

#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "library/titles.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/cover_placeholder.hpp"
#include "view/game_parts.hpp"

namespace shore_parts
{

namespace
{
constexpr int LATE_MS = 700;    // a banner slower than that: the landscape until it comes
constexpr int REST_MS = 260;    // the choice rests on a game: its banner is worth asking for
constexpr int COVER_PX = 256;
}   // namespace

void cover_of(uint64_t game_id, const Bytes& own, library_icons::Done done)
{
    library_icons::cover(game_id, own, std::move(done), COVER_PX, COVER_PX);
}

// ---- Later

void Later::run(std::function<void()> what)
{
    const int now = ++*this->turn;
    aurore::delay(this->wait, [now, what = std::move(what), held = std::weak_ptr<int>(this->turn)]() {
        const auto latest = held.lock();
        if (latest && *latest == now) what();
    });
}

void Later::cancel()
{
    ++*this->turn;
}

// ---- Sky

Sky::Sky(horizon_scene::Scene& over, float at, std::function<void()> told) : scene(over), shore(at), changed(std::move(told))
{
}

Sky::~Sky()
{
    ++*this->asked;
}

void Sky::show(uint64_t game_id, const std::string& server_url)
{
    if (!this->first && game_id == this->shown) return;
    this->shown = game_id;
    const int now = ++*this->asked;
    if (!game_id) {
        this->first = false;
        return this->put(nullptr);
    }
    // The first one at once: the place opens with it
    if (std::exchange(this->first, false)) return this->ask(game_id, server_url);
    aurore::delay(REST_MS, [this, now, game_id, server_url, held = std::weak_ptr<int>(this->asked)]() {
        const auto asked_now = held.lock();
        if (asked_now && *asked_now == now) this->ask(game_id, server_url);
    });
}

void Sky::ask(uint64_t game_id, const std::string& server_url)
{
    klog::verbose("home", "sky: banner of {:016X} asked", game_id);
    const int now = *this->asked;
    this->late = true;
    game_parts::banner_of(library::base_of(game_id), server_url, [this, now, held = std::weak_ptr<int>(this->asked)](const library_icons::Picture& p) {
        const auto asked_now = held.lock();
        if (asked_now && *asked_now == now) this->put(p);
    });
    // Not the banner of another game under this one's name meanwhile
    if (!this->late) return;
    aurore::delay(LATE_MS, [this, now, held = std::weak_ptr<int>(this->asked)]() {
        const auto asked_now = held.lock();
        if (!asked_now || *asked_now != now || !this->late) return;
        klog::debug("home", "sky: the banner is late, the landscape meanwhile");
        this->put(nullptr);
    });
}

void Sky::put(const library_icons::Picture& picture)
{
    this->late = false;
    if (!picture || !this->scene.show_picture(*picture, { .shore = this->shore, .night = true })) this->scene.show_landscape();
    if (this->changed) this->changed();
}

// ---- KeyPill

KeyPill::KeyPill(aurore::ControllerButton key, std::function<void()> run) : aurore::Box(aurore::Axis::ROW)
{
    this->setHeight(aurore::dp(PILL));
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setPaddingLeft(aurore::dp(16));
    this->setPaddingRight(aurore::dp(20));
    this->setCornerRadius(aurore::dp(PILL / 2));
    this->setThemeColor("backgroundColor", "cadran/surf");
    this->setThemeColor("borderColor", "cadran/line");
    this->setBorderThickness(1);
    aurore::Label* glyph = cadran::kit::label(aurore::Hint::getKeyIcon(key), 25);
    glyph->setSingleLine(true);
    glyph->setShrink(0);
    glyph->setMarginRight(aurore::dp(10));
    this->addView(glyph);
    this->words = cadran::kit::label("", 20);
    this->words->setSingleLine(true);
    this->words->setShrink(0);
    this->addView(this->words);
    this->addGestureRecognizer(new aurore::TapGestureRecognizer([run = std::move(run)](aurore::TapGestureStatus status, aurore::Sound* sound) {
        if (status.state != aurore::GestureState::END) return;
        if (sound) *sound = aurore::SOUND_CLICK;
        if (run) run();
    }));
}

void KeyPill::set(const std::string& text)
{
    ui::set_text(this->words, text);
    ui::set_visible(this, !text.empty());
}

void KeyPill::fit()
{
    this->setShrink(1);
    this->setPaddingLeft(aurore::dp(14));
    this->setPaddingRight(aurore::dp(16));
    // Drawn at the usual size: two of them in the largest text have no room
    const float size = 20 / std::max(1.0f, aurore::Label::getFontScale());
    this->words->setFontSize(aurore::dp(size));
    if (auto* glyph = dynamic_cast<aurore::Label*>(this->getChildren().front())) glyph->setFontScaled(false);
    this->words->setShrink(1);
    this->words->setShrinkToFit(true);
    this->words->setShrinkToFitMin(13);
}

// ---- filled

aurore::Box* filled(const std::string& id, const std::string& icon, const std::string& text, std::function<void()> run, float height)
{
    auto* box = new aurore::Box(aurore::Axis::ROW);
    box->setId("home/" + id);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setHeight(aurore::dp(height));
    box->setPadding(0, aurore::dp(22), 0, aurore::dp(icon.empty() ? 22 : 18));
    box->setCornerRadius(aurore::dp(height / 2));
    box->setHighlightCornerRadius(aurore::dp(height / 2));
    box->setThemeColor("backgroundColor", "cadran/text");
    box->setAccessibilityRole(aurore::AccessibilityRole::BUTTON);
    box->setFocusable(true);
    box->registerClickAction([id, run = std::move(run)](aurore::View*) {
        klog::info("home", "button '{}' pressed", id);
        const auto kept = run;   // what it does may lay the screen out again, this button gone with it
        if (kept) kept();
        return true;
    });
    box->addGestureRecognizer(new aurore::TapGestureRecognizer(box));
    if (!icon.empty()) {
        CadranIcon* mark = cadran::kit::icon(icon.c_str(), 20, "aurore/background");
        mark->setMarginRight(aurore::dp(8));
        mark->setShrink(0);
        box->addView(mark);
    }
    box->addView(horizon_scene::words(text, 19, "aurore/background", true));
    return box;
}

// ---- Cover

Cover::Cover(float side, float radius) : aurore::Box(aurore::Axis::ROW)
{
    this->setWidth(aurore::dp(side));
    this->setHeight(aurore::dp(side));
    this->setShrink(0);
    this->setCornerRadius(aurore::dp(radius));
    this->setThemeColor("backgroundColor", "cadran/well");
    this->setAlignItems(aurore::AlignItems::CENTER);
    this->setJustifyContent(aurore::JustifyContent::CENTER);
    this->empty = new CoverPlaceholder(aurore::dp(side), aurore::dp(side * 0.4f), aurore::dp(radius));
    this->addView(this->empty);
    this->image = new aurore::Image();
    this->image->setWidth(aurore::dp(side));
    this->image->setHeight(aurore::dp(side));
    this->image->setCornerRadius(aurore::dp(radius));
    this->image->setScalingType(aurore::ImageScalingType::FILL);
    this->image->setVisibility(aurore::Visibility::GONE);
    this->addView(this->image);
}

Cover::~Cover()
{
    ++*this->asked;
}

void Cover::show_game(uint64_t game_id, const Bytes& own)
{
    const int now = ++*this->asked;
    cover_of(game_id, own, [this, now, held = std::weak_ptr<int>(this->asked)](const library_icons::Picture& p) {
        const auto asked_now = held.lock();
        if (asked_now && *asked_now == now) this->put(p);
    });
}

void Cover::show_cached(const std::string& url, uint64_t game_id)
{
    const int now = ++*this->asked;
    library_icons::cached(url, [this, now, game_id, held = std::weak_ptr<int>(this->asked)](const library_icons::Picture& p) {
        const auto asked_now = held.lock();
        if (!asked_now || *asked_now != now) return;
        if (p) this->put(p);
        else if (game_id) this->show_game(game_id);
    }, COVER_PX, COVER_PX);
}

void Cover::put(const library_icons::Picture& picture)
{
    const bool there = library_icons::show(this->image, picture);
    ui::set_visible(this->image, there);
    ui::set_visible(this->empty, !there);
    // A cover fills its square: the well under it is not seen, and not drawn
    this->setBackground(there ? aurore::ViewBackground::NONE : aurore::ViewBackground::SHAPE_COLOR);
}

// ---- RoomBar

RoomBar::RoomBar()
{
    this->setFocusable(false);
    this->setHeight(aurore::dp(8));
}

void RoomBar::set(float is_used, float would_come)
{
    this->used = std::clamp(is_used, 0.0f, 1.0f);
    this->over = this->used + would_come > 1;
    this->comes = std::min(would_come, 1 - this->used);
    aurore::Application::requestRedraw();
}

void RoomBar::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext* ctx)
{
    const auto part = [&](float from, float to, const char* ink) {
        if (to <= from) return;
        nvgSave(vg);
        nvgIntersectScissor(vg, x + width * from, y, width * (to - from), height);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, width, height, height / 2);
        nvgFillColor(vg, this->a(ctx->theme[ink]));
        nvgFill(vg);
        nvgRestore(vg);
    };
    part(0, 1, "cadran/line");
    part(0, this->used, "cadran/text3");
    part(this->used, this->used + this->comes, this->over ? "cadran/coral" : "cadran/teal");
}

}   // namespace shore_parts
