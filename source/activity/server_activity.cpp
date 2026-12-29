// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/server_activity.hpp"

#include <utility>

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/lantern_sign_in_flow.hpp"
#include "action/account_flow.hpp"
#include "action/pairing_flow.hpp"
#include "kit_text.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_kit/servers.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/server_address.hpp"

using namespace aurore::literals;

namespace
{
const char* const CONNECTIONS[] = { "auto", "lan", "wan" };

lantern_kit::Connection connection_at(int i)
{
    return i == 1 ? lantern_kit::Connection::Lan : i == 2 ? lantern_kit::Connection::Wan : lantern_kit::Connection::Auto;
}

int connection_index(lantern_kit::Connection c)
{
    return c == lantern_kit::Connection::Lan ? 1 : c == lantern_kit::Connection::Wan ? 2 : 0;
}

std::string connection_text(lantern_kit::Connection c)
{
    return aurore::getStr(std::string("pulka/library/connection_values/") + CONNECTIONS[connection_index(c)]);
}

std::string or_none(const std::string& text)
{
    return text.empty() ? "pulka/library/none"_i18n : text;
}

// Out of servers.json; false, and said, when it could not be written.
bool erase_server(const std::string& id)
{
    std::vector<lantern_kit::Server> kept = lantern_kit::load_servers();
    std::erase_if(kept, [&id](const lantern_kit::Server& s) { return s.id == id; });
    std::string why;
    if (!lantern_kit::save_servers(kept, &why)) {
        klog::error("library", "servers not saved after a removal: {}", why);
        ui::error("pulka/library/save_failed"_i18n, why);
        return false;
    }
    lantern_app::drop_catalogue(id);
    klog::info("library", "server removed: {} server(s) left", kept.size());
    return true;
}
}   // namespace

ServerActivity::ServerActivity(lantern_kit::Server s, bool added, std::function<void(const std::string&)> on_saved)
    : server(std::move(s)), is_new(added), saved(std::move(on_saved))
{
}

void ServerActivity::onContentAvailable()
{
    klog::info("library", "server screen opened: {}", this->is_new ? "new server" : "editing a server");
    if (auto* applet = dynamic_cast<aurore::AppletFrame*>(this->getContentView()))
        applet->setTitle(this->is_new ? "pulka/library/add_server"_i18n : "pulka/library/edit_server"_i18n);

    name->registerClickAction([this](aurore::View*) {
        ui::prompt_text("pulka/library/name"_i18n, this->server.name, 64, [this](const std::string& text) {
            klog::info("library", "server name set ({} char(s))", text.size());
            this->server.name = text;
            this->show();
        });
        return true;
    });
    lan->registerClickAction([this](aurore::View*) {
        klog::debug("library", "A: LAN address asked");
        this->ask_url(&this->server.lan_url);
        return true;
    });
    wan->registerClickAction([this](aurore::View*) {
        klog::debug("library", "A: WAN address asked");
        this->ask_url(&this->server.wan_url);
        return true;
    });
    connection->registerClickAction([this](aurore::View*) {
        std::vector<std::string> labels;
        labels.reserve(3);
        for (int i = 0; i < 3; i++) labels.push_back(connection_text(connection_at(i)));
        ui::pick("pulka/library/connection"_i18n, labels, connection_index(this->server.connection), [this](int i) {
            klog::info("library", "server connection: {} -> {}", connection_index(this->server.connection), i);
            this->server.connection = connection_at(i);
            this->show();
        });
        return true;
    });
    pairing->registerClickAction([this](aurore::View*) {
        klog::debug("library", "A: pairing, new {}, paired {}", this->is_new, !this->server.uid.empty());
        if (this->is_new) {
            ui::info("pulka/pairing/save_first"_i18n);
            return true;
        }
        if (this->server.uid.empty()) {
            pairing_flow::start(this->server, [this](bool paired) {
                klog::info("library", "pairing from the server screen: {}", paired ? "paired" : "not paired");
                if (paired) this->read_access();
            });
            return true;
        }
        this->show_account();
        return true;
    });
    save_cell->registerClickAction([this](aurore::View*) {
        klog::info("library", "A: save the server");
        this->save();
        return true;
    });
    delete_cell->registerClickAction([this](aurore::View*) {
        klog::info("library", "A: delete the server");
        this->remove();
        return true;
    });

    cadran::List list(this->getContentView(), true);
    list.apply({ { "sv_name", "tag" }, { "sv_lan", "home" }, { "sv_wan", "globe" }, { "sv_connection", "server" },
                 { "sv_pairing", "key" },
                 { "sv_save", "save" }, { "sv_delete", "trash" } });
    ui::set_visible(delete_cell, !this->is_new);
    this->show();
}

void ServerActivity::show_account()
{
    account_flow::open(this->server, ui::guarded(this->alive, [this](bool signed_in) {
                           klog::info("library", "from the account: {}", signed_in ? "signed in again" : "signed out");
                           this->read_access();
                       }));
}

