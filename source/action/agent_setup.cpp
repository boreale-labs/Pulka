// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/agent_setup.hpp"

#include <aurore.hpp>
#include <string>

#include "action/agent_manage_flow.hpp"
#include "action/agent_plugin_flow.hpp"
#include "action/component_flow.hpp"
#include "action/link_flow.hpp"
#include "action/ntp_pick_flow.hpp"
#include "action/settings_facts.hpp"
#include "ui/ui.hpp"
#include "util/boreale_folders.hpp"
#include "util/paths.hpp"
#include "core/sim_env.h"
#include "core/sys_platform.h"
#include "kit_text.hpp"
#include "util/kaihen.hpp"
#include "util/klog.hpp"

namespace agent_setup
{

namespace
{
// The romfs folder holding the agent (cmake/bundle_sysmodules.cmake); the
// desktop build reads PULKA_SIM_BUNDLED instead, to try an update.
std::string bundle_dir()
{
#ifndef __SWITCH__
    if (const char* sim = sim_env("PULKA_SIM_BUNDLED")) {
        klog::debug("agent", "bundle dir from PULKA_SIM_BUNDLED: {}", sim);
        return sim;
    }
#endif
    klog::verbose("agent", "bundle dir: {}", std::string(AURORE_ASSET("sysmodules")));
    return AURORE_ASSET("sysmodules");
}

// Under the components, what the agent does by itself: the time server it
// measures the clock against (its agent.conf follows the choice).
component_flow::More agent_settings()
{
    settings_lines::Line clock = settings_lines::value("ag_ntp", "globe", aurore::getStr("pulka/prefs/agent_ntp"), ntp_pick::current_server, [](std::function<void()> after) {
        klog::debug("prefs", "agent time server: picker opened (now {})", ntp_pick::current_server());
        ntp_pick::pick_server(std::move(after));
    });
    clock.applies = settings_facts::applies(settings_rules::Setting::AgentClock, settings_facts::agent);
    return { .title = kit_text::str("agent/title"), .lines = { clock } };
}
}   // namespace

void install()
{
    klog::debug("agent", "install: hooks wired to the agent manager");
    auto& h = agent_manage_flow::hooks();
    h.bundle_dir = bundle_dir;
    // The agent carried here keeps PlayGuard's rules where PlayGuard moves its
    // files (sd:/config/boreale/playguard/): put in place before that, it holds
    // the pauses and budgets back until PlayGuard is opened. Goes with the
    // takeover (util/boreale_folders).
    h.allowed = []() {
        if (!boreale_folders::agent_waits(paths::earlier_data_dir_of("playguard"), paths::data_dir_of("playguard"))) return true;
        klog::warn("agent", "not changed: PlayGuard has not moved its files yet");
        aurore::Dialog* dialog = ui::dialog(aurore::getStr("pulka/folders/playguard_first"));
        dialog->addButton(aurore::getStr("hints/ok"), []() {});
        dialog->open();
        return false;
    };
    h.hold = [](bool on) {
        klog::debug("agent", "hook hold({})", on);
        link_flow::hold(on);
    };
    // The turns of link_flow look for the agent again by themselves.
    h.link_back = []() {
        klog::debug("agent", "hook link_back");
        link_flow::hold(false);
    };
    // The texts are in the entries: given again with the main screen, which a
    // change of language opens anew.
    // A Switch 2 has no sysmodule: its agent is a kaiHEN plugin, on the kit's
    // own screen (from Connections), so Components offers neither the install
    // of the sysmodule nor its settings.
    if (sys_platform_get_is_switch2()) {
        agent_plugin_flow::App plugin;
        plugin.kaihen  = kaihen::plugin_support;
        plugin.release = kaihen::release;
        agent_plugin_flow::set_app(plugin);
        component_flow::set({ component_flow::probe_entry() });
        component_flow::set_more({});
    } else {
        component_flow::set({ component_flow::agent_entry(), component_flow::probe_entry() });
        component_flow::set_more(agent_settings);
    }
}

}   // namespace agent_setup
