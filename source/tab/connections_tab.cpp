// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/connections_tab.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "action/account_flow.hpp"
#include "action/companion_flow.hpp"
#include "action/component_flow.hpp"
#include "bl_relay_nx.h"
#include "action/download_flow.hpp"
#include "action/registry.hpp"
#include "action/sent_games_flow.hpp"
#include "action/server_backup_flow.hpp"
#include "action/server_order_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/settings_facts.hpp"
#include "action/source_flow.hpp"
#include "action/titledb_flow.hpp"
#include "action/wish_sync_flow.hpp"
#include "activity/console_exchange.hpp"
#include "activity/homebrew_sources.hpp"
#include "activity/game_info_screens.hpp"
#include "activity/link_conf_activity.hpp"
#include "activity/prefs_screens.hpp"
#include "activity/settings_activity.hpp"
#include "activity/without_server_screen.hpp"
#include "kit_text.hpp"
#include "lantern_kit/servers.hpp"
#include "ui/ui.hpp"
#include "util/component_install.hpp"
#include "util/config.hpp"
#include "util/kaihen.hpp"
#include "util/klog.hpp"
#include "util/launcher.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"
#include "view/server_card.hpp"

using namespace aurore::literals;
using boreale_apps_logic::App;
using settings_lines::Line;
using settings_lines::Lines;
using settings_rules::Setting;

namespace
{
constexpr std::string_view AMBER = "cadran/amber";

// The broker every Boréale homebrew shares (link.conf), as boreale-kit says it.
std::string broker_text()
{
    const char* color = nullptr;
    return LinkConfActivity::summary(&color);
}

// What Home Assistant's line says: an old kaiHEN first, the broker otherwise.
std::string home_says()
{
    const std::string need = kaihen::need();
    return need.empty() ? broker_text() : need;
}

// Home Assistant: Pulka's state goes there through the agent (action/link_flow),
// which the registry file tells (action/registry), and from the agent to the broker.
Lines home_assistant()
{
    Line agent = settings_lines::opens("ha_agent", "server", kit_text::str("agent/title"), []() {
        const component_flow::Entry* e = component_flow::find("agent");
        return e ? component_flow::summary(*e) : std::string();
    }, []() { component_flow::open(); });
    agent.applies = settings_facts::applies(Setting::InstallAgent, settings_facts::agent);
    agent.todo    = []() { return true; };
    agent.help    = "pulka/help/link_agent";
    Line publish = settings_lines::toggle("pf_link_publish", "upload", "pulka/prefs/link_publish"_i18n, []() { return config::get().link_publish; }, [](bool on) {
        klog::info("prefs", "link_publish: {} -> {}", config::get().link_publish, on);
        config::get().link_publish = on;
        ui::save_config();
        registry::write();
    });
    publish.applies = settings_facts::applies(Setting::Publish, settings_facts::agent);
    publish.help    = "pulka/help/link_publish";
    const Line broker = settings_lines::opens("pf_link_conf", "globe", "pulka/connections/broker"_i18n, broker_text,
                                              []() { aurore::Application::pushActivity(new LinkConfActivity()); });
    // A Switch 2: the agent is PlayGuard's to start, once each time the console is powered on.
    Line playguard = settings_lines::opens("ha_playguard", "server", kit_text::str("agent/title"), []() {
        if (const std::string need = kaihen::need(); !need.empty()) return need;
        return bl_relay_available() ? "pulka/connections/agent_running"_i18n : "pulka/connections/agent_from_playguard"_i18n;
    }, []() {
        const std::string advice = kaihen::advice();
        ui::info((advice.empty() ? "" : advice + "\n\n") + "pulka/help/link_agent_switch2/what"_i18n + "\n\n"
                 + "pulka/help/link_agent_switch2/practice"_i18n + "\n\n" + kaihen::text());
    });
    playguard.applies = settings_facts::applies(Setting::PlayGuardAgent, settings_facts::agent);
    playguard.todo    = []() { return !kaihen::need().empty() || !bl_relay_available(); };
    playguard.help    = "pulka/help/link_agent_switch2";
    return { agent, playguard, publish, broker };
}

void open_homebrew(const App& app)
{
    klog::info("boreale", "A: {} chosen, launch possible {}", app.module, launcher::can_launch());
    if (!app.nro.empty() && launcher::can_launch() && launcher::launch_nro(app.nro)) {
        aurore::Logger::info("boreale: opens {} ({})", app.module, app.nro);
        aurore::Application::quit();   // hbloader starts it as soon as Pulka exits
        return;
    }
    klog::warn("boreale", "{} cannot be started from here: nro \"{}\"", app.module, app.nro);
    ui::info(aurore::getStr("pulka/boreale/open_manual", app.name));
}

// The other homebrews, each with its version: PlayGuard's own sign, a gamepad for the rest.
void open_homebrews(const std::vector<App>& apps)
{
    klog::debug("boreale", "{} other homebrew(s) shown", apps.size());
    Lines lines;
    for (const App& app : apps)
        lines.push_back(settings_lines::value("bo_" + app.module, app.module == "playguard" ? "shield" : "gamepad", app.name, [version = app.version]() {
            return version.empty() ? std::string() : aurore::getStr("pulka/cadran/about/version", version);
        }, [app](std::function<void()>) { open_homebrew(app); }));
    SettingsActivity::open({ .id = "homebrews", .title = "pulka/boreale/others"_i18n, .lines = std::move(lines) });
}
}   // namespace

