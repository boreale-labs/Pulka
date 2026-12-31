// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/save_restore_flow.hpp"

#include <aurore.hpp>

#include "core/platform.h"
#include "core/sys_platform.h"
#include "core/sysinfo.h"
#include "ui/ui.hpp"
#include "util/critical_section.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace save_restore_flow
{

bool refused()
{
    if (ui::refuse_read_only()) {
        klog::info("saves", "restore refused: read-only mode");
        return true;
    }
    if (sys_platform_get_is_switch2()) {
        klog::info("saves", "restore refused: Switch 2");
        ui::info("pulka/saves_local/refused_switch2"_i18n);
        return true;
    }
    SysInfo sys = {};
    sysinfo_get(&sys);
    if (sys.applet_mode && platform_game_open(nullptr)) {
        klog::info("saves", "restore refused: a game is open");
        ui::info("pulka/saves_local/refused_game"_i18n);
        return true;
    }
    return false;
}

std::mutex& mount_lock()
{
    static std::mutex lock;
    return lock;
}

save_restore::Outcome run(const CoreSaveUser& user, uint64_t title_id, const std::string& zip, const std::string& kept, std::string* why)
{
    const std::lock_guard   mounted(mount_lock());
    critical_section::Guard critical("save restore");
    const save_restore::Save save{
        [&user, title_id](bool writable, std::string* root) {
            char path[512];
            if (R_FAILED(core_save_mount(&user, title_id, writable, path, sizeof path))) return false;
            *root = path;
            return true;
        },
        []() { return R_SUCCEEDED(core_save_commit()); },
        []() { core_save_unmount(); },
    };
    return save_restore::run(save, zip, kept, "pulka/services/save_mount_failed"_i18n, why);
}

}   // namespace save_restore_flow
