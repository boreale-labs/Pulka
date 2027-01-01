// shelf_servers — the servers the Catalogue shows, whichever look shows it
// (tab/catalogue_tab, activity/shore_catalogue): which ones the player chose
// (tab/shelf_choice), their games as one list, and those not read yet, read one
// after the other. A server that does not answer holds nothing up: what the
// others have is shown, and why it is not there is said. One in maintenance is
// read again by itself once it is over (action/maintenance_flow). Their menu too
// (tab/server_menu). UI thread only.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>

#include <aurore/cadran/ui/guarded.hpp>

#include "action/library_flow.hpp"
#include "lantern_kit/servers.hpp"

class ShelfServers
{
  public:
    using Loaded = std::shared_ptr<const library_flow::Loaded>;
    // Why a server's catalogue could not be read, in words.
    struct Unread
    {
        std::string text;
        bool        silent = false;   // it did not answer: something the player can look at
        bool        maintenance = false;   // nor failed: it comes back by itself, `text` says until when
        std::string kept = "";        // nor missed: its games are shown as last read, and this says how they are had
        bool        terms = false;    // nor failed: what it requires is not agreed to, `text` says it (see_terms())
        std::string line() const;     // `kept`, or `text` as what failed when it did
    };

    // `changed`: a catalogue came or could not, or another choice was made: refresh() and show it.
    // `in_front`: whether the look showing them is on screen, for what comes up by itself.
    ShelfServers(std::function<void()> on_change, std::function<bool()> in_front);
    ~ShelfServers();

    // servers.json again, what was read of those shown, and those not read yet asked.
    void refresh();

    const std::vector<lantern_kit::Server>& all() const { return this->servers; }
    // The one shown alone: the one chosen, or the only one; nullptr, every one.
    const lantern_kit::Server* alone() const;
    bool                       by_server() const;   // every one, each on a row of its own

    // Their games, as they are shown: one server's, every one's together (library_flow::together) or apart; nullptr before one is read.
    const Loaded&              games() const { return this->data; }
    // How many different games `of` (indexes in games()->titles) are: apart, one two servers have is there twice.
    size_t                     different(const std::vector<size_t>& of) const;
    // The order chosen, or by name where it cannot be: a row a genre when each server has a row.
    size_t                     order() const;
    // Some server's sections can be chosen from: the one shown alone has several.
    bool                       sections() const;
    size_t                     read() const { return this->loaded; }   // how many of those shown are
    bool                       reading() const { return !this->asked.empty(); } // some are asked, their answer not come yet
    const Unread*              unread(const std::string& id) const;
    // Of those shown, the ones in maintenance: their games are as last read, when they were.
    std::vector<lantern_kit::Server> closed() const;
    // Those of what is shown that do not answer, their games as last read and had without them (lantern_app/without_server).
    std::vector<lantern_kit::Server> away() const;
    // Of those shown, the first that could not be read, one that failed before one in maintenance: nullptr when none.
    const Unread*              first_unread() const;
    // Said in place of the games when every server shown was read and none has any to give: why; "" else.
    std::string                no_games() const;
    // Those that could not be read, a line each, with its name when every one is shown.
    std::string                why() const;
    // What is shown depends on.
    std::string                key() const;

    void choose(const std::string& id, bool apart);
    void look_at(const std::string& id);   // one, for now: the choice kept stays
    void again();                          // those shown, read again
    void again(const std::string& id);     // the one that could not be, asked again
    // What a server requires, on the kit's screen; read again once it is answered.
    void see_terms(const std::string& id);
    // The first of those shown whose requirements are not agreed to, "" when none.
    std::string terms_server() const;
    // The kit's sentence of it: what it means for this app, and what brings the server back.
    std::string terms_note() const;
    void saved(const std::string& id);     // the server editor's: "" once deleted
    // The menu; `shown`: how many games are, of games()'s.
    void open_menu(size_t shown);

  private:
    void ask(const lantern_kit::Server& server);
    void show_terms(const std::string& id, bool asked_for);
    void access_changed(const std::string& id, bool signed_in);

    std::function<void()>            changed;
    std::function<bool()>            in_front;
    std::vector<lantern_kit::Server> servers;
    Loaded                           data;
    size_t                           loaded = 0;
    std::map<std::string, Unread>    failed;   // by id
    std::set<std::string>            asked;    // those whose answer has not come
    ui::Alive                        alive = ui::make_alive();
};