ConnectionsTab::ConnectionsTab()
    : TabBase("xml/tab/connections.xml", false), list(this), rows((this->read(), this->list.content()), this->menu())
{
    klog::debug("prefs", "connections tab built");
    this->rows.set_on_change(this->refresher());
    this->list.apply(this->rows.icons());
    // The day's check of the agent's releases, a change made from its screen; the title database's progress.
    this->component_listener = component_flow::changes().listen(this->refresher());
    this->titledb_listener   = titledb_flow::listen(ui::guarded(this->alive, [this]() { this->rows.refresh(); }));
    this->sources_listener   = source_flow::listen(ui::guarded(this->alive, [this]() { this->rows.refresh(); }));
}

ConnectionsTab::~ConnectionsTab()
{
    component_flow::changes().unlisten(this->component_listener);
    titledb_flow::unlisten(this->titledb_listener);
    source_flow::unlisten(this->sources_listener);
}

// A server's service: its line only with a server that has it, in amber when it asks to sign in again.
Line ConnectionsTab::service(const char* row, const char* icon, const std::string& title, const Service& state, std::function<void()> open)
{
    Line line = settings_lines::opens(row, icon, title, [&state]() { return state.text; }, std::move(open));
    line.applies = [&state]() { return state.offered; };
    line.todo    = [&state]() { return state.again; };
    return line;
}

Lines ConnectionsTab::menu()
{
    // The account on each server signed in to, the Catalogue's "My account" too.
    Line account = settings_lines::opens("pf_account", "user", kit_text::str("account/title"), [this]() { return this->accounts; }, []() { account_flow::choose(); });
    account.applies = [this]() { return !this->accounts.empty(); };
    const Line shared = this->service("pf_sharing", "eye", kit_text::str("sharing/title"), this->sharing, []() {
        klog::info("prefs", "A: shared with a server");
        server_sharing_flow::choose();
    });
    Line backup = this->service("pf_backups", "lock", "pulka/backup/title"_i18n, this->backups, []() { server_backup_flow::choose(); });
    backup.help = "pulka/help/backups";
    Line games = this->service("pf_sent", "download", "pulka/sent/title"_i18n, this->sent, []() {
        klog::info("prefs", "A: games sent to this console");
        sent_games_flow::choose();
    });
    games.help = "pulka/help/sent";
    Line list_shared = this->service("pf_wishes", "heart", "pulka/wishes/title"_i18n, this->wishes, []() {
        klog::info("prefs", "A: the wish list of an account");
        wish_sync_flow::choose();
    });
    list_shared.help = "pulka/help/wishes";
    const Line home = prefs_screens::section({ .id = "cn_home", .icon = "home", .title = "pulka/connections/home_assistant"_i18n, .lines = home_assistant,
                                               .says = home_says });
    // The Boréale agent: boreale-kit's Components screen (its versions, which ones go with this Pulka).
    Line parts = settings_lines::opens("pf_agent", "bolt", kit_text::str("component/title"), [this]() { return this->components; }, []() { component_flow::open(); });
    parts.todo = [this]() { return this->components_todo; };
    Line homebrews = settings_lines::opens("bh_homebrews", "gamepad", "pulka/boreale/others"_i18n, [this]() {
        std::vector<std::string> names;
        for (const App& app : this->others) names.push_back(app.name);
        return settings_lines::summary(names);
    }, [this]() { open_homebrews(this->others); });
    homebrews.applies = [this]() { return !this->others.empty(); };
    // Whose words and pictures come first when several have a game; there with two servers or more
    return { server_order_flow::line({ .elsewhere = true }), companion_flow::line(), account, games, list_shared, shared, backup, without_server_screen::line(), console_exchange::line(), homebrew_sources::line(), game_info_screens::line(), home, parts, homebrews };
}

