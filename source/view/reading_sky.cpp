// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/reading_sky.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include <aurore/cadran/ui/effects.hpp>
#include <aurore/cadran/ui/motion.hpp>

namespace
{
constexpr float  TAU = 6.2831853f;
constexpr size_t MOST = 180;            // stars: with more games, one for several
constexpr float  FLIGHT_US = 1150000, POP_US = 650000, TINT_US = 900000, FINISH_US = 900000;
constexpr int    LIGHTS_W = 512, LIGHTS_H = 64, GLOW = 64;
constexpr int    STRIPS = 32;           // of a curtain of light, across the screen
constexpr float  WIDTH = 1280, HEIGHT = 720;
constexpr float  SKY_BOTTOM = 520;      // the hills are under it
constexpr size_t CONSTELLATION = 6;     // stars joined together, fewer when the games are few
constexpr int    TRAIL = 12;            // pieces of what a star leaves behind it on its way
constexpr int    FAR_STARS = 110;       // of the night itself, whatever the games

NVGcolor mix(NVGcolor a, NVGcolor b, float t)
{
    return nvgLerpRGBA(a, b, std::clamp(t, 0.0f, 1.0f));
}

float wave(float x)
{
    return 0.5f + 0.5f * std::sin(x);
}

// The same stars at every start: what follows the same seed.
struct Dice
{
    uint32_t state = 0x2f6e2b1;
    float    roll(float from, float to)
    {
        this->state = this->state * 1664525u + 1013904223u;
        return from + (to - from) * (float)(this->state >> 8) / (float)(1u << 24);
    }
};

// Not behind the covers nor the words, where a star would only be noise
bool free_sky(float x, float y)
{
    if (x < 36 || x > 1244 || y < 30 || y > SKY_BOTTOM - 12) return false;
    if (x > 330 && x < 950 && y > 318) return false;
    if (x > 200 && x < 1080 && y > 92 && y < 330) return false;
    return !(x > 420 && x < 860);   // the title
}

// A curtain of light: rays side by side, each from nothing at the top to its brightest near its
// foot, teal there and violet above. It repeats across, so that it can glide.
int make_lights(NVGcontext* vg)
{
    std::vector<uint8_t> rgba((size_t)LIGHTS_W * LIGHTS_H * 4);
    const NVGcolor foot = nvgRGB(94, 255, 206), middle = nvgRGB(52, 190, 226), top = nvgRGB(150, 104, 255);
    for (int i = 0; i < LIGHTS_W; i++) {
        const float a = TAU * (float)i / LIGHTS_W;
        const float ray = 0.34f + 0.30f * wave(a * 3 + 1.3f) + 0.20f * wave(a * 11 + std::sin(a * 2) * 2) + 0.16f * wave(a * 29 + std::sin(a * 5) * 1.5f);
        const float reach = 0.55f + 0.45f * wave(a * 5 + 2 * std::sin(a));   // how high this one goes
        for (int j = 0; j < LIGHTS_H; j++) {
            const float up = 1 - ((float)j + 0.5f) / LIGHTS_H;   // 0 at the foot
            const float rise = std::min(1.0f, up / 0.13f);       // its foot is soft too
            const float fade = std::max(0.0f, 1 - up / reach);
            const float alpha = ray * rise * rise * (3 - 2 * rise) * fade * fade;
            const NVGcolor c = up < 0.4f ? mix(foot, middle, up / 0.4f) : mix(middle, top, (up - 0.4f) / 0.4f);
            uint8_t* p = &rgba[((size_t)j * LIGHTS_W + (size_t)i) * 4];
            p[0] = (uint8_t)(c.r * 255 * alpha);
            p[1] = (uint8_t)(c.g * 255 * alpha);
            p[2] = (uint8_t)(c.b * 255 * alpha);
            p[3] = (uint8_t)(255 * alpha);
        }
    }
    return nvgCreateImageRGBA(vg, LIGHTS_W, LIGHTS_H, NVG_IMAGE_REPEATX | NVG_IMAGE_PREMULTIPLIED, rgba.data());
}

int make_glow(NVGcontext* vg)
{
    std::vector<uint8_t> rgba((size_t)GLOW * GLOW * 4);
    for (int j = 0; j < GLOW; j++)
        for (int i = 0; i < GLOW; i++) {
            const float dx = ((float)i + 0.5f) / GLOW * 2 - 1, dy = ((float)j + 0.5f) / GLOW * 2 - 1;
            const float in = std::max(0.0f, 1 - std::sqrt(dx * dx + dy * dy));
            const uint8_t v = (uint8_t)(255 * in * in * (3 - 2 * in));
            std::fill_n(&rgba[((size_t)j * GLOW + (size_t)i) * 4], 4, v);
        }
    return nvgCreateImageRGBA(vg, GLOW, GLOW, NVG_IMAGE_PREMULTIPLIED, rgba.data());
}

void shine(NVGcontext* vg, int image, float x, float y, float rx, float ry, NVGcolor color, float alpha)
{
    if (alpha <= 0.004f || !image) return;
    color.a = std::min(1.0f, alpha);
    NVGpaint paint = nvgImagePattern(vg, x - rx, y - ry, rx * 2, ry * 2, 0, image, 1);
    paint.innerColor = paint.outerColor = color;
    nvgBeginPath(vg);
    nvgRect(vg, x - rx, y - ry, rx * 2, ry * 2);
    nvgFillPaint(vg, paint);
    nvgShapeAntiAlias(vg, 0);
    nvgFill(vg);
    nvgShapeAntiAlias(vg, 1);
}
}   // namespace