void ServerActivity::read_access()
{
    // What signing in or out wrote, and nothing of what is being edited here.
    const auto all = lantern_kit::load_servers();
    if (const lantern_kit::Server* s = lantern_kit::find_server(all, this->server.id)) {
        this->server.uid   = s->uid;
        this->server.asked = s->asked;
        if (this->server.name.empty()) this->server.name = s->name;
    }
    this->show();
}

void ServerActivity::show()
{
    klog::verbose("library", "server screen refreshed: LAN {}, WAN {}, paired {}", !this->server.lan_url.empty(),
                  !this->server.wan_url.empty(), !this->server.uid.empty());
    ui::set_detail(name, or_none(this->server.name));
    ui::set_detail(lan, or_none(this->server.lan_url));
    ui::set_detail(wan, or_none(this->server.wan_url));
    ui::set_detail(connection, connection_text(this->server.connection));
    ui::set_detail(pairing, this->server.uid.empty() ? "pulka/pairing/not_paired"_i18n : "pulka/pairing/paired_state"_i18n);
}

void ServerActivity::ask_url(std::string* url)
{
    const std::string initial = url->empty() ? "https://" : *url;
    ui::prompt_text(kit_text::str("server/address_header"), initial, 1024, [this, url](const std::string& text) {
        const bool        none  = text.find_first_not_of(' ') == std::string::npos || text == "https://";
        const std::string value = none ? "" : server_address::read(text).url;
        klog::debug("library", "address typed: {} char(s)", value.size());
        if (!none && value.empty()) {
            klog::warn("library", "address refused: not an https address");
            ui::error(kit_text::str("server/https_only"));
            return;
        }
        const auto set = [this, url, value]() {
            *url = value;
            this->show();
        };
        if (value == *url || this->server.uid.empty()) return set();
        // Another server at this address: signed out of the one it was.
        klog::info("library", "address changed: signing out");
        account_flow::leave(this->server, ui::guarded(this->alive, [this, set](bool left) {
                                this->read_access();
                                if (left) set();
                            }));
    });
}

void ServerActivity::save()
{
    if (ui::refuse_read_only()) {
        klog::warn("library", "server save refused: read-only mode");
        return;
    }
    if (account_flow::leaving()) return ui::notify(kit_text::str("account/signing_out"));
    if (!lantern_kit::check_server(this->server).empty()) {
        klog::warn("library", "server save refused: {}", lantern_kit::check_server(this->server));
        ui::error("pulka/library/need_address"_i18n);
        return;
    }
    if (this->server.name.empty()) this->server.name = !this->server.lan_url.empty() ? this->server.lan_url : this->server.wan_url;
    std::vector<lantern_kit::Server> all = lantern_kit::load_servers();
    bool                         found = false;
    for (lantern_kit::Server& s : all)
        if (s.id == this->server.id) {
            s = this->server;
            found = true;
        }
    if (!found) {
        if (all.size() >= lantern_kit::MAX_SERVERS) {
            klog::warn("library", "server save refused: {} server(s) is the maximum", all.size());
            ui::error("pulka/library/too_many"_i18n);
            return;
        }
        all.push_back(this->server);
    }
    std::string why;
    const bool  saved_ok = lantern_kit::save_servers(all, &why);
    klog::debug("library", "servers saved: {}, {} server(s), new {}", saved_ok ? "ok" : "failed", all.size(), !found);
    if (!saved_ok) {
        klog::error("library", "servers not saved: {}", why);
        ui::error("pulka/library/save_failed"_i18n, why);
        return;
    }
    klog::info("library", "server {}: {} server(s) now", found ? "updated" : "added", all.size());
    const std::string id = this->server.id;
    auto              done = this->saved;
    const lantern_kit::Server paired = this->server;
    aurore::Application::popActivity(aurore::TransitionAnimation::FADE, [done, id, paired]() {
        // A server not paired yet is, right away: the person is here.
        if (paired.uid.empty()) pairing_flow::start(paired, [done, id](bool) { if (done) done(id); });
        else if (done) done(id);
    });
}

void ServerActivity::remove()
{
    if (ui::refuse_read_only()) {
        klog::warn("library", "server removal refused: read-only mode");
        return;
    }
    ui::confirm_danger(aurore::getStr("pulka/library/delete_body", this->server.name) + "\n\n" + lantern_sign_in_flow::removal_note(),
                       "pulka/library/delete"_i18n,
                       [this]() {
                           klog::debug("library", "removing a server");
                           // This screen first: what comes next (signed out, or not) is told over the one below.
                           aurore::Application::popActivity(aurore::TransitionAnimation::FADE, [server = this->server, done = this->saved]() {
                               account_flow::leave(server, [id = server.id, done](bool left) {
                                   if (left && erase_server(id) && done) done("");
                               });
                           });
                       });
}
