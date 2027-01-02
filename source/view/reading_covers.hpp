// reading_covers — the covers of the games as the first read comes to them
// (activity/reading_activity): the last one read large in the middle, those before it leaving on
// the left, smaller and fainter, and the places of those to come on the right. One slides in at a
// time, never more often than an eye follows; without motion, it is there at once.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <utility>

#include <aurore.hpp>

#include "action/library_icons.hpp"

class ReadingCovers : public aurore::View
{
  public:
    static constexpr float LARGE = 204, TALL = 260;   // TALL: with the ring and its light

    ReadingCovers();
    ~ReadingCovers() override;

    // The game just read, its cover as the console gave it. The one shown last: nothing.
    void come(uint64_t game, const std::shared_ptr<const std::vector<uint8_t>>& icon);
    // How many are left after it: as many places at most on the right.
    void set_left(size_t left);
    // How far the read is, 0 to 1: the ring eases to it. What it shows now: ring().
    void  set_share(float share);
    float ring() const { return this->shown; }
    // The read is over: the ring spreads out and is gone.
    void finish();
    // Told the colour of each cover as it comes.
    void on_color(std::function<void(NVGcolor)> told) { this->tell_color = std::move(told); }

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;

    static aurore::View* create() { return new ReadingCovers(); }

  private:
    void put(const library_icons::Picture& picture);
    void draw_ring(NVGcontext* vg, float cx, float cy, NVGcolor track, bool night);

    std::deque<int>      tiles;   // the covers' textures, the newest first
    size_t               left = 0;
    uint64_t             asked = 0;
    aurore::Time         since = 0;   // the newest came then, 0: at rest
    aurore::Time         finished = 0, last = 0;
    float                share = 0, shown = 0;   // `shown` eases to `share`
    NVGcolor             color = nvgRGB(60, 190, 190);
    std::function<void(NVGcolor)> tell_color;
    std::shared_ptr<int> alive = std::make_shared<int>(0);
};