bool reading_moves()
{
    return !effects::reduced() && !effects::still();
}

ReadingSky::ReadingSky()
{
    this->setFocusable(false);
    this->tint = this->tint_before = nvgRGB(60, 190, 190);
}

ReadingSky::~ReadingSky()
{
    for (const int image : { this->lights, this->glow })
        if (image) nvgDeleteImage(aurore::Application::getNVGContext(), image);
}

void ReadingSky::place(size_t games)
{
    this->total = games;
    this->stars.clear();
    const size_t count = std::min(games, MOST);
    // Closer together when there are many
    const float apart = std::clamp(std::sqrt(300000.0f / (float)std::max<size_t>(count, 1)) * 0.62f, 20.0f, 74.0f);
    const size_t each = std::clamp<size_t>(count / 3, 3, CONSTELLATION);
    Dice dice;
    float px = 0, py = 0;
    for (size_t i = 0; i < count; i++) {
        const bool first = i % each == 0;
        bool       found = false;
        float      x = 0, y = 0;
        bool       joined = false;
        for (int attempt = 0; attempt < 90 && !found; attempt++) {
            joined = !first && attempt < 45;   // without room beside the last one: anywhere
            if (joined) {
                const float angle = dice.roll(0, TAU), far = dice.roll(apart * 1.05f, apart * 1.7f);
                x = px + std::cos(angle) * far;
                y = py + std::sin(angle) * far * 0.8f;
            } else {
                // One side, then the other
                const bool left = (i / each) % 2 == 0;
                x = left ? dice.roll(40, 400) : dice.roll(880, 1240);
                y = dice.roll(34, SKY_BOTTOM - 20);
            }
            const float least = apart * (attempt < 70 ? 0.9f : 0.4f);
            found = free_sky(x, y) && std::ranges::none_of(this->stars, [&](const Star& s) { return std::hypot(s.x - x, s.y - y) < least; });
        }
        if (!found) break;
        this->stars.push_back({ x, y, dice.roll(1.7f, 3.3f) * (count > 90 ? 0.8f : 1), joined, this->tint });
        px = x;
        py = y;
    }
}

void ReadingSky::set_read(size_t done, size_t games, float how)
{
    if (games != this->total) {
        this->lit = 0;
        this->place(games);
    }
    this->share = how;
    const size_t now = games ? std::min(this->stars.size(), done * this->stars.size() / games) : 0;
    // Those read before the screen came are there; then each leaves its cover
    const bool fly = reading_moves() && this->last;
    for (; this->lit < now; this->lit++) {
        this->stars[this->lit].color = this->tint;
        this->stars[this->lit].since = fly ? motion::now() : 0;
    }
    aurore::Application::requestRedraw();
}

void ReadingSky::set_tint(NVGcolor color)
{
    this->tint_before = mix(this->tint_before, this->tint, motion::progress(this->tint_since, TINT_US));
    this->tint = color;
    this->tint_since = reading_moves() ? motion::now() : 0;
}

void ReadingSky::set_source(float x, float y)
{
    this->from_x = x;
    this->from_y = y;
}

void ReadingSky::finish()
{
    if (this->finished) return;
    this->finished = motion::now();
    this->share = 1;
}

