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
#include "action/services_flow.hpp"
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
    std::ranges::copy_if(menu.read, std::back_inserter(takers), [](const auto& l) { return services_flow::offered(*l) && l->fetch.requests; });
    if (takers.empty()) return;
    const std::string group = "pulka/library/group_every"_i18n;
    if (takers.size() == 1) {
        choices->emplace_back("pulka/services/requests"_i18n, [l = takers.front()]() { services_flow::requests(l); }, "plus", takers.front()->server.name, group);
        return;
    }
    choices->emplace_back("pulka/services/requests"_i18n, [takers]() {
        klog::info("catalogue", "server menu: requests, {} server(s) take them", takers.size());
        std::vector<Choice> to;
        for (const auto& l : takers) to.emplace_back(l->server.name, [l]() { services_flow::requests(l); }, "server");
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
        // What it offers to the player first; what is set once or read now and then in a sheet of its own.
        std::vector<Choice> settings;
        bool                asks_again = false;   // one of them waits for a new sign-in
        settings.emplace_back("pulka/library/reload"_i18n, [reload = menu.reload]() {
            klog::info("catalogue", "server menu: reload");
            reload();
        }, "refresh", "", group);
        settings.emplace_back("pulka/library/edit_server"_i18n, [copy, saved = menu.saved]() { library_flow::edit(copy, saved); }, "pencil", "", group);
        // Who runs it and the person's account there, once signed in.
        if (!copy.uid.empty()) {
            const auto changed = [told = menu.access_changed, id = copy.id](bool signed_in) { told(id, signed_in); };
            const bool owed = server_sharing_flow::left_alone(copy);   // the rest would only fail
            if (!owed && server_messages_flow::shown(copy)) {
                const int unread = server_messages_flow::unread(copy);
                choices.emplace_back(kit_text::str("messages/title"), [copy, changed]() { account_flow::open_messages(copy, changed); }, "bell",
                                     unread > 0 ? kit_text::str("messages/unread", unread) : "", group);
            }
            if (menu.data && menu.data->fetch.account)
                choices.emplace_back(kit_text::str("account/title"), [copy, changed]() { account_flow::open(copy, changed); }, "user", "", group);
            if (!owed && server_backup_flow::offered_by(copy)) {
                const bool again = server_backup_flow::again(copy);
                asks_again |= again;
                settings.emplace_back("pulka/backup/title"_i18n, [copy, changed]() { server_backup_flow::open(copy, changed); }, "lock",
                                      again ? kit_text::str("account/again") : "", group);
            }
            if (server_sharing_flow::offered_by(copy)) {
                const bool again = server_sharing_flow::again(copy);
                asks_again |= again;
                settings.emplace_back(kit_text::str("sharing/title"), [copy]() { server_sharing_flow::open(copy); }, "eye",
                                      again ? kit_text::str("account/again") : "", group);
            }
            if (!owed && sent_games_flow::offered_by(copy)) {
                const bool again = sent_games_flow::again(copy);
                asks_again |= again;
                settings.emplace_back("pulka/sent/title"_i18n, [copy]() { sent_games_flow::choose(copy); }, "download",
                                      again ? kit_text::str("account/again") : sent_games_flow::accept_text(copy), group);
            }
            if (!owed && wish_sync_flow::offered_by(copy)) {
                const bool again = wish_sync_flow::again(copy);
                asks_again |= again;
                settings.emplace_back("pulka/wishes/title"_i18n, [copy]() { wish_sync_flow::choose(copy); }, "heart",
                                      again ? kit_text::str("account/again") : wish_sync_flow::state_text(copy), group);
            }
            settings.emplace_back("pulka/library/about_server"_i18n, [copy, changed]() { account_flow::open_server(copy, changed); }, "info", "", group);
        }
        // The server's services, once its catalogue is read.
        if (const auto data = menu.data; data && services_flow::offered(*data)) {
            if (data->fetch.cheats)
                choices.emplace_back("pulka/services/cheats"_i18n, [data]() { services_flow::cheats(data); }, "code", "", group);
            if (data->fetch.saves)
                choices.emplace_back("pulka/services/saves"_i18n, [data]() { services_flow::saves(data); }, "save", "", group);
            if (data->fetch.requests)
                choices.emplace_back("pulka/services/requests"_i18n, [data]() { services_flow::requests(data); }, "plus", "", group);
        }
        // Two lines are not worth a sheet of their own
        if (settings.size() <= 2) choices.insert(choices.end(), settings.begin(), settings.end());
        else
            choices.emplace_back("pulka/library/server_settings"_i18n, [settings, name = copy.name]() {
                klog::info("catalogue", "server menu: its settings, {} line(s)", settings.size());
                safe_sheet::open("pulka/library/server_settings"_i18n, settings, name);
            }, "tools", asks_again ? kit_text::str("account/again") : "", group);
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
