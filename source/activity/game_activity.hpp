// GameActivity — a game's page, from the Catalogue (a server's game) or the
// Library (one on the console). On top, its banner, its icon, name and
// facts, where the console stands on it (action/game_answer), a line of its publisher and year, and chips: its genres, how many
// play it, the language Pulka speaks when the game has it, a demo. Then
// tabs (A on one, or L and R): Overview (what it is about, what to install
// of it and the caller's lines, its screenshots: A shows one on the whole
// screen, ◀ ▶ the others; its description, then more games of its
// publisher and of its genre, from the caller), Updates (the versions
// installed and newest, the newest at once, each update), Add-ons (how many
// the console has, the missing ones at once, each add-on) and Details (its
// ids, sizes, players, languages, age rating, the version installed, its
// eShop page as a QR code). Updates and Add-ons show when it has some.
//
// What Nlib API knows of it (action/nlib_flow) fills in once it answers;
// without it (config nlib_api off, offline, a game it does not know) the
// page shows what the caller gave. A game known only by its title id takes
// Nlib API's name. A line run closes the page first.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore.hpp>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/ui/ui.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "library/about.hpp"
#include "titledb/nlib.hpp"

class GameActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/game.xml");

    // Asks for an icon: the setter given, called on the UI thread with its
    // pixels (library_icons; nullptr: none).
    using IconAsk = std::function<void(library_icons::Done)>;

    // Another game the page offers (more of its publisher, of its genre).
    struct Other
    {
        std::string           name;
        IconAsk               icon;
        std::function<void()> open;
    };

    struct Page
    {
        std::string             name;
        uint64_t                title_id = 0;   // 0: unknown (Nlib API is not asked)
        std::string             note;           // a line under its facts ("" none)
        library_flow::GameLines lines;          // its tabs' lines and numbers
        IconAsk                 icon;           // nullptr: no icon to ask for
        // Its catalogue, and where it is in it; nullptr for a game no server read has.
        std::shared_ptr<const library_flow::Loaded> data;
        size_t                                      index = 0;
        // `lines` again, for what the console has now: a page left open while something of it installs.
        std::function<library_flow::GameLines()> again;
        // More games of a publisher, of a genre (Nlib API's English word):
        // the caller's, nullptr for none.
        std::function<std::vector<Other>(const std::string& publisher)> by_publisher;
        std::function<std::vector<Other>(const std::string& genre)>     by_genre;
        // The games most like it the servers have: those its server's sheet
        // names (`named`), then Atlas' (similar.json).
        std::function<std::vector<Other>(const std::vector<uint64_t>& named)> similar;
        // Its other editions the servers have, the game itself among them
        // when this is an edition (Atlas' editions.json).
        std::function<std::vector<Other>()> editions;
        // The other games of its series (Atlas' Wikidata id) the caller has.
        std::function<std::vector<Other>()> series;
    };
    // Its page: this one, or the one on a shore under the horizon look (activity/shore_page),
    // which leads to this one for all it does not say.
    static void show(Page page);
    static void show_whole(Page page);

    explicit GameActivity(Page shown) : page(std::move(shown)) {}
    ~GameActivity() override;

    void onContentAvailable() override;

  private:
    Page                     page;
    ui::Alive                alive = ui::make_alive();
    std::string              banner_asked;            // the server's wide picture the banner was asked with
    int                      banner_turn = 0;         // which asking is the last
    library::Sheet           sheet;                   // what its servers say of it (action/sheet_flow)
    std::vector<std::string> shots;                   // the screenshots up (their addresses)
    std::string              others_of;               // what the rows of more games were made from
    ui::Alive                shots_alive = ui::make_alive(), others_alive = ui::make_alive();   // false once their rows are gone
    aurore::Image*             icon = nullptr;
    aurore::Label*             title = nullptr;
    aurore::Label*             meta = nullptr;
    aurore::Label*             answer = nullptr;
    CadranIcon*              answer_icon = nullptr;
    int                      downloads_listener = 0, insights_listener = 0;
    aurore::Box*               chips = nullptr;
    std::vector<aurore::Box*>  tabs;      // the tab bar's tabs
    std::vector<aurore::Box*>  panes;     // each tab's content
    size_t                   current = 0;
    aurore::Image*             banner = nullptr;   // gp_hero's first child
    std::shared_ptr<const titledb::Details> details;

    void add_head();
    // Where the console stands on it, under its name, and how its download goes: as they are now.
    void show_answer();
    void add_tabs();
    void select(size_t tab, bool focus);
    void add_lines(aurore::Box* pane, const std::vector<ui::Choice>& lines);
    void show_details(std::shared_ptr<const titledb::Details> d);
    void show_chips();
    // The head over the banner, on a shade fading into the page.
    void over_banner();
    void fill_details_tab();
    void add_screens(const std::vector<std::string>& urls, bool nlib);
    void leave(aurore::View* box);
    // What it is about (Nlib API's, else its server's, with who wrote it), its screenshots, more games like it.
    library::About about_now() const;
    void show_about();
    void show_shots();
    void show_others();
    void show_banner();
    // Its servers answered: what changed is shown.
    void take_sheet(const library::Sheet& fresh);
    void add_others(const std::string& title, std::vector<Other> others);

    AURORE_BIND(aurore::Box,   hero,     "gp_hero");
    AURORE_BIND(aurore::Box,   head,     "gp_head");
    AURORE_BIND(aurore::Box,   tab_bar,  "gp_tabs");
    AURORE_BIND(aurore::Box,   overview, "gp_overview");
    AURORE_BIND(aurore::Box,   updates,  "gp_updates");
    AURORE_BIND(aurore::Box,   dlcs,     "gp_dlcs");
    AURORE_BIND(aurore::Box,   facts,    "gp_details");
    AURORE_BIND(aurore::Label, intro,    "gp_intro");
    AURORE_BIND(aurore::Box,   lines_box, "gp_lines");
    AURORE_BIND(aurore::Header, screens_header, "gp_screens_header");
    AURORE_BIND(aurore::Box,   screens_box, "gp_screens");
    AURORE_BIND(aurore::Label, screens_credit, "gp_screens_credit");
    AURORE_BIND(aurore::Label, intro_credit, "gp_intro_credit");
    AURORE_BIND(aurore::Header, about_header, "gp_about_header");
    AURORE_BIND(aurore::Label, summary,    "gp_summary");
    AURORE_BIND(aurore::Label, summary_credit, "gp_summary_credit");
    AURORE_BIND(aurore::Label, description, "gp_description");
    AURORE_BIND(aurore::Label, description_credit, "gp_description_credit");
    AURORE_BIND(aurore::Box,   others_box, "gp_others");
    AURORE_BIND(aurore::Label, source,   "gp_source");
};
