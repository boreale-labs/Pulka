// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/save_restore_flow.hpp"

#include <aurore.hpp>

#include "core/platform.h"
#include "core/sys_platform.h"
#include "core/sysinfo.h"
#include "saves/pending.hpp"
#include "ui/ui.hpp"
#include "util/critical_section.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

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

namespace
{
// The calls of one user's mounted save of one game; `user` outlives it.
save_restore::Save save_of(const CoreSaveUser& user, uint64_t title_id)
{
    return {
        [&user, title_id](bool writable, std::string* root) {
            char path[512];
            if (R_FAILED(core_save_mount(&user, title_id, writable, path, sizeof path))) return false;
            *root = path;
            return true;
        },
        []() { return R_SUCCEEDED(core_save_commit()); },
        []() { core_save_unmount(); },
    };
}
}   // namespace

save_restore::Outcome run(const CoreSaveUser& user, uint64_t title_id, const std::string& game, const std::string& zip,
                          const std::string& kept, std::string* why)
{
    const std::lock_guard   mounted(mount_lock());
    critical_section::Guard critical("save restore");
    save_restore::Save      save = save_of(user, title_id);
    const save_pending::Note note{ .title_id = title_id, .uid0 = user.uid[0], .uid1 = user.uid[1],
                                   .kept = kept.substr(kept.find_last_of('/') + 1), .game = game,
                                   .date = ui::today_date(), .time = ui::now_hms() };
    save.space = [&user, title_id](uint64_t* size, uint64_t* journal) {
        u64 s = 0, j = 0;
        if (R_FAILED(core_save_space(&user, title_id, &s, &j))) return false;
        *size = s;
        *journal = j;
        return true;
    };
    save.extend = [&user, title_id](uint64_t size) { return R_SUCCEEDED(core_save_extend(&user, title_id, size)); };
    save.mark = [&note](const std::string& target_sha) {
        save_pending::Note written = note;
        written.target_sha = target_sha;
        return save_pending::add(paths::data_dir(), written);
    };
    save.unmark = [&note]() { save_pending::remove(paths::data_dir(), note); };
    save.no_room = "pulka/services/save_no_room"_i18n;
    save.mark_failed = "pulka/services/save_mark_failed"_i18n;
    return save_restore::run(save, zip, kept, "pulka/services/save_mount_failed"_i18n, why);
}

save_restore::Left look(const CoreSaveUser& user, uint64_t title_id, const std::string& kept, const std::string& target_sha)
{
    const std::lock_guard mounted(mount_lock());
    return save_restore::look(save_of(user, title_id), kept, target_sha);
}

}   // namespace save_restore_flow
