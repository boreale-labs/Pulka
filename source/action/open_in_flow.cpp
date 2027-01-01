// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/open_in_flow.hpp"

#include <aurore.hpp>
#include <vector>

#include "lantern_app/launchers.hpp"
#include "lantern_app/nup_place.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/launcher.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace open_in_flow
{
namespace
{
using lantern_app::Launcher;
using lantern_app::LauncherId;

// Starts the launcher once Pulka is gone (hbloader runs it).
void start(const Launcher& l)
{
    if (launcher::can_launch() && launcher::launch_nro(l.nro)) {
        klog::info("open_in", "{} chosen, {} set as the next homebrew", l.key, l.nro);
        aurore::Logger::info("open in: {} ({})", l.name, l.nro);
        aurore::Application::quit();
        return;
    }
    klog::warn("open_in", "{} cannot be started from here: launch {}", l.key, launcher::can_launch());
    ui::info(aurore::getStr("pulka/library/open_in_manual", l.name));
}

void dump_dirs_then_start(const Launcher& l, const std::string& folder)
{
    const std::string root = paths::sd_root();
    if (lantern_app::dump_dirs_config_path(root, l.id).empty()) {
        klog::info("open_in", "{}: no settings folder, asked to open it once", l.key);
        ui::info(aurore::getStr("pulka/library/open_in_no_config", l.name));
        return;
    }
    if (lantern_app::dump_dirs_reads(root, l.id, folder)) {
        klog::debug("open_in", "{} already reads {}", l.key, folder);
        start(l);
        return;
    }
    ui::confirm(aurore::getStr("pulka/library/open_in_dump_dirs_body", l.name, folder, l.name), "pulka/library/open_in_dump_dirs_yes"_i18n,
                [l, folder]() {
                    if (ui::refuse_read_only()) return;
                    const lantern_app::DumpDirsApplied done = lantern_app::dump_dirs_apply(paths::sd_root(), l.id, folder);
                    if (!done.written && done.edit != lantern_app::DumpDirsEdit::Covered) {
                        klog::warn("open_in", "{}: settings not changed: {}", l.key, done.why);
                        ui::info(aurore::getStr("pulka/library/open_in_dump_dirs_failed", l.name, done.why));
                        return;
                    }
                    start(l);
                });
}

// The launcher keeps its games folder in a setting Pulka leaves alone: say which folder to choose.
void say_folder_then_start(const Launcher& l, const std::string& folder)
{
    ui::confirm(aurore::getStr("pulka/library/open_in_choose_body", l.name, folder), "pulka/library/open_in_choose_yes"_i18n,
                [l]() { start(l); });
}

// nx2-flow and N Launcher read one folder: theirs is set to the deposit folder, after the user agreed.
void games_then_start(const Launcher& l, const std::string& folder)
{
    const std::string root = paths::sd_root();
    if (lantern_app::menu_cfg_path(root, l.id).empty()) {
        klog::info("open_in", "{}: no settings folder, asked to open it once", l.key);
        ui::info(aurore::getStr("pulka/library/open_in_no_config", l.name));
        return;
    }
    const lantern_app::GamesResult now = lantern_app::games_folder_check(root, l.id, folder);
    if (now.edit == lantern_app::GamesEdit::Covered) {
        klog::debug("open_in", "{} already reads {}", l.key, folder);
        start(l);
        return;
    }
    if (now.edit != lantern_app::GamesEdit::Changed) {
        klog::info("open_in", "{}: its settings are left alone", l.key);
        say_folder_then_start(l, folder);
        return;
    }
    // Said before anything is written: what it stops listing. Pulka moves and deletes nothing.
    const std::string body = l.id == LauncherId::Nx2Flow
                                 ? aurore::getStr("pulka/library/open_in_folder_body_flow", l.name, folder, now.before)
                                 : aurore::getStr("pulka/library/open_in_folder_body", l.name, folder, now.before);
    ui::confirm(body, "pulka/library/open_in_folder_yes"_i18n, [l, folder]() {
        if (ui::refuse_read_only()) return;
        const lantern_app::GamesApplied done = lantern_app::games_folder_apply(paths::sd_root(), l.id, folder);
        if (!done.written && done.edit != lantern_app::GamesEdit::Covered) {
            klog::warn("open_in", "{}: settings not changed: {}", l.key, done.why);
            ui::info(aurore::getStr("pulka/library/open_in_folder_failed", l.name, done.why));
            return;
        }
        start(l);
    });
}

// The folder the files are in: the setting may have changed since they were placed.
std::string folder_of(const std::vector<std::string>& files)
{
    if (!files.empty())
        for (const std::string& folder : { lantern_app::deposit(), std::string(lantern_app::NX2FLOW_DEPOSIT),
                                           std::string(lantern_app::DEFAULT_DEPOSIT), std::string(lantern_app::LAUNCHER_DEPOSIT) })
            if (files.front().starts_with(folder)) return folder;
    return lantern_app::deposit();
}

void chosen(const Launcher& l, const std::vector<std::string>& files)
{
    const std::string folder = folder_of(files);
    klog::debug("open_in", "{} chosen, deposit folder {}", l.key, folder);
    switch (l.id) {
    case LauncherId::SeedSwap:
    case LauncherId::Kgi: dump_dirs_then_start(l, folder); return;
    case LauncherId::Nx2Flow:
    case LauncherId::NLauncher: games_then_start(l, folder); return;
    case LauncherId::Nx2BreRun: break;
    }
    if (lantern_app::launcher_reads(paths::sd_root(), l.id, folder)) start(l);
    else say_folder_then_start(l, folder);
}
}   // namespace

void open(const std::string& name, const std::vector<std::string>& files)
{
    const std::vector<Launcher> installed = lantern_app::installed_launchers(paths::sd_root());
    const std::vector<Launcher> found = lantern_app::launchers_taking(installed, files);
    klog::info("open_in", "\"{}\": {} launcher(s) found, {} read its files", name, installed.size(), found.size());
    if (installed.empty()) {
        ui::info("pulka/library/open_in_none"_i18n);
        return;
    }
    if (found.empty()) {
        ui::info("pulka/library/open_in_no_reader"_i18n);
        return;
    }
    if (found.size() == 1) {
        chosen(found[0], files);
        return;
    }
    std::vector<std::string> names;
    for (const Launcher& l : found) names.emplace_back(l.name);
    ui::pick(aurore::getStr("pulka/library/open_in_title", name), names, 0, [found, files](int i) { chosen(found[(size_t)i], files); });
}

}   // namespace open_in_flow
