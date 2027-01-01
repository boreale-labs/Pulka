// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/server_menu.hpp"

#include <algorithm>
#include <utility>

#include "action/account_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/sent_games_flow.hpp"
#include "action/server_backup_flow.hpp"
#include "action/server_messages_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/servers_flow.hpp"
#include "action/server_extras_flow.hpp"
#include "action/wish_sync_flow.hpp"
#include "kit_text.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace server_menu
{

namespace
{
using Choice = ui::Choice;

// What is shown, with several servers: the choice made is marked, its line in teal.
void add_views(std::vector<Choice>* choices, const Menu& menu)
{
    const auto line = [&](const std::string& id, bool by_server, const std::string& name, const char* icon) {
        const bool        chosen = id == menu.shown && by_server == menu.by_server;
        const auto        it = by_server ? menu.said.end() : menu.said.find(id);
        const bool        failed = it != menu.said.end() && it->second.failed;
        const std::string text = it == menu.said.end() ? "" : it->second.text;
        choices->emplace_back(name, [choose = menu.choose, id, by_server]() { choose(id, by_server); }, chosen ? "check" : icon, text,
                              "pulka/library/kind"_i18n, failed ? Choice::Tone::WARN : chosen ? Choice::Tone::ON : Choice::Tone::PLAIN);
    };
    line("", false, "pulka/shore/every_server"_i18n, "globe");
    line("", true, "pulka/shore/by_server"_i18n, "list");
    for (const lantern_kit::Server& one : menu.servers) line(one.id, false, one.name, "server");
}

// With every one shown: a game may be asked of any that takes requests.
void add_requests(std::vector<Choice>* choices, const Menu& menu)
{
    std::vector<std::shared_ptr<const library_flow::Loaded>> takers;
    std::ranges::copy_if(menu.read, std::back_inserter(takers), [](const auto& l) { return server_extras_flow::offered(*l) && l->fetch.requests; });
    if (takers.empty()) return;
    const std::string group = "pulka/library/group_every"_i18n;
    if (takers.size() == 1) {
        choices->emplace_back("pulka/services/requests"_i18n, [l = takers.front()]() { server_extras_flow::requests(l); }, "plus", takers.front()->server.name, group);
        return;
    }
    choices->emplace_back("pulka/services/requests"_i18n, [takers]() {
        klog::info("catalogue", "server menu: requests, {} server(s) take them", takers.size());
        std::vector<Choice> to;
        for (const auto& l : takers) to.emplace_back(l->server.name, [l]() { server_extras_flow::requests(l); }, "server");
        safe_sheet::open("pulka/services/requests"_i18n, to, "pulka/services/requests_whose"_i18n);
    }, "plus", "", group);
}
}   // namespace

void open(Menu menu)
{
    std::vector<Choice> choices;
    const lantern_kit::Server* s = lantern_kit::find_server(menu.servers, menu.shown);
    if (menu.terms.see)
        choices.emplace_back(kit_text::str("terms/see"), menu.terms.see, "eye", menu.terms.name, "", Choice::Tone::WARN);
    if (menu.servers.size() > 1) {
        add_views(&choices, menu);
        if (!s) {
            add_requests(&choices, menu);
            choices.emplace_back("pulka/library/reload"_i18n, [reload = menu.reload]() {
                klog::info("catalogue", "server menu: every one read again");
                reload();
            }, "refresh", "", "pulka/library/group_every"_i18n);
        }
    }
    if (s) {
        const lantern_kit::Server copy = *s;
        const std::string         group = "pulka/library/group_this"_i18n;
        // What it offers to the player first; what is set once or read now and then is on its page.
        bool asks_again = false;   // something there waits for a new sign-in
        // Messages and the account on it, once signed in.
        if (!copy.uid.empty()) {
            const auto changed = [told = menu.access_changed, id = copy.id](bool signed_in) { told(id, signed_in); };
            const bool owed = server_sharing_flow::left_alone(copy);   // its services would only fail
            if (server_messages_flow::shown(copy)) {
                const int unread = server_messages_flow::unread(copy);
                choices.emplace_back(kit_text::str("messages/title"), [copy, changed]() { account_flow::open_messages(copy, changed); }, "bell",
                                     unread > 0 ? kit_text::str("messages/unread", unread) : "", group);
            }
            if (menu.data && menu.data->fetch.account)
                choices.emplace_back(kit_text::str("account/title"), [copy, changed]() { account_flow::open(copy, changed); }, "user", "", group);
            asks_again = (server_backup_flow::offered_by(copy) && server_backup_flow::again(copy))
                         || (server_sharing_flow::offered_by(copy) && server_sharing_flow::again(copy))
                         || (!owed && sent_games_flow::offered_by(copy) && sent_games_flow::again(copy))
                         || (!owed && wish_sync_flow::offered_by(copy) && wish_sync_flow::again(copy));
        }
        // The server's services, once its catalogue is read.
        if (const auto data = menu.data; data && server_extras_flow::offered(*data)) {
            if (data->fetch.cheats)
                choices.emplace_back("pulka/services/cheats"_i18n, [data]() { server_extras_flow::cheats(data); }, "code", "", group);
            if (data->fetch.saves)
                choices.emplace_back("pulka/services/saves"_i18n, [data]() { server_extras_flow::saves(data); }, "save", "", group);
            if (data->fetch.requests)
                choices.emplace_back("pulka/services/requests"_i18n, [data]() { server_extras_flow::requests(data); }, "plus", "", group);
        }
        choices.emplace_back("pulka/library/reload"_i18n, [reload = menu.reload]() {
            klog::info("catalogue", "server menu: reload");
            reload();
        }, "refresh", "", group);
        choices.emplace_back("pulka/library/edit_server"_i18n, [id = copy.id]() { servers_flow::open_server(id); }, "tools",
                             asks_again ? kit_text::str("account/again") : "", group);
    }
    if (menu.servers.size() < lantern_kit::MAX_SERVERS) {
        choices.emplace_back("pulka/library/add_server"_i18n, [saved = menu.saved]() { library_flow::add(saved); }, "plus", "",
                             "pulka/library/group_add"_i18n);
        choices.emplace_back("pulka/library/discover"_i18n, [saved = menu.saved]() { library_flow::discover(saved); }, "globe",
                             "", "pulka/library/group_add"_i18n);
    }
    klog::debug("catalogue", "server menu: {} choice(s), {} server(s)", choices.size(), menu.servers.size());
    safe_sheet::open("pulka/library/server"_i18n, choices, !menu.about.empty() ? menu.about : s ? s->name : "");
}

}   // namespace server_menu
