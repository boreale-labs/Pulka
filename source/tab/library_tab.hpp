// LibraryTab — the games on the console (action/installed_flow), by name, as
// covers or as a list (Ⓨ, config library_view): each one's icon and name from the console (else its catalogue's,
// else its title id), and under it what stands out: an update or add-ons a
// catalogue read this run has and the console has not (in amber), else the
// version it runs. A line on top says how many games, and how many have
// something to get (A reads them again). A on a game: its page
// (activity/game_activity), with what the catalogue that has it offers
// (library_flow::game_lines: install its update, its add-ons, everything
// missing at once), else what the console has of it; and to delete it
// (installed_flow::remove, asked first). The catalogues are the
// Catalogue tab's (action/library_flow): the shown server's is read when
// none is yet. Read again when the tab shows and when a download is
// installed; Ⓧ reads it again. A pill switches to the homebrew of the first
// server the console has (tab/homebrew_panel), those it has installed. The
// last pill exports a list to the SD card (action/export_lists). Letters typed
// on a keyboard go to a game by its name (view/type_to_find).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "action/installed_flow.hpp"
#include "action/library_icons.hpp"
#include "action/library_flow.hpp"
#include "tab/homebrew_panel.hpp"
#include "tab/tab_base.hpp"
#include "view/type_to_find.hpp"

class GameTile;
class ToolChip;

class LibraryTab : public TabBase, public TypeToFind
{
  public:
    LibraryTab();
    ~LibraryTab() override;
    static aurore::View* create();
    // The Library shown next with only the games in this state (the Home
    // tab's tiles); its order kept.
    static void preset(library::Filter::State state);
    // The Library shown next with the homebrew the console has, not the games.
    static void preset_homebrew();

  protected:
    void refresh() override;
    Rows find_rows() override;   // letters typed go to a game, or to a homebrew

  private:
    // A game of the console and where a catalogue has it.
    struct Entry
    {
        const installed_flow::Game*           game = nullptr;
        std::shared_ptr<const library_flow::Loaded> data;   // nullptr: in no catalogue read
        long                                  title = -1;    // in data->titles
        std::string                           name;
    };

    void show_games(std::shared_ptr<const std::vector<installed_flow::Game>> games);
    void add_page();
    void pick_filter();
    void pick_kind();
    void show_menu();   // what is done now and then: read again, list or covers, export
    void change_view();
    void export_list() const;
    void open(size_t i);
    void set_hints();

    std::shared_ptr<const std::vector<installed_flow::Game>> shown_games;
    std::vector<Entry>     entries;   // by name
    std::vector<aurore::View*> cells;   // each entry built, in order
    std::vector<library_icons::Done> icons;   // puts an icon on each entry built, in order
    aurore::Box*             grid_row = nullptr;   // covers: the row being filled
    aurore::Box*             rows = nullptr;       // list: the card of rows (in list_box, made once)
    size_t                 built = 0;
    int                    generation = 0;
    int                    listener = 0;
    int                    titledb_listener = 0;
    int                    nlib_listener = 0;
    uint32_t sources_seen = 0;   // nlib_flow::generation() of the list shown
    int                    popular_listener = 0;
    int                    installed_listener = 0;
    int                    titledb_opened = 0;   // titledb_flow::Status::opened when its names were read
    size_t                 done_jobs = 0;   // the downloads installed when last read: one more, read again

    AURORE_BIND(aurore::Box,    empty_box, "li_empty");
    AURORE_BIND(aurore::Box,    bar,       "li_bar");
    ToolChip* summary = nullptr;
    ToolChip* filter_cell = nullptr;
    ToolChip* kind_cell = nullptr;
    ToolChip* menu_cell = nullptr;
    AURORE_BIND(aurore::Box,    grid,      "li_grid");
    AURORE_BIND(aurore::Box,    list_box,  "li_list");
    AURORE_BIND(aurore::Button, more,      "li_more");
    AURORE_BIND(aurore::Label,  status,    "li_status");
    AURORE_BIND(aurore::Box,    homebrew,  "li_homebrew");
    std::unique_ptr<HomebrewPanel> homebrew_panel;
};
