// reading_sky — the sky of the first read of the games (activity/reading_activity): northern
// lights that grow with the read, a glow in the colours of the cover being read, and a star for
// each game, which leaves its cover for its place and joins the constellation being drawn. Over the
// dawn of the light theme, the same in pastels. It moves in hand too, for this screen is seen once;
// not with the effects reduced: then everything is in its place at once.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <vector>

#include <aurore.hpp>

// Whether the first read's screen moves.
bool reading_moves();

class ReadingSky : public aurore::View
{
  public:
    ReadingSky();
    ~ReadingSky() override;

    // `share`, 0 to 1: how strong the lights are.
    void set_read(size_t done, size_t total, float share);
    // The colour of the cover in the middle.
    void set_tint(NVGcolor color);
    // Where the stars leave from, on a screen of 1280 by 720.
    void set_source(float x, float y);
    // The read is over: every star shines, the lights at their strongest.
    void finish();

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;

  private:
    struct Star
    {
        float        x, y, size;
        bool         joined;      // by a line to the one before it
        NVGcolor     color;
        aurore::Time since = 0;   // it left its cover then, 0: in its place
    };

    void place(size_t total);
    void draw_lights(NVGcontext* vg, double seconds, bool night);
    void draw_stars(NVGcontext* vg, double seconds, bool night);

    std::vector<Star> stars;      // those to come too, by turn
    size_t            lit = 0;    // how many are there, or on their way
    size_t            total = 0;
    float             share = 0, shown = 0;   // `shown` eases to `share`
    NVGcolor          tint{}, tint_before{};
    aurore::Time      tint_since = 0, finished = 0, last = 0;
    float             from_x = 640, from_y = 220;
    int               lights = 0, glow = 0;   // textures
};