// What the lines say, from the SD card.
void ConnectionsTab::read()
{
    this->accounts.clear();
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (!s.uid.empty()) this->accounts += (this->accounts.empty() ? "" : ", ") + s.name;

    const auto told = [](const std::vector<lantern_kit::Server>& servers, bool again, const std::string& text) {
        return Service{ .offered = !servers.empty(), .again = again, .text = again ? kit_text::str("account/again") : text };
    };
    const auto shares = server_sharing_flow::offering();
    this->sharing = told(shares, std::ranges::any_of(shares, server_sharing_flow::again), "");
    const auto    keeps = server_backup_flow::offering();
    const int64_t last  = server_backup_flow::last();
    this->backups = told(keeps, std::ranges::any_of(keeps, server_backup_flow::again), last ? server_card::ago(last) : "");

    const auto sends = sent_games_flow::offering();
    this->sent = told(sends, std::ranges::any_of(sends, sent_games_flow::again), sends.size() == 1 ? sent_games_flow::accept_text(sends.front()) : "");

    const auto lists = wish_sync_flow::offering();
    this->wishes = told(lists, std::ranges::any_of(lists, wish_sync_flow::again), lists.size() == 1 ? wish_sync_flow::state_text(lists.front()) : "");

    // The components with something to do, else those installed.
    std::vector<std::string> news, installed;
    std::string              first;
    for (const component_flow::Entry* e : component_flow::entries()) {
        const char*       color = nullptr;
        const std::string text  = component_flow::summary(*e, &color);
        if (color && color == AMBER) {
            if (news.empty()) first = kit_text::str("about/credit_line", e->title, text);
            news.push_back(e->title);
        }
        if (!e->component.developer_only && component_install::state(paths::sd_root(), e->component).installed) installed.push_back(e->title);
    }
    this->components_todo = !news.empty();
    this->components = news.size() == 1 ? first
                       : !news.empty()  ? settings_lines::summary(news)
                       : installed.empty() ? kit_text::str("component/not_installed")
                                           : settings_lines::summary(installed);

    this->others = boreale_apps_logic::installed(paths::sd_root());
    std::erase_if(this->others, [](const App& app) { return app.self; });
    klog::debug("prefs", "connections: account {}, shared {}, backups {}, components to do {}, {} other homebrew(s)", !this->accounts.empty(),
                this->sharing.offered, this->backups.offered, news.size(), this->others.size());
}

void ConnectionsTab::refresh()
{
    perf::Timed timed("Connections refresh");   // the diagnostic report's timings
    this->read();
    this->rows.refresh();
    this->list.sync();
    download_flow::show_pill();
    console_exchange::look(ui::guarded(this->alive, [this]() { this->rows.refresh(); }));
}

aurore::View* ConnectionsTab::create()
{
    return new ConnectionsTab();
}
