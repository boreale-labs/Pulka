// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/parent_code.hpp"

#include <algorithm>
#include <aurore.hpp>
#include <chrono>

#include "action/boreale_apps_logic.hpp"
#include "core/parental.h"
#include "ui/pin_backdrop.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;

namespace parent_code
{

namespace
{
// A code just typed holds for the changes made in a row, as on the screen it guards.
constexpr auto HOLDS = std::chrono::minutes(1);
std::chrono::steady_clock::time_point s_until{};
}   // namespace

bool allow()
{
    if (std::chrono::steady_clock::now() < s_until) return true;
    const auto apps = boreale_apps_logic::installed(paths::sd_root());
    if (std::ranges::none_of(apps, [](const boreale_apps_logic::App& app) { return app.module == "playguard"; })) return true;
    uint32_t rc  = 0;
    CorePin  got = CorePin_Failed;
    pin_backdrop::show(pin_backdrop::to_change());
    {
        perf::SystemApplet applet;   // the console's own screen: no freeze of Pulka's
        got = core_parental_ask_pin(&rc);
    }
    klog::info("pin", "PlayGuard's code: {} (rc 0x{:08X})", got == CorePin_Entered ? "entered" : got == CorePin_None ? "none set" : "not entered", rc);
    if (got == CorePin_Entered) s_until = std::chrono::steady_clock::now() + HOLDS;
    if (got == CorePin_Entered || got == CorePin_None) return true;
    ui::notify("pulka/linked/refused"_i18n);
    return false;
}

}   // namespace parent_code
