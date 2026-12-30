// CatalogueTab — a library server's catalogue (action/library_flow). With no
// server yet: an empty state, to add one or find one on this network. Else
// the server shown (A: another one, change it, add one, find one, read it
// again), the search (Ⓨ too), the order (name, newest, largest,
// publisher, or shelves: a row of covers a genre, "See all" to filter by it) and the
// section when the server has several; a line saying where the catalogue
// stands (being read, why it could not be, how many games, the server's
// message); then the games as covers, a page at a time ("Show more"). A on
// a game: its page (activity/game_activity), to install the base game, an update, an add-on, or
// everything the console does not have of it at once (the base game, its
// newest update, its add-ons). A cover says when the console has the game
// (in amber when the server has a newer update), a line of the page when
// it has that item. The covers' icons come from the server, kept in the
// cache (action/library_icons).
// A game's items go to the downloads (action/download_flow, the Downloads
// tab).
// Its controls are a row of pills (Aurore's cadran ToolChip), the room below them
// the games'; the last one opens the charts (activity/charts_activity) while there
// are any. Ⓧ reads the catalogue again. What is chosen stays for this run.
// Letters typed on a keyboard go to a game by its name (view/type_to_find).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/library_flow.hpp"
#include "library/facts.hpp"
#include "lantern_kit/servers.hpp"
#include "tab/homebrew_panel.hpp"
#include "tab/shelf_servers.hpp"
#include "tab/tab_base.hpp"
#include "view/type_to_find.hpp"

class GameTile;
class ToolChip;

class CatalogueTab : public TabBase, public TypeToFind
{
  public:
    CatalogueTab();
    ~CatalogueTab() override;
    static aurore::View* create();
    // The Catalogue opened on the games `filter` keeps (a game's sheet: more
    // of its publisher, of its series): the search, section and order cleared.
    static void browse(const library::Filter& filter);
    // The Catalogue opened on `server_id`'s homebrew, with the sheet of the one
    // the server lists as `id` (a message's button).
    static void show_homebrew(const std::string& server_id, const std::string& id);

  protected:
    void refresh() override;
    Rows find_rows() override;   // letters typed go to a game, or to a homebrew

  private:
    void show_status();
    // The charts' pill, while there are any.
    void show_charts();
    // The grid built again when what it shows changed (`force`: anyway).
    void build_grid(bool force);
    void add_page();
    // The games by genre, or by server: a shelf each, its covers scrolled sideways.
    void add_genres();
    void add_servers();
    // One, its first games and what opens them all (none: they are there); `quiet`: the games without a genre known.
    void add_shelf(const std::string& name, const std::string& about, bool quiet, const std::vector<size_t>& games, std::function<void()> all);
    // One of none: why, and to try again when it can be.
    void add_note(const std::string& name, const std::string& note, std::function<void()> again, const std::string& action = "");
    aurore::Box* add_header(const std::string& name, const std::string& about, bool quiet);
    bool rows() const;   // shelves, not pages
    bool needs_facts() const;
    void open_all(std::function<void()> change);
    // A game's cover, kept in tiles (its icon on its way).
    GameTile* make_tile(size_t title);
    void open_title(size_t title);
    void pick_sort();
    void pick_filter();
    // The games the search, section, filter and order keep, as indexes in
    // shown_data->titles.
    std::vector<size_t> select() const;
    void ask_facts();
    void facts_came();
    void pick_section();
    void pick_kind();
    void search();

    cadran::List list;
    ShelfServers servers;
    std::shared_ptr<const library_flow::Loaded> shown_data;
    std::vector<size_t> selection;   // the games shown, as indexes in shown_data->titles
    size_t      built = 0;            // how many of them have a cover
    aurore::Box*  grid_row = nullptr;
    std::vector<GameTile*> tiles;     // the covers built
    std::vector<size_t> tile_titles;  // theirs, as indexes in shown_data->titles
    int         generation = 0;       // the covers' build: an icon arriving for an older one is freed
    // What the grid was built for.
    const void* built_data = nullptr;
    std::string built_key;
    std::shared_ptr<const library_flow::Installed> built_installed = std::make_shared<library_flow::Installed>();

    AURORE_BIND(aurore::Box,        empty_box, "lb_empty");
    int downloads_listener = 0;
    int nlib_listener = 0;
    uint32_t sources_seen = 0;   // nlib_flow::generation() of the list shown
    int maintenance_listener = 0;
    int insights_listener = 0;
    AURORE_BIND(aurore::Box,        bar,         "lb_bar");
    ToolChip* server_cell = nullptr;
    ToolChip* kind_cell = nullptr;
    ToolChip* search_cell = nullptr;
    ToolChip* sort_cell = nullptr;
    ToolChip* filter_cell = nullptr;
    ToolChip* section_cell = nullptr;
    ToolChip* charts_cell = nullptr;
    AURORE_BIND(aurore::Label,      status,      "lb_status");
    AURORE_BIND(aurore::Box,        grid,        "lb_grid");
    AURORE_BIND(aurore::Box,        homebrew,    "lb_homebrew");
    AURORE_BIND(aurore::Button,     more,        "lb_more");
    std::unique_ptr<HomebrewPanel> homebrew_panel;
};
