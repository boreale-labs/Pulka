// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/reading_covers.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include <aurore/cadran/ui/motion.hpp>

#include "view/reading_sky.hpp"

namespace
{
constexpr float  SMALL = 128, GAP = 40, NEXT = 22, ROUND = 20;   // GAP: to the middle one and its ring
constexpr size_t SIDE = 2;              // covers, or places, on each side of the middle one
constexpr float  SLIDE_US = 420000, GLEAM_US = 800000, FINISH_US = 900000;
constexpr float  RING_OUT = 13, RING = 6;   // from the cover to the ring, and how thick it is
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
    const float x = near * first + std::max(0.0f, far - 1) * (SMALL + NEXT);
    return { d < 0 ? -x : x, side, std::clamp(1 - 0.28f * far, 0.0f, 1.0f) * std::clamp((float)SIDE + 1 - far, 0.0f, 1.0f) };
}

// What a cover is the colour of: its vivid pixels count most, then made bright enough to shine.
NVGcolor color_of(const library_icons::Picture& p)
{
    float sum[3] = { 0, 0, 0 }, all = 0;
    for (size_t i = 0; i + 3 < p->rgba.size(); i += 4 * 37) {
        const float r = p->rgba[i] / 255.0f, g = p->rgba[i + 1] / 255.0f, b = p->rgba[i + 2] / 255.0f;
        const float most = std::max({ r, g, b }), vivid = most - std::min({ r, g, b }), weight = vivid * vivid * most + 0.0005f;
        sum[0] += r * weight;
        sum[1] += g * weight;
        sum[2] += b * weight;
        all += weight;
    }
    if (all <= 0) return nvgRGB(60, 190, 190);
    const float r = sum[0] / all, g = sum[1] / all, b = sum[2] / all, most = std::max({ r, g, b, 0.05f }), least = std::min({ r, g, b });
    const auto  lift = [&](float v) { return std::clamp((v - least * 0.5f) / (most - least * 0.5f) * 0.95f, 0.0f, 1.0f); };
    return nvgRGBf(lift(r), lift(g), lift(b));
}

// Along the edge of a rounded square of half-side `half`, from the middle of its top, clockwise,
// `at` 0 to 1 of the way round.
struct Edge
{
    float half, corner;
    float straight() const { return 2 * (this->half - this->corner); }
    float arc() const { return 1.5707963f * this->corner; }
    float round() const { return 4 * (this->straight() + this->arc()); }
    void  at(float how, float& x, float& y) const
    {
        float d = how * this->round() + this->straight() / 2;   // from the start of the top side
        int   side = (int)(d / (this->straight() + this->arc()));
        d -= (float)side * (this->straight() + this->arc());
        float       px, py;
        const float in = this->half - this->corner;
        if (d <= this->straight()) {
            px = d - in;
            py = -this->half;
        } else {
            const float a = (d - this->straight()) / this->corner;
            px = in + std::sin(a) * this->corner;
            py = -in - std::cos(a) * this->corner;
        }
        for (side %= 4; side > 0; side--) {   // a quarter turn for each side passed
            const float was = px;
            px = -py;
            py = was;
        }
        x = px;
        y = py;
    }
};
}   // namespace

ReadingCovers::ReadingCovers()
{
    this->setHeight(aurore::dp(TALL));
    this->setFocusable(false);
}

ReadingCovers::~ReadingCovers()
{
    for (const int texture : this->tiles)
        if (texture) nvgDeleteImage(aurore::Application::getNVGContext(), texture);
}

void ReadingCovers::set_left(size_t count)
{
    if (count == this->left) return;
    this->left = count;
    aurore::Application::requestRedraw();
}

void ReadingCovers::set_share(float how)
{
    this->share = how;
    aurore::Application::requestRedraw();
}

void ReadingCovers::finish()
{
    if (this->finished) return;
    this->share = 1;
    this->finished = motion::now();
    aurore::Application::requestRedraw();
}

void ReadingCovers::come(uint64_t game, const std::shared_ptr<const std::vector<uint8_t>>& icon)
{
    if (!game || !icon || game == this->asked) return;
    this->asked = game;
    library_icons::decode(icon, [this, held = std::weak_ptr<int>(this->alive)](const library_icons::Picture& p) {
        if (!held.expired()) this->put(p);
    }, COVER_PX, COVER_PX);
}

