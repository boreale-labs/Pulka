// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/dev_tab.hpp"

#include <aurore/cadran/ui/cadran_list.hpp>

#include "action/compress_flow.hpp"
#include "action/install_flow.hpp"
#include "app.hpp"
#include "core/capabilities.h"
#include "core/sysinfo.h"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;

namespace
{
// What Pulka does its own way in boreale-kit's developer lines.
dev_rows::Hooks dev_hooks()
{
    dev_rows::Hooks h;
    h.set_dev_mode = [](bool on) { app::set_dev_mode(on); };
    h.set_read_only = [](bool on) { app::set_read_only(on); };
    // The screen is only for developer mode: back to About.
    h.dev_mode_off = []() { aurore::sync([]() { aurore::Application::popActivity(); }); };
    h.release_pr = []() { return app::release_pr(); };
    h.display_version = app::display_version;
    return h;
}
}   // namespace

DevTab::DevTab()
    : TabBase("xml/tab/dev.xml", false), rows(dev_hooks())
{
    klog::debug("dev", "developer tab built");
    // System: how Pulka was launched and where it keeps its files (readings, not switches).
    auto* system = new aurore::Header();
    system->setTitle("pulka/tools/section_system"_i18n);
    system->setMarginBottom(8);
    column->addView(system);
    const auto reading = [this](const std::string& title) {
        auto* cell = new aurore::DetailCell();
        cell->setText(title);
        cell->setFocusable(false);
        column->addView(cell);
        return cell;
    };
    build_id = rows.add_build_reading(column);   // boreale-kit's reading: version, commit, release candidate
    launch = reading("pulka/tools/mode"_i18n);
    launch->setId("dv_launch");
    data   = reading("pulka/tools/data"_i18n);
    data->setId("dv_data");
    // boreale-kit's lines: the modes, the build to install (used often, so right under the modes), the
    // reports, the measures; the first line of the modes opens a block of its own.
    const auto apart = [this](const std::function<void()>& add) {
        const size_t first = column->getChildren().size();
        add();
        if (first < column->getChildren().size()) column->getChildren()[first]->setMarginTop(24);
    };
    apart([this]() { rows.add_modes(column); });
    rows.add_build(column);
    rows.add_reports(column);
    rows.add_measures(column);

    // What only Pulka has.
    auto* installing = new aurore::Header();
    installing->setTitle("pulka/dev/section_install"_i18n);
    installing->setMarginTop(24);
    installing->setMarginBottom(8);
    column->addView(installing);
    // Raised while an install or a compression runs.
    cpu_boost = new aurore::BooleanCell();
    cpu_boost->setId("dv_cpu_boost");
    cpu_boost->init("pulka/dev/cpu_boost"_i18n, config::get().cpu_boost, [](bool on) {
        klog::info("dev", "cpu_boost: {} -> {}", config::get().cpu_boost, on);
        config::get().cpu_boost = on;
        ui::save_config();
    });
    column->addView(cpu_boost);
    // Left out where the platform cannot do it (kit core/capabilities: a Switch 2 has no installer).
    if (sys_capable(SysCap_Installer)) {
        auto* install = new aurore::DetailCell();
        install->setId("dv_install");
        install->setText("pulka/install/from_url"_i18n);
        install->registerClickAction([](aurore::View*) {
            klog::info("dev", "A: install from a URL");
            install_flow::from_url();
            return true;
        });
        column->addView(install);
    } else {
        klog::debug("dev", "install from a URL left out: this console cannot install");
    }
    if (sys_capable(SysCap_Installer) && sys_capable(SysCap_Compression)) {
        auto* compress = new aurore::DetailCell();
        compress->setId("dv_compress");
        compress->setText("pulka/compress/title"_i18n);
        compress->registerClickAction([](aurore::View*) {
            klog::info("dev", "A: compress an installed game");
            compress_flow::open();
            return true;
        });
        column->addView(compress);
    } else {
        klog::debug("dev", "compression left out: this console cannot compress or install");
    }

    cadran::List list(this, true);
    // What the console runs and where Pulka keeps its files, as readings
    // (tiles like the Console screen's) rather than right-aligned values.
    if (aurore::Box* tiles = list.tiles({ { dev_rows::ID_BUILD_ID, "info" }, { "dv_launch", "gamepad" }, { "dv_data", "folder" } }, false))
        tiles->setMarginBottom(20);
    std::vector<std::pair<const char*, const char*>> icons = { { "dv_cpu_boost", "bolt" }, { "dv_install", "save" },
                                                                { "dv_compress", "save" } };
    for (const auto& i : dev_rows::ICONS) icons.emplace_back(i.id, i.icon);
    list.apply(icons);
}

void DevTab::refresh()
{
    perf::Timed timed("Developer refresh");   // the diagnostic report's timings
    // How Pulka was opened and where it keeps its files.
    SysInfo si;
    sysinfo_get(&si);
    launch->setDetailText(si.applet_mode ? "pulka/tools/mode_applet"_i18n : "pulka/tools/mode_app"_i18n);
    data->setDetailText(paths::data_dir());
    cpu_boost->setOn(config::get().cpu_boost, false);
    rows.refresh();
}
