// ShoreShelf — what the Library and the Catalogue are made of in the "horizon"
// look (activity/shore_library, activity/shore_catalogue): a few pills on top,
// the games' covers in a grid (or as lines, or a shelf a genre), each with its
// name and what stands out of it, and the one under the focus on a pane at the
// right (activity/shore_pane): Ⓧ gets what the console has not of it, Ⓐ opens
// its page. The homebrew (tab/homebrew_panel) has the same place and a pane
// of its own (activity/shore_homebrew_pane), when it is asked for. Letters typed on a keyboard go to a game by its name.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "action/insights.hpp"
#include "activity/shore_homebrew_pane.hpp"
#include "activity/shore_pane.hpp"
#include "activity/shore_parts.hpp"
#include "tab/homebrew_panel.hpp"
#include "view/type_to_find.hpp"

// The game under the focus when a place was left; `server`: whose shelf it was on ("" else).
struct LastGame
{
    uint64_t    id = 0;
    std::string server;
};

class ShoreShelf : public shore_parts::Place
{
  public:
    ~ShoreShelf() override;

  protected:
    struct Entry
    {
        uint64_t                    id = 0;
        std::string                 name;
        insights::Pick              found;            // where a server has it
        const installed_flow::Game* own = nullptr;    // on the console (of `games`)
        library::TitleState         state;            // what its server has that the console has not
        uint64_t                    size = 0;

        bool to_get() const { return this->state.base && (this->state.update_available || this->state.dlcs_missing); }
    };
    // A shelf of its own: a genre or a server, its first games.
    struct Shelf
    {
        std::string         name;
        std::string         about;           // beside it: how many it has in all
        std::vector<size_t> games;           // indexes in `all`
        std::function<void()> see_all;       // none: they are all there
        std::string         note;            // in place of the games: why there is none,
        bool                failed = false;  // said as a failure,
        std::function<void()> again;         // and to try again
    };
    // What to do when no game is shown.
    struct Way
    {
        std::string           id, icon, text;
        std::function<void()> run;
    };

    // `last`: kept by the place for this run.
    ShoreShelf(horizon_scene::Canvas& canvas, LastGame& last);

    // The keys, once the place is made.
    void set_keys(const std::string& y_text);
    // The pills on top: made again by show(), by these.
    virtual void make_chips() = 0;
    void chip(const std::string& id, const std::string& icon, const std::string& text, bool on, std::function<void()> run);

    // Said when there is no game to show.
    struct Why
    {
        std::string title, text;
    };

    // The games to show, in order: covers, or lines (`lines`). `why`: said when there is none, and what to do then.
    void show(std::vector<size_t> games, bool lines, const Why& why, std::vector<Way> ways = {});
    void show(std::vector<Shelf> shelves);
    void show_homebrew(HomebrewPanel::What what);

    // The line under a cover, and its ink.
    virtual std::string line_of(const Entry& e, const char** ink) const = 0;
    virtual void        open_page(const Entry& e) = 0;
    virtual void        search() = 0;            // Y
    virtual void        sort_and_filter() = 0;   // −
    // More games were built, whose facts may be asked.
    virtual void        built(const std::vector<uint64_t>&) {}
    // Whether ZL and ZR step through what is shown and its order.
    virtual bool        cycles() const { return false; }
    virtual void        homebrew_listed(size_t) {}   // the homebrew shown, once read
    void                focus_chip(const std::string& id);   // there, if a pill has the focus
    bool again_chips();              // the pills made again; whether the focus was on one and none is left
    virtual bool        next_order() { return false; }
    virtual bool        next_filter() { return false; }

    static std::string lacks(const Entry& e);    // "Update available", "2 add-ons to get", "" nothing
    // What the console has, by title id: Entry::own points in it.
    void               read_console();
    const installed_flow::Game* own_of(uint64_t id) const;

    horizon_scene::Canvas& canvas;
    std::vector<Entry>     all;
    std::vector<size_t>    shown;   // indexes in `all`, in order
    std::shared_ptr<const std::vector<installed_flow::Game>> games;
    std::unique_ptr<HomebrewPanel> homebrew;
    std::shared_ptr<bool>  alive = std::make_shared<bool>(true);

  private:
    // The scrolled content: where the letters typed look for their game.
    class Content : public aurore::Box, public TypeToFind
    {
      public:
        explicit Content(ShoreShelf& shelf) : aurore::Box(aurore::Axis::COLUMN), place(shelf) {}

      protected:
        Rows find_rows() override { return this->place.find_rows(); }

      private:
        ShoreShelf& place;
    };

    TypeToFind::Rows find_rows();
    bool begin();                    // the views of before gone; whether the focus was on them
    void end(bool focused);          // the focus back
    void lay_for(bool homebrew);     // the homebrew's views in place of the games', the pills in their room
    void add_page();                 // more of the grid, as the focus nears its end
    void add_shelf(Shelf& shelf);
    static std::string shelf_of(const Entry& e);   // the server whose shelf it is on, "" elsewhere
    aurore::Box* tile(size_t game);
    aurore::Box* line(size_t game);
    void bind(aurore::Box* view, size_t game);
    void point(size_t i);            // the focus is on this one, of `tiles`
    void show_pane();
    std::string said_of(const Entry& e, const char** ink) const;   // line_of(), or that it is on its way
    void say_queued();               // the lines of the games that came to the downloads, or left them
    static std::set<uint64_t> queued_now();
    void get();
    const Entry* current() const;

    LastGame&                  last;
    std::set<uint64_t>         queued;       // the games in the downloads, not installed yet
    std::vector<aurore::View*> tiles;        // those built
    std::vector<size_t>        tile_games;   // theirs, indexes in `all`
    std::vector<aurore::Label*> tile_lines;  // what is said under their names
    size_t                     at = 0;       // in `tiles`
    size_t                     columns = 1;  // 0: shelves
    bool                       bare = false; // no game shown
    bool                       rests_on_chip = false;   // a sheet is over the place, and was opened from a pill
    int                        listener = 0;

    aurore::Box*            chips = nullptr;
    aurore::HScrollingFrame* chips_frame = nullptr;   // theirs
    aurore::ScrollingFrame* scroll = nullptr;
    Content*                content = nullptr;
    aurore::Box*            grid = nullptr;
    aurore::Label*          homebrew_status = nullptr;
    aurore::Box*            homebrew_box = nullptr;
    aurore::Box*            none = nullptr;   // in place of the games: why, what to do
    aurore::Label*          none_title = nullptr;
    aurore::Label*          none_text = nullptr;
    aurore::Box*            ways = nullptr;
    GamePane*               pane = nullptr;
    HomebrewPane*           homebrew_pane = nullptr;
};
