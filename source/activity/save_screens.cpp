// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/save_screens.hpp"

#include <string>
#include <vector>

#include <aurore.hpp>

#include "action/library_flow.hpp"
#include "action/local_saves_flow.hpp"
#include "action/save_sync_flow.hpp"
#include "activity/prefs_screens.hpp"
#include "saves/history.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;

namespace save_screens
{

namespace
{
using settings_lines::Line;
using settings_lines::Lines;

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

// The games with copies, then the copies of the one picked (the same list its own menu opens).
void pick_game()
{
    const std::vector<save_history::Title> titles = save_history::titles(paths::data_dir());
    if (titles.empty()) {
        ui::info("pulka/saves_local/history_none"_i18n);
        return;
    }
    std::vector<std::string> labels, names;
    for (const save_history::Title& t : titles) {
        names.push_back(t.game.empty() ? title_id::text(t.id) : t.game);
        labels.push_back(names.back() + "  ·  " + library_flow::size_text(t.bytes));
    }
    ui::pick("pulka/saves_local/history"_i18n, labels, 0, [titles, names](int i) {
        local_saves_flow::open_restore(titles[(size_t)i].id, names[(size_t)i]);
    });
}

std::string room_taken()
{
    uint64_t bytes = 0;
    for (const save_history::Title& t : save_history::titles(paths::data_dir())) bytes += t.bytes;
    return bytes ? library_flow::size_text(bytes) : std::string();
}

Lines lines()
{
    Line all = settings_lines::value("pf_saves_all", "save", "pulka/saves_local/all_action"_i18n, {},
                                     [](std::function<void()> after) { local_saves_flow::open_all(after); });
    all.help = "pulka/help/saves_all";
    Line other = settings_lines::value("pf_saves_import", "download", "pulka/saves_local/import_action"_i18n, {},
                                       [](std::function<void()> after) { local_saves_flow::import_other(after); });
    other.help = "pulka/help/saves_import";
    Line history = settings_lines::value("pf_saves_history", "history", "pulka/saves_local/history"_i18n, room_taken,
                                         [](std::function<void()>) { pick_game(); });
    Line server = settings_lines::value("pf_saves_sync", "globe", "pulka/saves_sync/action"_i18n,
                                        []() {
                                            const std::string name = save_sync_flow::server_name();
                                            return name.empty() ? "pulka/saves_sync/off"_i18n : name;
                                        },
                                        [](std::function<void()> after) { save_sync_flow::choose(after); });
    server.help = "pulka/help/saves_sync";
    Line now = settings_lines::value("pf_saves_sync_now", "restore", "pulka/saves_sync/now"_i18n, save_sync_flow::last_result,
                                     [](std::function<void()> after) { save_sync_flow::send_now(after); });
    now.applies = save_sync_flow::on;
    now.help = "pulka/help/saves_sync_now";
    Line phrase = settings_lines::value("pf_saves_sync_phrase", "eye", "pulka/saves_sync/phrase"_i18n, {},
                                        [](std::function<void()>) { save_sync_flow::show_phrase(); });
    phrase.applies = save_sync_flow::on;
    return { all,
             toggle("pf_saves_at_start", "bolt", "pulka/saves_local/at_start"_i18n, "pulka/help/saves_at_start", &config::Config::saves_at_start),
             toggle("pf_saves_before_update", "download", "pulka/downloads/saves_before_update"_i18n, "pulka/help/saves_before_update",
                    &config::Config::saves_before_update),
             history, other, server, now, phrase };
}
}   // namespace

settings_lines::Line line()
{
    return prefs_screens::section({ .id = "pf_screen_saves", .icon = "save", .title = "pulka/saves_local/screen"_i18n, .lines = lines });
}

}   // namespace save_screens
