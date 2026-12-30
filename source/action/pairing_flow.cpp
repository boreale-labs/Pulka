// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/pairing_flow.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "action/companion_flow.hpp"
#include "action/download_flow.hpp"
#include "action/lantern_sign_in_flow.hpp"
#include "action/notices.hpp"
#include "action/sent_games_flow.hpp"
#include "action/server_messages_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/wish_sync_flow.hpp"

namespace pairing_flow
{

void start(const lantern_kit::Server& server, std::function<void(bool)> done)
{
    lantern_sign_in_flow::start(
        server,
        [server, done = std::move(done)](bool ok) {
            if (ok) signed_in(server);
            if (done) done(ok);
            if (!ok) return;
            // What to share with it, as it is now in servers.json, over what is there.
            const auto all = lantern_kit::load_servers();
            if (const lantern_kit::Server* s = lantern_kit::find_server(all, server.id)) 
                // What to share first, then the other servers that this one names.
                server_sharing_flow::ask(*s, [server = *s]() { companion_flow::ask(server); });
        },
        // A download still reads with the access the new one took the place of.
        [id = server.id]() {
            return std::ranges::any_of(download_flow::jobs(), [&id](const download::Job& j) {
                return j.state == download::State::Running && j.server_id == id;
            });
        });
}

void signed_in(const lantern_kit::Server& server)
{
    notices::resolved(std::string(ACCOUNT_NOTICE) + server.id);
    server_messages_flow::forget(server);   // read again with the new access
    server_sharing_flow::forget(server);
    sent_games_flow::renew(server);
    wish_sync_flow::renew(server);
}

void gone(const lantern_kit::Server& server)
{
    notices::resolved(std::string(ACCOUNT_NOTICE) + server.id);
    server_messages_flow::forget(server);
    server_sharing_flow::forget(server);
    sent_games_flow::forget(server);
    wish_sync_flow::forget(server);
}

void forget(const lantern_kit::Server& server)
{
    lantern_sign_in_flow::forget(server);
    gone(server);
}

}   // namespace pairing_flow
