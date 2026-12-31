// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/download_screens.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "action/download_flow.hpp"
#include "action/screen_flow.hpp"
#include "action/settings_facts.hpp"
#include "activity/prefs_screens.hpp"
#include "core/capabilities.h"
#include "install/split_stream.hpp"
#include "lantern_app/launchers.hpp"
#include "lantern_app/nup_place.hpp"
#include "lantern_app/sd_fs.hpp"
#include "activity/save_screens.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using settings_lines::Line;
using settings_lines::Lines;
using settings_rules::Setting;

namespace download_screens
{

namespace
{
using After = std::function<void()>;

constexpr int SCREEN_OFF_MINUTES[] = { 0, 2, 5, 10, 15, 30 };

// A choice of the split setting as the list and the row name it; "auto" says what the card turned out to be
// once a package has asked (lantern_app/sd_fs), and nothing before.
std::string nup_split_label(const std::string& mode)
{
    if (mode == "always") return "pulka/downloads/nup_split_always"_i18n;
    if (mode == "never") return "pulka/downloads/nup_split_never"_i18n;
    switch (lantern_app::sd_fs_known()) {
    case lantern_app::SdFs::Fat32: return "pulka/downloads/nup_split_auto_fat32"_i18n;
    case lantern_app::SdFs::Exfat: return "pulka/downloads/nup_split_auto_exfat"_i18n;
    default:                       return "pulka/downloads/nup_split_auto"_i18n;
    }
}

std::string prefetch_text(int n)
{
    return n <= 0 ? "pulka/downloads/prefetch_off"_i18n
         : n == 1 ? "pulka/downloads/prefetch_one"_i18n
                  : aurore::getStr("pulka/downloads/prefetch_many", n);
}

std::string screen_off_text(int n)
{
    return n <= 0 ? "pulka/downloads/screen_off_never"_i18n : aurore::getStr("pulka/downloads/screen_off_minutes", n);
}

std::string deposit()
{
    return lantern_app::resolve_deposit(config::get().deposit_dir, sys_capable(SysCap_Installer));
}

// A switch of config.json, saved at once, with its help.
Line toggle(const char* id, const char* icon, const std::string& title, const char* help, bool config::Config::*field)
{
    Line line = settings_lines::toggle(id, icon, title, [field]() { return config::get().*field; }, [id, field](bool on) {
        klog::info("prefs", "{}: {} -> {}", id, config::get().*field, on);
        config::get().*field = on;
        ui::save_config();
    });
    line.help = help;
    return line;
}

Line connections()
{
    Line line = settings_lines::value("pf_connections", "server", "pulka/downloads/connections"_i18n, []() { return std::to_string(config::get().connections); }, [](After after) {
        std::vector<std::string> values, details;
        for (int n = 1; n <= install::MAX_CONNECTIONS; n++) {
            values.push_back(std::to_string(n));
            details.push_back(n == 1   ? "pulka/downloads/connections_one"_i18n
                              : n == 4 ? "pulka/downloads/connections_default"_i18n
                              : n == install::MAX_CONNECTIONS ? "pulka/downloads/connections_most"_i18n
                                                              : "");
        }
        ui::pick("pulka/downloads/connections"_i18n, values, config::get().connections - 1, [after = std::move(after)](int i) {
            klog::info("prefs", "connections: {} -> {}", config::get().connections, i + 1);
            config::get().connections = i + 1;
            ui::save_config();
            after();
        }, true, details);
    });
    line.help = "pulka/help/connections";
    return line;
}

Line prefetch()
{
    Line line = settings_lines::value("pf_prefetch", "folder", "pulka/downloads/prefetch"_i18n, []() { return prefetch_text(config::get().prefetch); }, [](After after) {
        ui::pick("pulka/downloads/prefetch"_i18n, { prefetch_text(0), prefetch_text(1), prefetch_text(2) }, config::get().prefetch, [after = std::move(after)](int i) {
            klog::info("prefs", "prefetch: {} -> {}", config::get().prefetch, i);
            config::get().prefetch = i;
            ui::save_config();
            download_flow::prefetch_changed();
            after();
        });
    });
    line.help    = "pulka/help/prefetch";
    line.applies = settings_facts::applies(Setting::Prefetch, settings_facts::downloads);
    return line;
}

Line screen_off()
{
    Line line = settings_lines::value("pf_screen_off", "eye", "pulka/downloads/screen_off"_i18n, []() { return screen_off_text(config::get().screen_off_minutes); }, [](After after) {
        std::vector<std::string> values;
        int                      selected = 2;
        for (size_t k = 0; k < std::size(SCREEN_OFF_MINUTES); k++) {
            values.push_back(screen_off_text(SCREEN_OFF_MINUTES[k]));
            if (SCREEN_OFF_MINUTES[k] == config::get().screen_off_minutes) selected = (int)k;
        }
        ui::pick("pulka/downloads/screen_off"_i18n, values, selected, [after = std::move(after)](int i) {
            klog::info("prefs", "screen_off_minutes: {} -> {}", config::get().screen_off_minutes, SCREEN_OFF_MINUTES[i]);
            config::get().screen_off_minutes = SCREEN_OFF_MINUTES[i];
            ui::save_config();
            screen_flow::changed();
            after();
        });
    });
    line.help = "pulka/help/screen_off";
    return line;
}

void set_nup_folder(const std::string& folder)
{
    klog::info("prefs", "deposit_dir: {} -> {}", deposit(), folder);
    config::get().deposit_dir = folder;
    lantern_app::set_deposit(folder);
    ui::save_config();
}

// A folder typed with the keyboard; the leading "/" may be left out.
void ask_nup_folder(After after)
{
    ui::prompt_text("pulka/downloads/deposit"_i18n, deposit(), 200, [after = std::move(after)](std::string text) {
        if (!text.starts_with('/')) text.insert(text.begin(), '/');
        const std::string folder = lantern_app::normalize_deposit(text);
        if (folder.empty()) {
            klog::warn("prefs", "deposit_dir: \"{}\" is not a folder to write to", text);
            ui::info("pulka/downloads/deposit_refused"_i18n);
            return;
        }
        set_nup_folder(folder);
        after();
    });
}

// The folder of the card a `nup` is placed in: /Games/, the one a launcher reads, or one typed (lantern_app/nup_place).
Line nup_folder()
{
    Line line = settings_lines::value("pf_deposit", "folder", "pulka/downloads/deposit"_i18n, deposit, [](After after) {
        std::vector<std::string> values = lantern_app::deposit_choices(sys_capable(SysCap_Installer));
        const std::string        now    = deposit();
        // A folder of the user's own stays in the list, as the third choice; the last one asks for another.
        if (std::ranges::find(values, now) == values.end()) values.push_back(now);
        const int at = (int)(std::ranges::find(values, now) - values.begin());
        std::vector<std::string> labels = values;
        labels.push_back("pulka/downloads/deposit_other"_i18n);
        ui::pick("pulka/downloads/deposit"_i18n, labels, at, [after = std::move(after), values](int i) {
            if ((size_t)i >= values.size()) {
                ask_nup_folder(after);
                return;
            }
            set_nup_folder(values[(size_t)i]);
            after();
        });
    });
    line.help    = "pulka/help/deposit";
    line.applies = settings_facts::applies(Setting::NupPlace, settings_facts::downloads);
    return line;
}

// A `nup` over 4 GiB - 1 is written in parts when the card is FAT32 (auto: the card is asked, lantern_app/sd_fs),
// always, or never.
Line nup_split()
{
    Line line = settings_lines::value("pf_nup_split", "list", "pulka/downloads/nup_split"_i18n, []() { return nup_split_label(config::get().nup_split); }, [](After after) {
        const std::string        now = config::get().nup_split;
        std::vector<std::string> labels;
        for (const char* mode : lantern_app::NUP_SPLITS) labels.push_back(nup_split_label(mode));
        const auto at = std::ranges::find(lantern_app::NUP_SPLITS, now);
        ui::pick("pulka/downloads/nup_split"_i18n, labels, at == std::end(lantern_app::NUP_SPLITS) ? 0 : (int)(at - std::begin(lantern_app::NUP_SPLITS)), [after = std::move(after), now](int i) {
            klog::info("prefs", "nup_split: {} -> {}", now, lantern_app::NUP_SPLITS[i]);
            config::get().nup_split = lantern_app::NUP_SPLITS[i];
            ui::save_config();
            after();
        });
    });
    line.help    = "pulka/help/nup_split";
    line.applies = settings_facts::applies(Setting::NupPlace, settings_facts::downloads);
    return line;
}

std::string parts_for_label(const std::string& value)
{
    if (value == "nx2-flow") return "nx2-flow";
    if (value == "n-launcher") return "N Launcher";
    return "pulka/downloads/parts_for_auto"_i18n;
}

// Whose parts a large package gets: nx2-flow reads numbered files, N Launcher a folder (lantern_app/launchers).
Line parts_for()
{
    Line line = settings_lines::value("pf_parts_for", "list", "pulka/downloads/parts_for"_i18n, []() { return parts_for_label(config::get().parts_for); }, [](After after) {
        const std::string        now = config::get().parts_for;
        std::vector<std::string> labels;
        for (const char* value : lantern_app::PARTS_FOR) labels.push_back(parts_for_label(value));
        const auto at = std::ranges::find(lantern_app::PARTS_FOR, now);
        ui::pick("pulka/downloads/parts_for"_i18n, labels, at == std::end(lantern_app::PARTS_FOR) ? 0 : (int)(at - std::begin(lantern_app::PARTS_FOR)), [after = std::move(after), now](int i) {
            klog::info("prefs", "parts_for: {} -> {}", now, lantern_app::PARTS_FOR[i]);
            config::get().parts_for = lantern_app::PARTS_FOR[i];
            ui::save_config();
            after();
        });
    });
    line.help    = "pulka/help/parts_for";
    line.applies = settings_facts::applies(Setting::NupPlace, settings_facts::downloads);
    return line;
}

Lines lines()
{
    // The copies of the saves on the SD card, and when they are made (action/local_saves_flow).
    const Line saves = save_screens::line();
    // The line under a running download (action/download_tips).
    const Line tips = toggle("pf_download_tips", "bolt", "pulka/downloads/tips"_i18n, "pulka/help/download_tips", &config::Config::download_tips);
    // Off until turned on: the storage screen's game menu then offers to compress a game (action/compress_flow).
    Line compression = toggle("pf_compression", "chip", "pulka/compress/pref"_i18n, "pulka/help/compression", &config::Config::compression);
    compression.applies = settings_facts::applies(Setting::Compression, settings_facts::downloads);
    return { connections(), prefetch(), tips, screen_off(), saves, compression, nup_folder(), nup_split(), parts_for() };
}
}   // namespace

Line line()
{
    return prefs_screens::section({ .id = "pf_screen_downloads", .icon = "download", .title = "pulka/tabs/downloads"_i18n, .lines = lines });
}

}   // namespace download_screens