void ReadingSky::draw_lights(NVGcontext* vg, double seconds, bool night)
{
    struct Curtain
    {
        float foot, tall, strength, speed, span, phase;
    };
    static constexpr std::array<Curtain, 3> CURTAINS = { {
        { 250, 250, 0.55f, 0.006f, 1.9f, 0.0f },
        { 330, 300, 0.85f, -0.009f, 1.5f, 2.1f },
        { 430, 330, 0.60f, 0.013f, 1.1f, 4.4f },
    } };
    const float t = (float)std::fmod(seconds, 3600.0);
    const float burst = this->finished && reading_moves() ? std::sin(motion::progress(this->finished, FINISH_US) * TAU / 2) : 0;
    const float strong = (0.42f + 0.58f * this->shown + 0.45f * burst) * (night ? 1.15f : 0.5f) * this->getAlpha();
    const float step = WIDTH / STRIPS;
    if (night) nvgGlobalCompositeOperation(vg, NVG_LIGHTER);
    nvgShapeAntiAlias(vg, 0);
    for (const Curtain& c : CURTAINS) {
        const auto foot = [&](float u) {   // where the curtain's foot is, u 0 to 1 across
            return c.foot + 46 * std::sin(u * 4.1f + c.phase + t * 0.16f) + 20 * std::sin(u * 9.7f - c.phase + t * 0.23f);
        };
        const float tall = c.tall * (0.72f + 0.28f * this->shown) * (1 + 0.10f * burst);
        const float glide = c.speed * t * WIDTH * c.span;
        for (int i = 0; i < STRIPS; i++) {
            const float u = (float)i / STRIPS, here = foot(u), next = foot(u + 1.0f / STRIPS);
            // It breathes: a slow wave of strength runs along it
            const float breath = 0.62f + 0.38f * std::sin((u + 0.5f / STRIPS) * 5.2f + c.phase * 2 - t * 0.35f);
            nvgSave(vg);
            nvgTransform(vg, 1, (next - here) / step, 0, 1, (float)i * step, here);
            NVGpaint paint = nvgImagePattern(vg, glide - (float)i * step, -tall, WIDTH * c.span, tall, 0, this->lights, 1);
            paint.innerColor = paint.outerColor = nvgRGBAf(1, 1, 1, std::clamp(strong * c.strength * breath, 0.0f, 1.0f));
            nvgBeginPath(vg);
            nvgRect(vg, 0, -tall, step, tall);
            nvgFillPaint(vg, paint);
            nvgFill(vg);
            nvgRestore(vg);
        }
    }
    nvgShapeAntiAlias(vg, 1);
    nvgGlobalCompositeOperation(vg, NVG_SOURCE_OVER);
}

