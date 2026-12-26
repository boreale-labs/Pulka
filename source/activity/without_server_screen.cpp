// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/without_server_screen.hpp"

#include <ctime>
#include <memory>
#include <utility>
#include <vector>

#include "action/direct_flow.hpp"
#include "action/give_flow.hpp"
#include "action/library_flow.hpp"
#include "action/peer_flow.hpp"
#include "action/safe_sheet.hpp"
#include "activity/prefs_screens.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_app/without_server.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/date.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;
using settings_lines::Line;
using settings_lines::Lines;

namespace without_server_screen
{

namespace
{
using After = std::function<void()>;

std::string day_of(const lantern::KeptPermit& permit)
{
    return ui::day_text(date::local_time((std::time_t)permit.claims.exp, "%Y-%m-%d"));
}

// The servers this console is signed in to: only they know it, and may let it go on without them.
std::vector<lantern_kit::Server> signed_in()
{
    auto all = lantern_kit::load_servers();
    std::erase_if(all, [](const lantern_kit::Server& s) { return s.uid.empty(); });
    return all;
}

// What a server's line says: whatever the setting, so that it can be judged before it is turned on.
std::string state_of(const lantern_kit::Server& server)
{
    const auto permit = lantern_app::known_permit(server.id);
    const bool near = permit && permit->peers && config::get().take_nearby;
    if (!permit || (permit->mirrors.empty() && !near)) return "pulka/without/not_offered"_i18n;
    if (!permit->good(std::time(nullptr))) return "pulka/without/over"_i18n;
    return aurore::getStr(near ? "pulka/without/until_nearby" : "pulka/without/until", day_of(*permit), permit->mirrors.size());
}

void explain(const lantern_kit::Server& server)
{
    const auto permit = lantern_app::known_permit(server.id);
    klog::debug("prefs", "without a server: {} looked at, permit {}", server.id, permit != nullptr);
    if (lantern_app::opens_some(permit, std::time(nullptr))) ui::info(aurore::getStr("pulka/without/offered", server.name, day_of(*permit)));
    else ui::info(aurore::getStr("pulka/without/not_offered_info", server.name));
}

// Off until its user says so: a console nearby is asked for nothing before.
Line take_nearby()
{
    Line line = settings_lines::toggle("ws_near", "download", "pulka/take/toggle"_i18n, []() { return config::get().take_nearby; }, [](bool now) {
        klog::info("prefs", "take_nearby: {} -> {}", config::get().take_nearby, now);
        config::get().take_nearby = now;
        ui::save_config();
        lantern_app::let_nearby(now);
    });
    line.help = "pulka/help/take_nearby";
    return line;
}

std::string whom_text(int whom)
{
    return whom == give_flow::Mine ? "pulka/give/mine"_i18n : whom == give_flow::Everyone ? "pulka/give/everyone"_i18n : "pulka/give/nobody"_i18n;
}

// Off until its user says so, and to whom: nothing leaves this console before.
Line give_games()
{
    Line line = settings_lines::value("ws_give", "upload", "pulka/give/title"_i18n, []() {
        const std::string says = give_flow::says();
        return says.empty() ? whom_text(give_flow::Nobody) : says;
    }, [](After after) {
        ui::pick("pulka/give/title"_i18n, { whom_text(give_flow::Nobody), whom_text(give_flow::Mine), whom_text(give_flow::Everyone) }, config::get().give_games,
                 [after = std::move(after)](int i) {
                     klog::info("prefs", "give_games: {} -> {}", config::get().give_games, i);
                     config::get().give_games = i;
                     ui::save_config();
                     peer_flow::apply();
                     after();
                 });
    });
    line.help = "pulka/help/give_games";
    return line;
}

// Off until turned on. Two consoles with no router around them: linked by radio, from a screen of their own.
Line direct_link_on()
{
    Line line = settings_lines::toggle("ws_direct", "gamepad", "pulka/direct/toggle"_i18n, []() { return config::get().direct_link; }, [](bool now) {
        klog::info("prefs", "direct_link: {} -> {}", config::get().direct_link, now);
        config::get().direct_link = now;
        ui::save_config();
        direct_flow::apply();
    });
    line.help = "pulka/help/direct_link";
    return line;
}

Line direct_link_open()
{
    Line line = settings_lines::value("ws_link", "refresh", "pulka/direct/row"_i18n, []() { return std::string(); }, [](After) { direct_flow::open(); });
    line.applies = []() { return config::get().direct_link; };
    return line;
}

Lines lines()
{
    Line on = settings_lines::toggle("ws_on", "download", "pulka/without/toggle"_i18n, []() { return config::get().without_server; }, [](bool now) {
        klog::info("prefs", "without_server: {} -> {}", config::get().without_server, now);
        config::get().without_server = now;
        ui::save_config();
    });
    on.help = "pulka/help/without_server";
    Lines out{ on, take_nearby(), give_games(), direct_link_on(), direct_link_open() };
    for (const lantern_kit::Server& s : signed_in())
        out.push_back(settings_lines::value("ws_" + s.id, "server", s.name, [s]() { return state_of(s); }, [s](After) { explain(s); }));
    return out;
}

// Those it works for.
std::string ready()
{
    std::vector<std::string> names;
    for (const lantern_kit::Server& s : signed_in())
        if (library_flow::without_server(s)) names.push_back(s.name);
    return settings_lines::summary(names);
}
}   // namespace

Line line()
{
    Line line = prefs_screens::section({ .id = "cn_without", .icon = "refresh", .title = "pulka/without/title"_i18n, .lines = lines, .says = ready });
    line.applies = []() { return !signed_in().empty(); };
    return line;
}

std::string short_text(const lantern_kit::Server& server)
{
    const auto permit = library_flow::without_server(server);
    return !permit ? "" : permit->mirrors.empty() ? "pulka/without/short_nearby"_i18n : "pulka/without/short"_i18n;
}

std::string full_text(const lantern_kit::Server& server)
{
    const auto permit = library_flow::without_server(server);
    return permit ? aurore::getStr(permit->mirrors.empty() ? "pulka/without/shown_nearby" : "pulka/without/shown", day_of(*permit)) : "";
}

void open(const lantern_kit::Server& server, std::function<void()> again)
{
    klog::info("catalogue", "A: a server that does not answer looked at");
    const std::vector<ui::Choice> lines{ ui::Choice("pulka/downloads/retry"_i18n, std::move(again), "refresh") };
    safe_sheet::open(server.name, lines, full_text(server));
}

}   // namespace without_server_screen