void ReadingCovers::put(const library_icons::Picture& p)
{
    if (!p || p->width <= 0 || p->height <= 0) return;
    NVGcontext* vg = aurore::Application::getNVGContext();
    this->tiles.push_front(nvgCreateImageRGBA(vg, p->width, p->height, 0, p->rgba.data()));
    // One more than shown: the last one fades away as the new one comes
    while (this->tiles.size() > SIDE + 2) {
        if (this->tiles.back()) nvgDeleteImage(vg, this->tiles.back());
        this->tiles.pop_back();
    }
    this->since = reading_moves() ? motion::now() : 0;
    this->color = color_of(p);
    if (this->tell_color) this->tell_color(this->color);
    aurore::Application::requestRedraw();
}

void ReadingCovers::draw_ring(NVGcontext* vg, float cx, float cy, NVGcolor track, bool night)
{
    const float half = aurore::dp(LARGE / 2 + RING_OUT), thick = aurore::dp(RING), corner = aurore::dp(ROUND + RING_OUT);
    const Edge  edge{ half, corner };
    const float gone = this->finished ? motion::ease_out(motion::progress(this->finished, FINISH_US)) : 0, all = this->getAlpha();
    const NVGcolor from = night ? nvgRGB(94, 255, 206) : nvgRGB(0, 150, 128), to = night ? nvgRGB(140, 130, 255) : nvgRGB(84, 72, 214);
    nvgSave(vg);
    nvgTranslate(vg, cx, cy);
    nvgLineCap(vg, NVG_ROUND);
    nvgLineJoin(vg, NVG_ROUND);
    nvgBeginPath(vg);
    nvgRoundedRect(vg, -half, -half, 2 * half, 2 * half, corner);
    nvgStrokeWidth(vg, thick);
    nvgStrokeColor(vg, track);
    nvgStroke(vg);
    const NVGpaint light = nvgLinearGradient(vg, -half, -half, half, half, from, to);
    if (this->shown > 0.002f) {
        const auto path = [&](float a, float b) {
            nvgBeginPath(vg);
            const int steps = std::max(2, (int)(96 * (b - a)));
            for (int i = 0; i <= steps; i++) {
                float x, y;
                edge.at(a + (b - a) * (float)i / (float)steps, x, y);
                if (i) nvgLineTo(vg, x, y);
                else nvgMoveTo(vg, x, y);
            }
        };
        // Its light around it, then the ring
        path(0, this->shown);
        nvgStrokePaint(vg, light);
        nvgGlobalAlpha(vg, (night ? 0.20f : 0.14f) * all);
        nvgStrokeWidth(vg, thick * 2.8f);
        nvgStroke(vg);
        nvgGlobalAlpha(vg, all);
        nvgStrokeWidth(vg, thick);
        nvgStroke(vg);
        // A bright head leads it
        if (!this->finished) {
            float x, y;
            edge.at(this->shown, x, y);
            const float beat = reading_moves() ? 0.5f + 0.5f * std::sin((float)(motion::now() % 1600000) / 1600000.0f * 6.2831853f) : 0.5f;
            const float far = thick * (3.2f + 1.2f * beat);
            NVGcolor    in = night ? nvgRGBA(214, 255, 244, 210) : nvgRGBA(0, 150, 128, 150), out = in;
            out.a = 0;
            nvgBeginPath(vg);
            nvgCircle(vg, x, y, far);
            nvgFillPaint(vg, nvgRadialGradient(vg, x, y, thick * 0.4f, far, in, out));
            nvgFill(vg);
            nvgBeginPath(vg);
            nvgCircle(vg, x, y, thick * 0.72f);
            nvgFillColor(vg, nvgRGB(255, 255, 255));
            nvgFill(vg);
        }
    }
    // Once closed, it spreads
    if (this->finished && gone < 1)
        for (const float late : { 0.0f, 0.22f }) {
            const float t = std::clamp((gone - late) / (1 - late), 0.0f, 1.0f), wide = half + aurore::dp(70) * t;
            if (t <= 0) continue;
            nvgBeginPath(vg);
            nvgRoundedRect(vg, -wide, -wide, 2 * wide, 2 * wide, corner + aurore::dp(40) * t);
            nvgGlobalAlpha(vg, (1 - t) * 0.8f * all);
            nvgStrokePaint(vg, light);
            nvgStrokeWidth(vg, thick * (1 - 0.7f * t));
            nvgStroke(vg);
        }
    nvgRestore(vg);
}