void ReadingSky::draw_stars(NVGcontext* vg, double seconds, bool night)
{
    // Those of the night, far and still but for a slow twinkle, by three strengths
    if (night) {
        for (int level = 0; level < 3; level++) {
            Dice dice{ 77u + (uint32_t)level * 9176u };
            const float slow = reading_moves() ? 0.75f + 0.25f * std::sin((float)std::fmod(seconds, 3600.0) * (0.5f + 0.2f * (float)level) + (float)level * 2) : 1;
            nvgFillColor(vg, nvgRGBAf(0.82f, 0.94f, 1, (0.16f + 0.13f * (float)level) * slow * this->getAlpha()));
            for (int i = 0; i < FAR_STARS / 3; i++) {
                const float fx = dice.roll(0, WIDTH), fy = dice.roll(0, SKY_BOTTOM - 10), size = dice.roll(0.6f, 1.25f);
                nvgBeginPath(vg);
                nvgCircle(vg, fx, fy, size);
                nvgFill(vg);
            }
        }
    }
    const float burst = this->finished && reading_moves() ? std::sin(motion::progress(this->finished, FINISH_US) * TAU / 2) : 0;
    const float all = this->getAlpha();
    const auto  ink = [night](NVGcolor c) { return mix(c, night ? nvgRGB(255, 255, 255) : nvgRGB(10, 70, 92), night ? 0.55f : 0.35f); };
    const auto  there = [](const Star& s) { return !s.since || motion::progress(s.since, FLIGHT_US) >= 1; };

    // The constellations, in one stroke: a line comes once both its stars are there
    nvgBeginPath(vg);
    bool any = false;
    for (size_t i = 1; i < this->lit; i++) {
        const Star &a = this->stars[i - 1], &b = this->stars[i];
        if (!b.joined || !there(a) || !there(b)) continue;
        // ...and is drawn from one to the other
        const float drawn = b.since ? motion::ease_out(motion::progress(b.since + (aurore::Time)FLIGHT_US, POP_US)) : 1;
        nvgMoveTo(vg, a.x, a.y);
        nvgLineTo(vg, a.x + (b.x - a.x) * drawn, a.y + (b.y - a.y) * drawn);
        any = true;
    }
    if (any) {
        nvgStrokeWidth(vg, 1.2f);
        NVGcolor line = night ? nvgRGB(190, 240, 236) : nvgRGB(20, 104, 120);
        line.a = (night ? 0.24f : 0.26f) * (1 + burst) * all;
        nvgStrokeColor(vg, line);
        nvgStroke(vg);
    }
    for (size_t i = 0; i < this->lit; i++) {
        Star& s = this->stars[i];
        const NVGcolor core = ink(s.color);
        if (!there(s)) {
            // On its way: along an arc, a fading trail behind it
            const float t = motion::progress(s.since, FLIGHT_US);
            const float mx = (this->from_x + s.x) / 2, my = std::min(this->from_y, s.y) - 90;
            const float come = std::min(1.0f, t * 6);
            const auto  where = [&](int behind, float& px, float& py) {
                const float at = motion::ease_in_out(std::max(0.0f, t - (float)behind * 0.02f)), rest = 1 - at;
                px = rest * rest * this->from_x + 2 * rest * at * mx + at * at * s.x;
                py = rest * rest * this->from_y + 2 * rest * at * my + at * at * s.y;
            };
            float px, py, bx, by;
            nvgLineCap(vg, NVG_BUTT);
            for (int k = TRAIL; k > 0; k--) {
                where(k, bx, by);
                where(k - 1, px, py);
                const float strong = 1 - (float)k / (TRAIL + 1);
                NVGcolor    c = core;
                c.a = strong * strong * 0.8f * come * all;
                nvgBeginPath(vg);
                nvgMoveTo(vg, bx, by);
                nvgLineTo(vg, px, py);
                nvgStrokeWidth(vg, 6.5f * strong);
                nvgStrokeColor(vg, c);
                nvgStroke(vg);
            }
            shine(vg, this->glow, px, py, 34, 34, s.color, 0.9f * come * all);
            nvgBeginPath(vg);
            nvgCircle(vg, px, py, 4);
            NVGcolor head = core;
            head.a = come * all;
            nvgFillColor(vg, head);
            nvgFill(vg);
            continue;
        }
        float pop = 0;
        if (s.since) {
            const float t = motion::progress(s.since + (aurore::Time)FLIGHT_US, POP_US);
            pop = 1 - motion::ease_out(t);
        }
        const float twinkle = reading_moves() ? 0.78f + 0.22f * std::sin((float)std::fmod(seconds, 3600.0) * (0.9f + 0.13f * (float)(i % 7)) + (float)i * 1.7f) : 1;
        // The last ones keep a halo, and the largest
        if (pop > 0 || burst > 0 || i + 18 >= this->lit || s.size > 2.9f)
            shine(vg, this->glow, s.x, s.y, s.size * 7 + 30 * pop + 10 * burst, s.size * 7 + 30 * pop + 10 * burst, s.color,
                  ((night ? 0.55f : 0.45f) * twinkle + 0.45f * std::max(pop, burst)) * all);
        nvgBeginPath(vg);
        nvgCircle(vg, s.x, s.y, s.size * (1 + 0.9f * pop + 0.35f * burst));
        NVGcolor c = core;
        c.a = std::min(1.0f, twinkle + burst) * all;
        nvgFillColor(vg, c);
        nvgFill(vg);
    }
}

void ReadingSky::draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style, aurore::FrameContext*)
{
    if (!this->lights) this->lights = make_lights(vg);
    if (!this->glow) this->glow = make_glow(vg);
    const bool         night = aurore::Application::getThemeVariant() == aurore::ThemeVariant::DARK;
    const bool         moves = reading_moves();
    const aurore::Time now = motion::now();
    // `shown` closes on the share, whatever the pace of the frames
    if (!moves || !this->last) this->shown = this->share;
    else this->shown += (this->share - this->shown) * (1 - std::exp(-(float)(now - this->last) / 600000.0f));
    this->last = now;
    const double seconds = moves ? (double)now / 1e6 : 12;

    const NVGcolor color = mix(this->tint_before, this->tint, moves ? motion::ease_in_out(motion::progress(this->tint_since, TINT_US)) : 1);
    // Laid out on a screen of 1280 by 720
    nvgSave(vg);
    nvgTranslate(vg, x, y);
    nvgScale(vg, width / WIDTH, height / HEIGHT);
    this->draw_lights(vg, seconds, night);
    shine(vg, this->glow, this->from_x, this->from_y, 620, 330, color, (night ? 0.34f : 0.30f) * this->getAlpha());
    this->draw_stars(vg, seconds, night);
    nvgRestore(vg);
    if (moves) aurore::Application::requestRedraw();
}
