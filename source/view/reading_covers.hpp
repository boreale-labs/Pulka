// reading_covers — the covers of the games as the first read comes to them
// (activity/reading_activity): the last one read large in the middle, those before it leaving on
// the left, smaller and fainter, and the places of those to come on the right. One slides in at a
// time, never more often than an eye follows; without motion, it is there at once.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <deque>
#include <memory>

#include <aurore.hpp>

#include "action/library_icons.hpp"

class ReadingCovers : public aurore::View
{
  public:
    static constexpr float LARGE = 176;

    ReadingCovers();
    ~ReadingCovers() override;

    // The game just read, its cover as the console gave it. The one shown last: nothing.
    void come(uint64_t id, const std::shared_ptr<const std::vector<uint8_t>>& icon);
    // How many are left after it: as many places at most on the right.
    void set_left(size_t left);

    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;

    static aurore::View* create() { return new ReadingCovers(); }

  private:
    struct Tile
    {
        uint64_t id = 0;
        int      texture = 0;
    };

    void put(uint64_t id, const library_icons::Picture& picture);

    std::deque<Tile>     tiles;   // the newest first
    size_t               left = 0;
    uint64_t             asked = 0;
    aurore::Time         since = 0;   // the newest came then, 0: at rest
    std::shared_ptr<int> alive = std::make_shared<int>(0);
};
