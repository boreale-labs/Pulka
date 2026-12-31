// WishesActivity — the wish list whole: for each server whose account can
// share it, how it stands and the choice (action/wish_sync_flow); then the
// games as covers, those a server has first, each with where it is found.
// Ⓐ opens a game's page, or says that no server has it yet; Ⓧ takes it off.
//
// Opened from Home's list and from Connections; the accounts are asked at
// once for what changed there.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <memory>
#include <string>
#include <vector>

#include "action/insights.hpp"

class GameTile;

namespace wished
{
// A wished game no server has yet: when it comes out, its eShop page as a
// code for a phone, and the way to take it off the list.
void open_waiting(uint64_t id, const std::string& name);
// A cover's one line for it: the day or period to come, else that no server has it.
std::string waiting_line(uint64_t id);
}   // namespace wished

class WishesActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/wishes.xml");
    ~WishesActivity() override;

    void onContentAvailable() override;
    void onResume() override;

    static void open();

  private:
    std::shared_ptr<bool>         alive = std::make_shared<bool>(true);
    int                           games_listener = 0, sync_listener = 0;
    aurore::Box*                  content = nullptr;
    aurore::Box*                  grid = nullptr;
    aurore::Button*               more = nullptr;
    std::string                   key;                // what it shows: made again when it changes
    std::vector<insights::Wished> games;
    std::vector<GameTile*>        tiles;              // the covers built, the first of them
    int                           generation = 0;     // a picture for an older build is dropped

    void      refresh();
    void      build();
    void      add_accounts(aurore::Box* box);
    void      add_page();
    GameTile* make_tile(const insights::Wished& game);

    AURORE_BIND(aurore::Box, root, "wi_root");
};
