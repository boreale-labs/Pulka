// server_menu — what the Catalogue offers of its servers, in a sheet: with
// several, what is shown (every one's games together, a row a server, or one of
// them), each with what it has or why nothing; what the one shown has for the
// player (its messages, the account, the cheats, the saves, the requests), its
// settings in a sheet of their own; and to add one. For either look: it is
// opened by tab/shelf_servers.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "action/library_flow.hpp"
#include "lantern_kit/servers.hpp"

namespace server_menu
{

// What a server's line says of it: how many games it has, or why it could not be read.
struct Said
{
    std::string text;
    bool        failed = false;
};

struct Menu
{
    std::vector<lantern_kit::Server>            servers;
    std::string                                 shown;   // its id; "": every one
    std::shared_ptr<const library_flow::Loaded> data;    // its catalogue, once read
    std::string                                 about;   // under the title, "": its name
    bool                                        by_server = false;   // every one, a row each
    std::map<std::string, Said>                 said;    // by id; "": every one's games together
    std::vector<std::shared_ptr<const library_flow::Loaded>> read;   // every one's catalogue read, when every one is shown
    // The first server shown whose requirements are not agreed to, `see` empty when none: what only it offers is left out.
    struct Terms
    {
        std::string           id, name;
        std::function<void()> see;
    } terms = {};

    std::function<void(const std::string& id, bool by_server)> choose;   // "" every one
    std::function<void(const std::string& id)>                 saved;    // as the server editor's: "" once deleted
    std::function<void(const std::string& id, bool signed_in)> access_changed;
    std::function<void()>                                      reload;
};
void open(Menu menu);

}   // namespace server_menu
