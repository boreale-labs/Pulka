// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/server_screen_flow.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "action/account_flow.hpp"
#include "action/companion_flow.hpp"
#include "action/download_flow.hpp"
#include "action/insights.hpp"
#include "action/library_flow.hpp"
#include "action/pairing_flow.hpp"
#include "action/sent_games_flow.hpp"
#include "action/server_backup_flow.hpp"
#include "action/server_messages_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/servers_flow.hpp"
#include "action/wish_sync_flow.hpp"
#include "kit_text.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_kit/servers.hpp"
#include "library/server_changes.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/server_card.hpp"

using namespace aurore::literals;
using lantern_kit::Server;
using settings_lines::Line;
using settings_lines::Lines;

namespace server_screen_flow
{
namespace
{
std::vector<Server>                          s_last;    // the list as last looked at
std::map<std::string, std::function<void()>> s_moved;   // to run once a server has another address

std::optional<Server> find(const std::string& id)
{
    const auto all = lantern_kit::load_servers();
    if (const Server* s = lantern_kit::find_server(all, id)) return *s;
    return std::nullopt;
}

// What Pulka has of the server `id`, on its page. `offered`: whether it has this one, the server signed in to;
// `held`: also while the server waits for an agreement, or is not used since it was refused.
Line own(const std::string& id, const char* row, const char* icon, const std::string& title, std::function<std::string(const Server&)> says,
         std::function<bool(const Server&)> offered, std::function<void(const Server&)> open, bool held = false)
{
    Line line = settings_lines::opens(row, icon, title,
                                      [id, says]() {
                                          const auto s = find(id);
                                          return s && says ? says(*s) : std::string();
                                      },
                                      [id, open]() {
                                          // Signed out since the page was drawn: nothing to open.
                                          if (const auto s = find(id); s && !s->uid.empty()) open(*s);
                                      });
    line.applies = [id, offered, held]() {
        const auto s = find(id);
        return s && !s->uid.empty() && (held || !server_sharing_flow::left_alone(*s)) && offered(*s);
    };
    return line;
}

// A service's line, in amber when it asks to sign in again.
Line service(const std::string& id, const char* row, const char* icon, const std::string& title, std::function<std::string(const Server&)> says,
             std::function<bool(const Server&)> offered, std::function<bool(const Server&)> again, std::function<void(const Server&)> open)
{
    Line line = own(
        id, row, icon, title,
        [says, again](const Server& s) { return again(s) ? kit_text::str("account/again") : says ? says(s) : std::string(); },
        std::move(offered), std::move(open));
    line.todo = [id, again]() {
        const auto s = find(id);
        return s && again(*s);
    };
    return line;
}

Lines offers(const Server& server)
{
    const std::string at = server.id;

    Line messages = own(
        at, "pg_messages", "bell", kit_text::str("messages/title"),
        [](const Server& s) {
            const int unread = server_messages_flow::unread(s);
            return unread > 0 ? kit_text::str("messages/unread", unread) : std::string();
        },
        server_messages_flow::shown, [](const Server& s) { account_flow::open_messages(s); });
    // Signed out from the account, the line stays on this page and says so: the focus is on it.
    Line account = own(
        at, "pg_account", "user", kit_text::str("account/title"),
        [](const Server& s) { return s.uid.empty() ? kit_text::str("servers/state_not_signed_in") : std::string(); },
        [](const Server&) { return true; }, [](const Server& s) { account_flow::open(s); }, true);
    account.applies = [at, was = std::make_shared<bool>(false)]() {
        const auto s = find(at);
        *was = *was || (s && !s->uid.empty());
        return s && *was;
    };
    account.act = [at, act = account.act](std::function<void()> done) {
        const auto s = find(at);
        if (s && s->uid.empty()) return servers_flow::sign_in(*s, [done](bool) { done(); });
        act(std::move(done));
    };
    Line about = own(
        at, "pg_about", "info", "pulka/library/about_server"_i18n, nullptr, [](const Server&) { return true; },
        [](const Server& s) { account_flow::open_server(s); }, true);
    Line backup = service(
        at, "pg_backups", "lock", "pulka/backup/title"_i18n, nullptr, server_backup_flow::offered_by, server_backup_flow::again,
        [](const Server& s) { server_backup_flow::open(s); });
    backup.help = "pulka/help/backups";
    Line sent = service(
        at, "pg_sent", "download", "pulka/sent/title"_i18n, sent_games_flow::accept_text, sent_games_flow::offered_by,
        sent_games_flow::again, [](const Server& s) { sent_games_flow::choose(s); });
    sent.help = "pulka/help/sent";
    Line wishes = service(
        at, "pg_wishes", "heart", "pulka/wishes/title"_i18n, wish_sync_flow::state_text, wish_sync_flow::offered_by,
        wish_sync_flow::again, [](const Server& s) { wish_sync_flow::choose(s); });
    wishes.help = "pulka/help/wishes";

    return { messages, account, sent, wishes, backup, about };
}

bool a_download_runs()
{
    return std::ranges::any_of(download_flow::jobs(), [](const download::Job& j) { return j.state == download::State::Running; });
}
}   // namespace

void look()
{
    const std::vector<Server>    now = lantern_kit::load_servers();
    const library::ServerChanges changed = library::server_changes(s_last, now);
    s_last = now;
    if (!changed.any) return;
    klog::info("servers", "the list changed: {} left, {} to read again, {} at another address", changed.left.size(), changed.stale.size(),
               changed.moved.size());
    for (const Server& s : changed.left) {
        pairing_flow::gone(s);
        lantern_app::drop_catalogue(s.id);
    }
    for (const std::string& id : changed.stale) library_flow::forget(id);
    download_flow::sources_changed();
    for (const std::string& id : changed.moved)
        if (const auto it = s_moved.find(id); it != s_moved.end()) {
            const auto run = std::move(it->second);
            s_moved.erase(it);
            klog::debug("servers", "at another address: what waited for it goes on");
            run();
        }
    insights::refresh();
    ui::refresh_shown_tab();
}

void when_moved(const std::string& id, std::function<void()> run) { s_moved[id] = std::move(run); }

void install()
{
    s_last = lantern_kit::load_servers();
    servers_flow::App app;
    app.offers = offers;
    app.note = [](const Server& s) {
        const int unread = server_messages_flow::shown(s) && !server_sharing_flow::left_alone(s) ? server_messages_flow::unread(s) : 0;
        return unread > 0 ? kit_text::str("messages/unread", unread) : std::string();
    };
    app.busy      = a_download_runs;   // it may still read with the access a new sign-in takes the place of
    app.signed_in = [](const Server& server) {
        pairing_flow::signed_in(server);
        look();
        // The other servers this one names, on the bell: the kit's question about sharing comes first.
        companion_flow::tick();
    };
    app.removed   = [](const Server&) { look(); };
    app.changed   = look;
    app.elsewhere = true;
    servers_flow::set_app(std::move(app));
    klog::debug("servers", "the kit's screen set up: {} server(s)", s_last.size());
}

}   // namespace server_screen_flow
