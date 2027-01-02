// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/reading_covers.hpp"

#include <algorithm>
#include <cmath>

#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/motion.hpp>

namespace
{
constexpr float  SMALL = 124, GAP = 22, ROUND = 18;
constexpr size_t SIDE = 3;              // covers, or places, on each side of the middle one
constexpr float  SLIDE_US = 280000;
constexpr int    COVER_PX = 256;

struct Spot
{
    float x, side, alpha;   // its centre from the middle of the view
};

// Of a cover `d` places after the middle one (before it: negative).
Spot spot(float d)
{
    const float far = std::abs(d), near = std::min(far, 1.0f);
    const float side = ReadingCovers::LARGE + (SMALL - ReadingCovers::LARGE) * near;
    const float first = (ReadingCovers::LARGE + SMALL) / 2 + GAP;
    const float x = near * first + std::max(0.0f, far - 1) * (SMALL + GAP);
    return { d < 0 ? -x : x, side, std::clamp(1 - 0.28f * far, 0.0f, 1.0f) * std::clamp((float)SIDE + 1 - far, 0.0f, 1.0f) };
}
}   // namespace

ReadingCovers::ReadingCovers()
{
    this->setHeight(aurore::dp(LARGE));
    this->setFocusable(false);
}

ReadingCovers::~ReadingCovers()
{
    for (const Tile& t : this->tiles)
        if (t.texture) nvgDeleteImage(aurore::Application::getNVGContext(), t.texture);
}

void ReadingCovers::set_left(size_t count)
{
    if (count == this->left) return;
    this->left = count;
    aurore::Application::requestRedraw();
}

void ReadingCovers::come(uint64_t id, const std::shared_ptr<const std::vector<uint8_t>>& icon)
{
    if (!id || !icon || id == this->asked) return;
    this->asked = id;
    library_icons::decode(icon, [this, id, held = std::weak_ptr<int>(this->alive)](const library_icons::Picture& p) {
        if (!held.expired()) this->put(id, p);
    }, COVER_PX, COVER_PX);
}

void ReadingCovers::put(uint64_t id, const library_icons::Picture& p)
{
    if (!p || p->width <= 0 || p->height <= 0) return;
    NVGcontext* vg = aurore::Application::getNVGContext();
    this->tiles.push_front({ id, nvgCreateImageRGBA(vg, p->width, p->height, 0, p->rgba.data()) });
    // One more than shown: the last one fades away as the new one comes
    while (this->tiles.size() > SIDE + 2) {
        if (this->tiles.back().texture) nvgDeleteImage(vg, this->tiles.back().texture);
        this->tiles.pop_back();
    }
    this->since = effects::motion() ? motion::now() : 0;
    aurore::Application::requestRedraw();
}

void ReadingCovers::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext* ctx)
{
    // 1 as the newest enters from the right, 0 once it is in the middle
    float behind = 0;
    if (this->since) {
        const float t = motion::progress(this->since, SLIDE_US);
        if (t >= 1) this->since = 0;
        else {
            behind = 1 - motion::ease_out(t);
            aurore::Application::requestRedraw();
        }
    }
    const float     cx = x + width / 2, cy = y + height / 2, round = aurore::dp(ROUND);
    const NVGcolor  well = ctx->theme["cadran/well"], line = ctx->theme["cadran/line"];
    const auto square = [&](const Spot& s, int texture, float alpha) {
        const float side = aurore::dp(s.side), left_edge = cx + aurore::dp(s.x) - side / 2, top = cy - side / 2;
        alpha *= s.alpha * this->getAlpha();
        if (alpha <= 0) return;
        const float corner = round * s.side / LARGE;
        nvgSave(vg);
        nvgGlobalAlpha(vg, alpha);
        nvgBeginPath(vg);
        nvgRoundedRect(vg, left_edge, top, side, side, corner);
        nvgFillColor(vg, well);
        nvgFill(vg);
        if (texture) {
            nvgFillPaint(vg, nvgImagePattern(vg, left_edge, top, side, side, 0, texture, 1));
            nvgFill(vg);
        } else {
            nvgStrokeColor(vg, line);
            nvgStrokeWidth(vg, aurore::dp(1.5f));
            nvgStroke(vg);
        }
        nvgRestore(vg);
    };
    // The places to come stand still: the cover slides over the first one
    const size_t places = std::min(SIDE, this->left);
    for (size_t i = places; i >= 1; i--) square(spot((float)i), 0, 0.7f);
    if (this->tiles.empty()) square(spot(0), 0, 1);
    for (size_t i = this->tiles.size(); i-- > 0;) square(spot(behind - (float)i), this->tiles[i].texture, 1);
}
