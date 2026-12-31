// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/kaihen.hpp"

#include <aurore.hpp>
#include <cstdlib>
#include <format>
#include <string_view>

#include "console_info.h"
#include "core/sys_platform.h"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace kaihen
{

namespace
{
#ifndef __SWITCH__
// The simulated console's kaiHEN: up to date, or as PULKA_SIM_KAIHEN_STATE says.
struct Simulated
{
    const char* release  = CONSOLE_KAIHEN_MIN;
    uint32_t    protocol = CONSOLE_KAIHEN_MIN_PROTOCOL;
};

Simulated simulated()
{
    const char*            state = std::getenv("PULKA_SIM_KAIHEN_STATE");
    const std::string_view s     = state ? state : "";
    if (s == "old") return { "20261219.1", CONSOLE_KAIHEN_MIN_PROTOCOL - 1 };
    if (s == "restart") return { CONSOLE_KAIHEN_MIN, CONSOLE_KAIHEN_MIN_PROTOCOL - 1 };
    return {};
}
#endif

ConsoleKaihen read_support()
{
    ConsoleKaihen support = ConsoleKaihen_Unknown;
#ifdef __SWITCH__
    support = console_kaihen_support_read();
#else
    if (sys_platform_get_is_switch2()) support = console_kaihen_support(simulated().protocol, simulated().release);
#endif
    if (support == ConsoleKaihen_Old || support == ConsoleKaihen_Restart)
        klog::warn("kaihen", "older than {}{}", CONSOLE_KAIHEN_MIN, support == ConsoleKaihen_Restart ? ": the card is up to date, a restart is needed" : "");
    else
        klog::debug("kaihen", "support: {}", support == ConsoleKaihen_Ok ? "ok" : "not told");
    return support;
}

// The running HEN does not change while Pulka runs: asked once.
ConsoleKaihen support()
{
    static const ConsoleKaihen s = read_support();
    return s;
}

struct Read
{
    std::string version, name;   // both "" on anything but a Switch 2
};

Read read_console()
{
    char version[32] = "", fork[12] = "";
#ifdef __SWITCH__
    if (!console_kaihen_read(version, fork)) return {};
#else
    // The simulated Switch 2 (PULKA_SIM_KAIHEN=1) has no card to read.
    if (!sys_platform_get_is_switch2()) return {};
    std::snprintf(version, sizeof(version), "%s", simulated().release);
    std::snprintf(fork, sizeof(fork), "%s", console_kaihen_fork(false, version));
#endif
    const std::string_view id = fork;
    const std::string      name = id == "sean" ? "Sean" : id == "unknown" ? "pulka/connections/fork_unknown"_i18n : std::string(id);
    klog::info("kaihen", "fork {}, release \"{}\"", id, version);
    return { version, name };
}

const Read& console()
{
    static const Read r = read_console();
    return r;
}
}   // namespace

const std::string& text()
{
    static const std::string s = []() -> std::string {
        const Read& r = console();
        if (r.name.empty()) return "";
        return r.version.empty() ? std::format("kaiHEN ({})", r.name) : std::format("kaiHEN ({}) {}", r.name, r.version);
    }();
    return s;
}

agent_plugin_flow::Kaihen plugin_support()
{
    switch (support()) {
    case ConsoleKaihen_Old: return agent_plugin_flow::Kaihen::Old;
    case ConsoleKaihen_Restart: return agent_plugin_flow::Kaihen::Restart;
    default: return agent_plugin_flow::Kaihen::Ok;
    }
}

std::string release()
{
    const Read& r = console();
    if (r.version.empty()) return "—";
    return std::format("{} ({})", r.version, r.name);
}

std::string need()
{
    switch (support()) {
    case ConsoleKaihen_Old: return aurore::getStr("pulka/connections/kaihen_old", CONSOLE_KAIHEN_MIN);
    case ConsoleKaihen_Restart: return "pulka/connections/kaihen_restart"_i18n;
    default: return "";
    }
}

std::string advice()
{
    switch (support()) {
    case ConsoleKaihen_Old: return aurore::getStr("pulka/connections/kaihen_old_about", CONSOLE_KAIHEN_MIN);
    case ConsoleKaihen_Restart: return aurore::getStr("pulka/connections/kaihen_restart_about", CONSOLE_KAIHEN_MIN);
    default: return "";
    }
}

std::string report()
{
    const std::string& t = text();
    if (t.empty()) return "";
    switch (support()) {
    case ConsoleKaihen_Old: return t + ", older than " CONSOLE_KAIHEN_MIN;
    case ConsoleKaihen_Restart: return t + ", older than " CONSOLE_KAIHEN_MIN " until a restart";
    default: return t;
    }
}

}   // namespace kaihen
