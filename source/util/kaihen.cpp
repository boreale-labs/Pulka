// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/kaihen.hpp"

#include <aurore.hpp>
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
std::string read()
{
    char version[32] = "", fork[12] = "";
#ifdef __SWITCH__
    if (!console_kaihen_read(version, fork)) return "";
#else
    // The simulated Switch 2 (PULKA_SIM_KAIHEN=1) has no card to read.
    if (!sys_platform_get_is_switch2()) return "";
    std::snprintf(version, sizeof(version), "%s", "20261219.1");
    std::snprintf(fork, sizeof(fork), "%s", console_kaihen_fork(false, version));
#endif
    const std::string_view id = fork;
    const std::string      name = id == "sean" ? "Sean" : id == "unknown" ? "pulka/connections/fork_unknown"_i18n : std::string(id);
    const std::string      out = *version ? std::format("kaiHEN ({}) {}", name, version) : std::format("kaiHEN ({})", name);
    klog::info("kaihen", "fork {}, release \"{}\"", id, version);
    return out;
}
}   // namespace

const std::string& text()
{
    static const std::string s = read();
    return s;
}

}   // namespace kaihen
