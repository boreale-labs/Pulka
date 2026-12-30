// ShorePage — a game's page under the "horizon" look: its banner over the
// lake, its name, where the console stands on it in one line
// (action/game_answer) and what it is about; a pane with what there is to install
// of it, each line taken or not (Ⓐ), what the chosen ones weigh and the room
// left on the SD card then; under the shore its score, its year, its
// players, its language. One button gets what is chosen, another starts the
// game. In the downloads, the pane follows it: how far it is, each of its
// packages, and the first button pauses it or gets it going again. Ⓧ shows its
// screenshots, Ⓡ its whole page (activity/game_activity): its description,
// every update and add-on, its details, more games like it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "library/about.hpp"
#include "action/game_answer.hpp"
#include "action/group_progress.hpp"
#include "activity/game_activity.hpp"
#include "activity/shore_parts.hpp"
#include "view/horizon_parts.hpp"

class ShorePage : public aurore::Activity
{
  public:
    using Page = GameActivity::Page;

    explicit ShorePage(Page shown);
    ~ShorePage() override;

    aurore::View* createContentView() override;
    void          onContentAvailable() override;

    static void show(Page page);

  private:
    // Something to install: a package, or several of the add-ons on one line.
    struct Line
    {
        std::string         name;
        std::vector<size_t> items;
        uint64_t            size = 0;
        bool                taken = true;
        aurore::View*       mark = nullptr;
    };

    void lay();            // the pane and the buttons, made again when the downloads take the game or end it
    void read_lines();
    std::string short_name(const std::string& name) const;
    void add_pane();
    void add_lines(aurore::Box* pane);
    void add_console(aurore::Box* pane);
    void add_download(aurore::Box* pane, const download::Group& group);
    void show_download(const download::Group& group);
    void show_answer();
    void refresh();        // the downloads moved, or the console's games were read again
    std::string look() const;   // what lay() depends on
    game_answer::Game game() const;
    void show_facts();
    void tell();           // what it is about, with who wrote it
    void offer_shots();
    library::About about_now() const;    // Ⓧ: Nlib API's screenshots, else its server's
    void take_sheet(const library::Sheet& fresh);
    void add_buttons();
    void show_choice();
    void install();
    void open_more();
    void open_whole();
    void wear();

    Page                              page;
    std::vector<Line>                 lines;
    library::Sheet                    sheet;             // what its servers say of it (action/sheet_flow)
    std::shared_ptr<const titledb::Details> details;
    std::vector<std::string>          shots;             // the screenshots' addresses
    std::string                       laid;              // look(), when it was laid out
    std::optional<download::Group>    coming;            // its packages in the downloads, not installed yet
    std::shared_ptr<const library_flow::Installed> had;  // what the console had when `page.lines` were made
    int                               listener = 0, insights_listener = 0, maintenance_listener = 0;
    horizon_scene::Screen*            screen = nullptr;
    std::unique_ptr<shore_parts::Sky> sky;
    aurore::Box*                      words = nullptr;     // the name, what it is about
    aurore::Label*                    about = nullptr;
    aurore::Label*                    credit = nullptr;
    CadranIcon*                       answer_icon = nullptr;
    aurore::Label*                    answer = nullptr;
    std::string                       answer_look;   // its icon and its ink
    aurore::Label*                    stage = nullptr;     // the download's: its state, how far, how fast
    aurore::Label*                    far = nullptr;
    aurore::Label*                    pace = nullptr;
    std::vector<aurore::Label*>       parts;               // ... and its packages'
    aurore::Box*                      pane = nullptr;
    horizon_parts::Actions*           buttons = nullptr;
    aurore::Label*                    go = nullptr;        // the first button's words
    aurore::Label*                    total = nullptr;
    aurore::Label*                    left = nullptr;
    aurore::View*                     room = nullptr;      // the SD card's bar
    aurore::Box*                      facts = nullptr;
    std::shared_ptr<bool>             alive = std::make_shared<bool>(true);
};
