// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/game_answer.hpp"

#include <algorithm>
#include <vector>

#include <aurore.hpp>

#include "action/download_flow.hpp"
#include "action/group_progress.hpp"
#include "action/installed_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "view/game_parts.hpp"

using namespace aurore::literals;
using game_stand::Stand;

namespace game_answer
{

game_stand::Known known(const Game& game)
{
    game_stand::Known out;
    out.queued = download_flow::holds(game.title_id);
    out.installed = game.lines.installed;
    out.placed = library::has_game(library_flow::placed(), game.title_id);
    out.served = game.data != nullptr;
    if (!game.data) return out;
    const library::Title& t = game.data->titles[game.index];
    for (const size_t i : library_flow::missing_of(*game.data, game.index)) {
        if (library::is_game_item(t, i)) out.base = true;
        else if (std::ranges::contains(t.updates, i)) out.updates++;
        else out.dlcs++;
    }
    return out;
}

static std::string add_ons(size_t count)
{
    return count == 1 ? "pulka/installed/dlcs_missing_one"_i18n : aurore::getStr("pulka/installed/dlcs_missing", count);
}

Answer of(const Game& game)
{
    const game_stand::Known now = known(game);
    switch (game_stand::of(now)) {
        case Stand::Coming: {
            const auto group = group_progress::of_game(game.title_id);
            if (!group) break;
            const group_progress::Progress progress = group_progress::of(*group);
            return { group_progress::word(progress, *group) + " · " + std::to_string(group_progress::percent(progress)) + " %", "download",
                     group_progress::ink(progress) };
        }
        case Stand::Absent: {
            const std::vector<library_flow::Source> sources = library_flow::sources(game.title_id);
            std::string text = sources.empty()       ? "pulka/game/not_installed"_i18n
                               : sources.size() == 1 ? aurore::getStr("pulka/stand/on_server", sources.front().server)
                                                     : aurore::getStr("pulka/stand/on_servers", sources.size());
            if (game.lines.first_seen) text += " · " + game_parts::added_text(game.lines.first_seen);
            return { std::move(text), "server", "cadran/text2" };
        }
        case Stand::Baseless:
            // A Switch 2 Edition alone on a Switch 1: not a game the server lacks, one this console cannot run.
            if (game.lines.edition_elsewhere) return { "pulka/library/edition_only"_i18n, "info", "cadran/text2" };
            return { "pulka/stand/no_base"_i18n, "alert", "cadran/amber" };
        case Stand::Unknown: return { "pulka/game/not_installed"_i18n, "info", "cadran/text2" };
        case Stand::ToUpdate: {
            const std::string& version = game.lines.latest_version_name;
            std::string        text = version.empty() ? "pulka/stand/to_update_plain"_i18n : aurore::getStr("pulka/stand/to_update", version);
            if (now.dlcs) text += " · " + add_ons(now.dlcs);
            return { std::move(text), "download", "cadran/amber" };
        }
        case Stand::ToComplete: return { add_ons(now.dlcs), "plus", "cadran/amber" };
        case Stand::UpToDate: return { "pulka/stand/up_to_date"_i18n, "check", "cadran/teal" };
        case Stand::Alone: break;
    }
    return { now.placed ? "pulka/library/placed"_i18n : "pulka/library/installed"_i18n, "gamepad", "cadran/text2" };
}

std::string closed(const Game& game)
{
    if (!game.data) return "";
    const auto servers = library_flow::servers_of(game.data, game.index);
    if (servers.empty() || !std::ranges::all_of(servers, [](const auto& one) { return maintenance_flow::closed(one->server); })) return "";
    const lantern_kit::Server& server = servers.front()->server;
    return server.name + " · " + maintenance_flow::sentence(server);
}

}   // namespace game_answer