void ReadingCovers::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext* ctx)
{
    // 1 as the newest enters from the right, 0 once it is in the middle
    float behind = 0, gleam = 1;
    const bool         moves = reading_moves(), night = aurore::Application::getThemeVariant() == aurore::ThemeVariant::DARK;
    const aurore::Time now = motion::now();
    if (!moves || !this->last) this->shown = this->share;
    else this->shown += (this->share - this->shown) * (1 - std::exp(-(float)(now - this->last) / (this->share >= 1 ? 170000.0f : 350000.0f)));
    this->last = now;
    if (this->since) {
        const float t = motion::progress(this->since, SLIDE_US);
        behind = 1 - motion::ease_out(t);
        gleam = motion::progress(this->since + (aurore::Time)(SLIDE_US * 0.6f), GLEAM_US);
        if (t >= 1 && gleam >= 1) this->since = 0;
    }
    const float     cx = x + width / 2, cy = y + height / 2, round = aurore::dp(ROUND);
    const NVGcolor  well = ctx->theme["cadran/well"], line = ctx->theme["cadran/line"];
    const auto square = [&](const Spot& s, int texture, float how) {
        const float side = aurore::dp(s.side), left_edge = cx + aurore::dp(s.x) - side / 2, top = cy - side / 2;
        how *= s.alpha * this->getAlpha();
        if (how <= 0) return;
        const float corner = round * s.side / LARGE;
        nvgSave(vg);
        nvgGlobalAlpha(vg, how);
        if (texture && s.side > SMALL + 1) {   // it stands over the sky
            const float soft = aurore::dp(34), drop = aurore::dp(12), how_near = (s.side - SMALL) / (LARGE - SMALL);
            nvgBeginPath(vg);
            nvgRect(vg, left_edge - soft, top - soft, side + 2 * soft, side + 2 * soft + drop);
            nvgFillPaint(vg, nvgBoxGradient(vg, left_edge, top + drop, side, side, corner, soft, nvgRGBAf(0, 0.02f, 0.06f, (night ? 0.5f : 0.22f) * how_near), nvgRGBAf(0, 0.02f, 0.06f, 0)));
            nvgFill(vg);
        }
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
    for (size_t i = this->tiles.size(); i-- > 0;) square(spot(behind - (float)i), this->tiles[i], 1);
    if (gleam < 1 && gleam > 0) {
        // Across the cover at rest, from a corner to the other
        const float side = aurore::dp(LARGE), x0 = cx - side / 2, y0 = cy - side / 2, at = (gleam * 2.6f - 0.8f) * side, wide = side * 0.30f;
        nvgSave(vg);
        nvgIntersectScissor(vg, x0, y0, side, side);
        for (const float way : { -1.0f, 1.0f }) {
            const float a = at, b = at + way * wide;
            nvgBeginPath(vg);
            nvgMoveTo(vg, x0 + a, y0);
            nvgLineTo(vg, x0 + b, y0);
            nvgLineTo(vg, x0 + b - side * 0.45f, y0 + side);
            nvgLineTo(vg, x0 + a - side * 0.45f, y0 + side);
            nvgClosePath(vg);
            // Square to the band's edge
            const float nx = 0.912f * wide * 0.912f, ny = 0.410f * wide * 0.912f;
            nvgFillPaint(vg, nvgLinearGradient(vg, x0 + a, y0, x0 + a + way * nx, y0 + way * ny, nvgRGBAf(1, 1, 1, 0.34f * this->getAlpha()), nvgRGBAf(1, 1, 1, 0)));
            nvgShapeAntiAlias(vg, 0);
            nvgFill(vg);
            nvgShapeAntiAlias(vg, 1);
        }
        nvgRestore(vg);
    }
    this->draw_ring(vg, cx, cy, line, night);
    if (moves) aurore::Application::requestRedraw();
}
