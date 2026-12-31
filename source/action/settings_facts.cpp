// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/settings_facts.hpp"

#include "action/component_flow.hpp"
#include "action/peer_flow.hpp"
#include "action/titledb_flow.hpp"
#include "core/capabilities.h"
#include "core/sys_platform.h"
#include "util/component_install.hpp"
#include "util/config.hpp"
#include "util/free_comm.hpp"
#include "util/paths.hpp"

namespace settings_facts
{

using settings_rules::Facts;

Facts downloads()
{
    Facts f;
    f.installer   = sys_capable(SysCap_Installer);
    f.compression = sys_capable(SysCap_Compression);
    f.switch2     = sys_platform_get_is_switch2();
    return f;
}

Facts sharing()
{
    Facts f;
    f.sharing = config::get().share_files;
    f.own_key = !peer_flow::identity().empty();
    f.paused  = !free_comm::allows(free_comm::now());
    return f;
}

Facts games()
{
    Facts f;
    f.atlas   = config::get().popular_online;
    f.sources = !config::get().title_sources.empty() || !titledb_flow::status().sources.empty();
    return f;
}

Facts agent()
{
    Facts f;
    f.switch2 = sys_platform_get_is_switch2();
    if (f.switch2) f.agent = false;   // never the Atmosphère sysmodule, even from a card moved from a Switch 1
    else if (const component_flow::Entry* e = component_flow::find("agent"))
        f.agent = component_install::state(paths::sd_root(), e->component).installed;
    return f;
}

std::function<bool()> applies(settings_rules::Setting s, Facts (*read)())
{
    return [s, read]() { return settings_rules::applies(s, read()); };
}

}   // namespace settings_facts
