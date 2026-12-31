// ConnectionsTab — what Pulka talks to, a line each, its state at the end: the
// account on the servers signed in to, what is shared with them and Pulka's own
// encrypted backups (each there only with a server that has it), the other
// consoles (activity/console_exchange), where the games' names and pictures
// come from (activity/game_info_screens), Home Assistant, the components
// (boreale-kit's screen: the Boréale agent), and the Boréale universe
// (boreale-kit's screen: the other homebrews of this console and Boréale's
// sites), with the names of those homebrews.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <aurore/cadran/ui/cadran_list.hpp>
#include <string>
#include <vector>

#include "action/boreale_apps_logic.hpp"
#include "tab/tab_base.hpp"
#include "view/settings_rows.hpp"

class ConnectionsTab : public TabBase
{
  public:
    ConnectionsTab();
    ~ConnectionsTab() override;
    static aurore::View* create();

  protected:
    void refresh() override;

  private:
    // What a line says of a server's service, read once for all of them.
    struct Service
    {
        bool        offered = false;
        bool        again   = false;   // to be signed in to again
        std::string text{};
    };
    void                  read();
    settings_lines::Lines menu();
    settings_lines::Line  service(const char* row, const char* icon, const std::string& title, const Service& state, std::function<void()> open);

    std::string                          accounts;   // the servers signed in to
    Service                              sharing;
    Service                              backups;
    Service                              sent;
    Service                              wishes;
    std::string                          components;
    bool                                 components_todo = false;
    std::string                          linked_apps;   // the kit's one line about them
    bool                                 linked_waiting = false;
    std::vector<boreale_apps_logic::App> others;     // without Pulka

    cadran::List        list;
    settings_rows::Rows rows;
    int                 component_listener = 0;
    int                 titledb_listener   = 0;
    int                 sources_listener   = 0;
};
