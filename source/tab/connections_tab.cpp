// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "tab/connections_tab.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "action/agent_plugin_flow.hpp"
#include "action/account_flow.hpp"
#include "action/component_flow.hpp"
#include "bl_relay_nx.h"
#include "action/download_flow.hpp"
#include "action/registry.hpp"
#include "action/sent_games_flow.hpp"
#include "action/server_backup_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/servers_flow.hpp"
#include "action/settings_facts.hpp"
#include "action/source_flow.hpp"
#include "action/titledb_flow.hpp"
#include "action/wish_sync_flow.hpp"
#include "activity/console_exchange.hpp"
#include "activity/homebrew_sources.hpp"
#include "activity/game_info_screens.hpp"
#include "action/link_flow.hpp"
#include "activity/link_conf_activity.hpp"
#include "core/sys_platform.h"
#include "activity/linked_apps_activity.hpp"
#include "action/parent_code.hpp"
#include "action/works_with_flow.hpp"
#include "activity/prefs_screens.hpp"
#include "activity/universe_activity.hpp"
#include "activity/without_server_screen.hpp"
#include "kit_text.hpp"
#include "lantern_kit/servers.hpp"
#include "ui/ui.hpp"
#include "util/component_install.hpp"
#include "util/config.hpp"
#include "util/kaihen.hpp"
#include "util/klog.hpp"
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
    // A Switch 2: the agent is a kaiHEN plugin, which kaiHEN starts at its launch unless that is turned off.
    Line plugin = settings_lines::opens("ha_plugin", "server", kit_text::str("agent/title"), []() {
        if (const std::string need = kaihen::need(); !need.empty()) return need;
        return bl_relay_available() ? "pulka/connections/agent_running"_i18n : agent_plugin_flow::summary();
    }, []() { agent_plugin_flow::open(); });
    plugin.applies = settings_facts::applies(Setting::AgentPlugin, settings_facts::agent);
    plugin.todo    = []() { return !kaihen::need().empty() || !bl_relay_available(); };
    plugin.help    = "pulka/help/link_agent_switch2";
    // The broker has no TLS and the agent holding the link asks before no order: said, with the way to its update.
    Line old_agent = settings_lines::opens("ha_agent_old", "shield", kit_text::str("clear/pill"), []() { return "pulka/connections/agent_old"_i18n; }, []() {
        ui::confirm(kit_text::str("clear/agent_old"), "pulka/connections/agent_old_open"_i18n, []() {
            if (sys_platform_get_is_switch2()) agent_plugin_flow::open();
            else component_flow::open("agent");
        });
    });
    old_agent.applies = []() { return link_flow::agent_old(); };
    old_agent.todo    = []() { return true; };
    return { agent, plugin, publish, broker, old_agent };
}
}   // namespace

namespace
{
// What Pulka adds to the kit's screen of the linked apps: PlayGuard's code, and the agent's page.
void set_linked_hooks()
{
    auto& hooks      = LinkedAppsActivity::hooks();
    hooks.allowed    = []() { return parent_code::allow(); };
    hooks.open_agent = []() {
        if (sys_platform_get_is_switch2()) agent_plugin_flow::open();
        else component_flow::open("agent");
    };
}
}   // namespace

ConnectionsTab::ConnectionsTab()
    : TabBase("xml/tab/connections.xml", false), list(this), rows((this->read(), this->list.content()), this->menu())
{
    klog::debug("prefs", "connections tab built");
    set_linked_hooks();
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
    // boreale-kit's screen: the other homebrews of this console, then Boréale's sites.
    Line universe = settings_lines::opens("bh_universe", "globe", kit_text::str("universe/title"), [this]() {
        std::vector<std::string> names;
        for (const App& app : this->others) names.push_back(app.name);
        return settings_lines::summary(names);
    }, []() {
        klog::info("universe", "A: the Boréale universe");
        aurore::Application::pushActivity(new UniverseActivity());
    });
    // boreale-kit's screen: the other authors' apps that use the console's link, and what each may do.
    Line linked = settings_lines::opens("pf_linked", "shield", kit_text::str("linked/title"), [this]() { return this->linked_apps; }, []() {
        klog::info("prefs", "A: linked apps");
        aurore::Application::pushActivity(new LinkedAppsActivity());
    });
    linked.applies = settings_facts::applies(Setting::Publish, settings_facts::agent);
    linked.todo    = [this]() { return this->linked_waiting; };
    linked.help    = "pulka/help/linked_apps";
    // The servers first: the kit's screen, their order and what each one offers included
    return { servers_flow::line(), account, games, list_shared, shared, backup, without_server_screen::line(), console_exchange::line(), homebrew_sources::line(), game_info_screens::line(), home, linked, parts, works_with_flow::line(), universe };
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

    const char* tone     = nullptr;
    this->linked_apps    = LinkedAppsActivity::summary(&tone);
    this->linked_waiting = tone && std::string_view(tone) == AMBER;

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
