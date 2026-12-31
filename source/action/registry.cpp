// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/registry.hpp"

#include <string>

#include "action/shared_bell_logic.hpp"
#include "app.hpp"
#include "bl_app.h"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace registry
{

void write()
{
    const std::string version = app::build(BL_APP_VERSION_MAX), nro = app::self_path(), file = shared_bell_logic::app_file(paths::sd_root());
    const int         publish = config::get().link_publish ? 1 : 0;
    klog::debug("registry", "version {}, publish {}", version, publish);
    ui::write_later("Boréale registry", [version, nro, publish, file]() {
        std::string before;
        paths::read_file(file, before);
        const std::string text = shared_bell_logic::app_text(version, nro, before, publish, true);   // Pulka opens a sealed link.conf
        if (text.empty()) {
            klog::verbose("registry", "{} unchanged ({} bytes)", file, before.size());
            return;
        }
        std::string why = "cannot make its folder";
        if (!paths::ensure_dir(file.substr(0, file.rfind('/'))) || !paths::atomic_write(file, text, &why))
            klog::warn("registry", "{} not saved: {}", file, why);
        else
            klog::debug("registry", "{} written: {} -> {} bytes", file, before.size(), text.size());
    }, file);
}

}   // namespace registry
