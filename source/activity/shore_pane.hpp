// GamePane — the game under the focus, at the right of a grid of covers in the
// "horizon" look (activity/shore_shelf): its banner, who made it and what it is
// about, which servers have it when there are several, what the console has of
// it, and what one can get of it (Ⓧ) before opening its page (Ⓐ).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "action/insights.hpp"
#include "activity/shore_parts.hpp"
#include "view/horizon_parts.hpp"

class GamePane : public horizon_parts::Glass
{
  public:
    static constexpr float WIDTH = 354, HEIGHT = 454;

    struct Game
    {
        uint64_t                    id = 0;
        std::string                 name;
        insights::Pick              found;            // where a server has it
        const installed_flow::Game* own = nullptr;    // on the console
        std::string                 lacks;            // what the console has not of it, in words
        bool                        updates = false;  // a newer update is among it
    };

    GamePane(std::function<void()> take, std::function<void()> open);
    ~GamePane() override;

    void show_game(const Game& game);
    // Whether the game shown went to the downloads, or out of them, since.
    bool stale() const;

  private:
    void show_sources(const Game& game);
    void show_banner(const library_icons::Picture& picture, aurore::ImageScalingType scaling);

    shore_parts::Later    rest{ 180 };
    uint64_t              shown = 0;
    int                   asked = 0;         // the banner's
    bool                  waiting = false;   // the one shown is in the downloads
    aurore::Image*        banner = nullptr;
    aurore::Label*        name = nullptr;
    aurore::Label*        about = nullptr;   // who published it, when
    aurore::Label*        intro = nullptr;   // what it is about, once the choice rests on it
    aurore::Box*          sources = nullptr;   // the servers that have it, a line each
    int                   lines = 0;           // how many these are
    aurore::Label*        where = nullptr;
    aurore::Label*        offer = nullptr;
    shore_parts::KeyPill* take = nullptr;
    shore_parts::KeyPill* page = nullptr;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};
