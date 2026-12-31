// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/account_flow.hpp"

#include <cctype>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <aurore.hpp>
#include <aurore/cadran/util/text.hpp>

#include "action/insights.hpp"
#include "action/library_flow.hpp"
#include "action/pairing_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/server_backup_flow.hpp"
#include "action/server_messages_flow.hpp"
#include "action/server_sync_flow.hpp"
#include "action/sharing_flow.hpp"
#include "activity/server_account_activity.hpp"
#include "activity/server_info_activity.hpp"
#include "kit_text.hpp"
#include "lantern_app/account.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_kit/leaving.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/sharing.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/title_id.hpp"

namespace account_flow
{
namespace
{
// What each server said of itself in this run, by its id: its name and
// picture at once on the next screen.
std::mutex                                  s_lock;
std::map<std::string, server_space::Server> s_known;

// `id`'s entry as servers.json has it now: signing in changed it.
lantern_kit::Server current(const lantern_kit::Server& server)
{
    const auto all = lantern_kit::load_servers();
    if (const lantern_kit::Server* s = lantern_kit::find_server(all, server.id)) return *s;
    return server;
}

void changed_to(const lantern_kit::Server& server, const Changed& changed, bool signed_in)
{
    library_flow::forget(server.id);
    if (!signed_in) lantern_app::drop_catalogue(server.id);
    if (changed) return changed(signed_in);
    if (!signed_in) return;
    // Nobody is there to read it again.
    library_flow::load(current(server), [](const std::shared_ptr<const library_flow::Loaded>&, const std::string&) {
        insights::refresh();
        ui::refresh_shown_tab();
    });
}

// Pulka's own part of "Synchronise": its catalogue read again from the server.
// Ask::Once: a sign-in declined earlier in this run is not asked again.
void read_again(const lantern_kit::Server& server, std::function<void(bool)> done)
{
    library_flow::load(
        current(server),
        [done = std::move(done)](const std::shared_ptr<const library_flow::Loaded>& data, const std::string&) {
            insights::refresh();
            ui::refresh_shown_tab();
            done(data && data->away_why.empty());
        },
        library_flow::Ask::Once);
}

// A game the server gave only the title id of, by its name in its catalogue
// (`data`, null when it was not read).
void name_game(std::string* subject, const library_flow::Loaded* data)
{
    if (!data || subject->size() != 16) return;
    std::string id = *subject;
    for (char& c : id) c = (char)std::toupper((unsigned char)c);
    for (const library::Title& t : data->titles)
        if (!t.name.empty() && title_id::text(t.id) == id) {
            *subject = t.name;
            return;
        }
}

}   // namespace

server_space::Server known(const lantern_kit::Server& server)
{
    {
        const std::lock_guard hold(s_lock);
        if (const auto it = s_known.find(server.id); it != s_known.end()) return it->second;
    }
    server_space::Server s;
    s.name    = server.name;
    s.address = text::short_url(server.lan_url.empty() || server.connection == lantern_kit::Connection::Wan
                                    ? (server.wan_url.empty() ? server.lan_url : server.wan_url)
                                    : server.lan_url);
    return s;
}

void open(const lantern_kit::Server& server, Changed changed)
{
    klog::info("account", "account of a server opened, signed in {}", !server.uid.empty());
    ServerAccountActivity::Service service;
    service.server = known(server);
    service.load   = [server, data = library_flow::loaded(server.id)]() {
        lantern_kit::Platform      platform;
        server_space::AccountReply reply = lantern_app::read_account(current(server), platform.env(), platform.store());
        if (reply.account.activity)
            for (server_space::Activity& a : *reply.account.activity) name_game(&a.subject, data.get());
        return reply;
    };
    service.sign_out = [server]() {
        lantern_kit::Platform               platform;
        ServerAccountActivity::SignOutReply reply;
        const lantern_kit::Server           now = current(server);
        reply.shared = lantern_kit::Sharing::forget(now.uid);   // nothing more is sent from now on
        switch (lantern_kit::leave(now, platform.env(), platform.store(), &reply.detail)) {
            case lantern_kit::SignedOut::Everywhere:
                // The access withdrawn, the server erased what it shared.
                lantern_kit::Sharing::erased(now.uid);
                reply.how = ServerAccountActivity::SignedOut::EVERYWHERE;
                break;
            case lantern_kit::SignedOut::Later: reply.how = ServerAccountActivity::SignedOut::LATER; break;
            case lantern_kit::SignedOut::HereOnly: reply.how = ServerAccountActivity::SignedOut::HERE_ONLY; break;
            case lantern_kit::SignedOut::Failed: reply.how = ServerAccountActivity::SignedOut::FAILED; break;
        }
        return reply;
    };
    service.clear_activity = [server](std::string* why) {
        lantern_kit::Platform platform;
        return lantern_app::clear_activity(current(server), platform.env(), platform.store(), why);
    };
    service.sign_in_again = [server, changed]() { sign_in_again(server, changed); };
    service.uid           = server.uid;
    service.sync          = server_sync_flow::of(current(server), { .read = read_again, .backups = server_backup_flow::app_of(changed) });
    service.agreement     = sharing_flow::agreement_of(server);
    service.signed_out    = [server, changed]() {
        pairing_flow::forget(server);
        changed_to(server, changed, false);
    };
    if (server_messages_flow::shown(server))
        service.open_messages = [server, changed]() { open_messages(server, changed); };
    aurore::Application::pushActivity(new ServerAccountActivity(std::move(service)));
}

void choose()
{
    std::vector<lantern_kit::Server> signed_in = lantern_kit::load_servers();
    std::erase_if(signed_in, [](const lantern_kit::Server& s) { return s.uid.empty(); });
    klog::debug("account", "account asked for: {} server(s) signed in to", signed_in.size());
    if (signed_in.empty()) return;
    if (signed_in.size() == 1) return open(signed_in.front());
    std::vector<ui::Choice> lines;
    for (const lantern_kit::Server& s : signed_in) lines.emplace_back(s.name, [s]() { open(s); }, "server");
    safe_sheet::open(kit_text::str("account/title"), lines);
}

void open_messages(const lantern_kit::Server& server, Changed changed)
{
    server_messages_flow::open(server, changed ? [changed]() { changed(true); } : std::function<void()>());
}

void open_server(const lantern_kit::Server& server, Changed changed)
{
    klog::info("account", "page of a server opened");
    ServerInfoActivity::Service service;
    service.server = known(server);
    service.load   = [server]() {
        lantern_kit::Platform          platform;
        const lantern_app::ServerReply read = lantern_app::read_server(current(server), platform.env(), platform.store());
        if (read.got == server_space::Got::OK) {
            const std::lock_guard hold(s_lock);
            s_known.insert_or_assign(server.id, read.server);
        }
        return ServerInfoActivity::Reply{ read.got, library_flow::reason_text(read.detail), read.server, read.suspension };
    };
    if (const auto data = library_flow::loaded(server.id); data && data->fetch.account)
        service.open_account = [server, changed]() { open(server, changed); };
    if (server_messages_flow::shown(server)) {
        service.open_messages = [server, changed]() { open_messages(server, changed); };
        service.unread        = server_messages_flow::unread(server);
    }
    aurore::Application::pushActivity(new ServerInfoActivity(std::move(service)));
}

void sign_in_again(const lantern_kit::Server& server, Changed changed, std::function<void()> then)
{
    klog::info("account", "signing in again asked");
    pairing_flow::start(current(server), [server, changed, then](bool signed_in) {
        if (!signed_in) return;
        changed_to(server, changed, true);
        if (then) then();
    });
}

}   // namespace account_flow
