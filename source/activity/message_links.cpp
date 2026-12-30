// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/message_links.hpp"

#include <algorithm>
#include <charconv>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <aurore.hpp>

#include "action/account_flow.hpp"
#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/homebrew_flow.hpp"
#include "action/install_flow.hpp"
#include "action/library_flow.hpp"
#include "action/server_messages_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/services_flow.hpp"
#include "activity/tabs.hpp"
#include "tab/catalogue_tab.hpp"
#include "tab/library_tab.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace message_links
{
namespace
{
using lantern_kit::Server;
using rich_message::Button;
using Data = std::shared_ptr<const library_flow::Loaded>;

// Where the game `id` (16 hex digits, its own or of its update) is in the
// catalogue read; nothing for one it does not have.
std::optional<size_t> title_of(const Data& data, const std::string& id)
{
    uint64_t   n = 0;
    const auto end = id.data() + id.size();
    if (!data || id.size() != 16 || std::from_chars(id.data(), end, n, 16).ptr != end) return std::nullopt;
    const auto it = std::ranges::find(data->titles, library::base_of(n), &library::Title::id);
    if (it == data->titles.end()) return std::nullopt;
    return (size_t)(it - data->titles.begin());
}

bool can(const Server& server, const Button& b)
{
    const Data data = library_flow::loaded(server.id);
    switch (b.kind) {
        case Button::Kind::OPEN_TITLE:
        case Button::Kind::GET_TITLE:
            // A catalogue not read yet is when the button is pressed.
            return b.platform == "switch" && (!data || title_of(data, b.target));
        case Button::Kind::OPEN_HOMEBREW: return b.platform == "switch";
        case Button::Kind::OPEN_SCREEN:
            switch (b.screen) {
                case Button::Screen::UPDATES:
                case Button::Screen::DOWNLOADS: return true;
                // Not read yet: it is when the button is pressed.
                case Button::Screen::REQUESTS: return !data || data->fetch.requests;
                case Button::Screen::ACCOUNT: return !data || data->fetch.account;
                case Button::Screen::TELEMETRY: return server_sharing_flow::offered_by(server);
            }
            return false;
        default: return false;   // the kit's own: an answer, a link
    }
}

// `show` with the server's catalogue, read first when it is not yet; `failed`: said when it cannot be.
void with_catalogue(const Server& server, const std::string& failed, const std::function<void(const Data&)>& show)
{
    if (const Data data = library_flow::loaded(server.id)) return show(data);
    klog::debug("messages", "a button's screen: the catalogue is read first");
    library_flow::load(server, [show, failed](const Data& data, const std::string& why) {
        if (data) return show(data);
        if (!why.empty()) ui::error(failed, why);
    });
}

// The page of a game, where what the console does not have of it is offered.
void open_title(const Server& server, const std::string& id)
{
    with_catalogue(server, "pulka/notices/message_no_game"_i18n, [id](const Data& data) {
        const auto at = title_of(data, id);
        if (at) return game_page::open(data, *at);
        klog::info("messages", "the game of a button is not in the server's catalogue");
        ui::info("pulka/notices/message_no_game"_i18n);
    });
}

// The player's requests, where the answers to them are.
void open_requests(const Server& server)
{
    with_catalogue(server, "pulka/notices/message_no_requests"_i18n, [](const Data& data) {
        if (data->fetch.requests) return services_flow::requests(data);
        klog::info("messages", "the server of a button takes no requests from this account");
        ui::info("pulka/notices/message_no_requests"_i18n);
    });
}

void press(const Server& server, const Button& b)
{
    klog::info("messages", "a message's button pressed, kind {}", (int)b.kind);
    switch (b.kind) {
        case Button::Kind::OPEN_TITLE:
        case Button::Kind::GET_TITLE: return open_title(server, b.target);
        case Button::Kind::OPEN_HOMEBREW: return CatalogueTab::show_homebrew(server.id, b.target);
        case Button::Kind::OPEN_SCREEN:
            switch (b.screen) {
                case Button::Screen::UPDATES:
                    LibraryTab::preset(library::Filter::State::ToUpdate);
                    return ui::open_tab(tabs::library);
                case Button::Screen::DOWNLOADS: return ui::open_tab(tabs::downloads);
                case Button::Screen::REQUESTS: return open_requests(server);
                case Button::Screen::ACCOUNT: return account_flow::open(server);
                case Button::Screen::TELEMETRY: return server_sharing_flow::open(server);
            }
            return;
        default: return;
    }
}

// Never over what is being installed: its progress stays in sight.
bool may_show()
{
    if (install_flow::busy() || homebrew_flow::busy()) return false;
    return std::ranges::none_of(download_flow::jobs(), [](const download::Job& j) { return j.state == download::State::Running; });
}
}   // namespace

void start()
{
    server_messages_flow::App app;
    app.servers = []() {
        std::vector<Server> all = lantern_kit::load_servers();
        std::erase_if(all, server_sharing_flow::left_alone);   // no message is asked of them
        std::erase_if(all, [](const Server& s) { return s.uid.empty(); });
        return all;
    };
    app.known   = account_flow::known;
    app.name_of = [](const Server& server, const std::string& about) {
        const Data data = library_flow::loaded(server.id);
        const auto at = title_of(data, about);
        return at && !data->titles[*at].name.empty() ? data->titles[*at].name : about;
    };
    app.can           = can;
    app.press         = press;
    app.may_show      = may_show;
    app.sign_in_again = [](const Server& server, std::function<void()> done) {
        account_flow::sign_in_again(server, done ? account_flow::Changed([done](bool signed_in) {
                                                       if (signed_in) done();
                                                   })
                                                 : nullptr);
    };
    app.stop_targeting = [](const Server& server) { server_sharing_flow::open(server); };
    // The bell says it once for the account, the backups and the messages (activity/insight_notices).
    app.tell_again = false;
    server_messages_flow::start(std::move(app));
}

}   // namespace message_links
