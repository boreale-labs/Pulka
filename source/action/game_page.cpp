// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/game_page.hpp"

#include <algorithm>

#include "action/check_flow.hpp"
#include "action/compress_flow.hpp"
#include "action/insights.hpp"
#include "action/library_icons.hpp"
#include "action/local_saves_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/services_flow.hpp"
#include "activity/game_activity.hpp"
#include "core/capabilities.h"
#include "lantern_kit/servers.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace game_page
{

namespace
{
// A game of Atlas' or of a sheet on any server read, as one of the page's rows.
void other_of(uint64_t other, std::vector<GameActivity::Other>& out)
{
    const insights::Pick p = insights::found_of(other);
    if (!p.data) {
        klog::verbose("library", "game page: {:016X} not on any server read", other);
        return;
    }
    const auto   found = p.data;
    const size_t i = p.index;
    out.push_back({ p.title().name, [other](library_icons::Done shown) { library_icons::local(other, std::move(shown)); },
                    [found, i]() { game_page::open(found, i); } });
}

// The games most like it on any server read: those its server's sheet names, then
// Atlas', the most alike first; its own editions are in the row above.
std::function<std::vector<GameActivity::Other>(const std::vector<uint64_t>&)> similar_of(uint64_t id)
{
    return [id](const std::vector<uint64_t>& named) {
        std::vector<uint64_t> ids = named;
        if (const library::SimilarBook::Row* row = popular_flow::similar()->find(id))
            for (const auto& [other, score] : *row)
                if (!std::ranges::contains(ids, other)) ids.push_back(other);
        std::vector<GameActivity::Other> out;
        const auto                       editions = popular_flow::editions();
        for (const uint64_t other : ids)
            if (editions->game_of(other) != editions->game_of(id)) other_of(other, out);
        klog::debug("library", "game page: {} similar title(s) for {:016X}, {} named by its server", out.size(), id, named.size());
        return out;
    };
}
}   // namespace

void open(const std::shared_ptr<const library_flow::Loaded>& data, size_t index)
{
    if (!data || index >= data->titles.size()) {
        klog::warn("library", "game page: no such title (index {}, {} loaded)", index, data ? data->titles.size() : 0);
        return;
    }
    const library::Title& t = data->titles[index];
    klog::info("library", "game page opened: {:016X}", t.id);
    klog::debug("library", "game page: index {} of {}", index, data->titles.size());
    GameActivity::Page    page;
    page.name = t.name;
    page.title_id = t.id;
    page.data = data;
    page.index = index;
    // An AeroFoil server's own for this game: its cheats, its save backups.
    page.again = [data, index]() {
        library_flow::GameLines lines = library_flow::game_lines(data, index, services_flow::game_choices(data, data->titles[index].id));
        lines.first_seen = insights::first_seen(insights::Pick{ data, index });
        return lines;
    };
    page.lines = page.again();
    auto icon_of = [data](size_t i) -> GameActivity::IconAsk {
        const uint64_t game_id = data->titles[i].id;
        return [game_id](library_icons::Done shown) { library_icons::local(game_id, std::move(shown)); };
    };
    page.icon = icon_of(index);
    auto others = [data, index, icon_of](const std::function<bool(const library::Facts&)>& like) {
        std::vector<GameActivity::Other> out;
        for (size_t i = 0; i < data->titles.size(); i++) {
            if (i == index || !data->titles[i].id || !like(nlib_flow::facts(data->titles[i].id))) continue;
            out.push_back({ data->titles[i].name, icon_of(i), [data, i]() { open(data, i); } });
        }
        klog::debug("library", "game page: {} other title(s) by the same filter", out.size());
        return out;
    };
    page.by_publisher = [others](const std::string& publisher) {
        return others([&](const library::Facts& f) { return f.publisher == publisher; });
    };
    page.by_genre = [others](const std::string& genre) {
        return others([&](const library::Facts& f) {
            return std::ranges::contains(f.categories, genre);
        });
    };
    // Its other editions (Atlas), the game first when this is one.
    page.editions = [id = t.id]() {
        std::vector<GameActivity::Other> out;
        const auto     editions = popular_flow::editions();
        const uint64_t game = editions->game_of(id);
        if (game != id) other_of(game, out);
        for (uint64_t e : editions->editions_of(game))
            if (e != id) other_of(e, out);
        klog::debug("library", "game page: {:016X} has {} other edition(s)", id, out.size());
        return out;
    };
    // The other games of its series (Atlas' Wikidata id) this server has.
    page.series = [data, index, icon_of]() {
        std::vector<GameActivity::Other> out;
        const library::GameSignals* mine = popular_flow::signals()->find(data->titles[index].id);
        if (!mine) {
            klog::verbose("library", "game page: no series signals for {:016X}", data->titles[index].id);
            return out;
        }
        for (size_t i = 0; i < data->titles.size(); i++) {
            const library::GameSignals* g = i == index || !data->titles[i].id ? nullptr : popular_flow::signals()->find(data->titles[i].id);
            if (g && library::same_series(*mine, *g)) out.push_back({ data->titles[i].name, icon_of(i), [data, i]() { open(data, i); } });
        }
        klog::debug("library", "game page: {} title(s) in the same series", out.size());
        return out;
    };
    page.similar = similar_of(t.id);
    GameActivity::show(std::move(page));
}

namespace
{
// The console's icon of a game, else the server's, else the title database's or Nlib API's.
GameActivity::IconAsk console_icon(uint64_t game_id, const std::shared_ptr<const std::vector<uint8_t>>& own)
{
    return [game_id, own](library_icons::Done shown) {
        if (!own) return library_icons::local(game_id, std::move(shown));
        library_icons::decode(own, [game_id, shown](const library_icons::Picture& p) {
            if (p) shown(p);
            else library_icons::local(game_id, shown);
        });
    };
}

}   // namespace

std::vector<ui::Choice> console_lines(uint64_t game_id, const std::string& name, const std::function<void(const Games&)>& deleted)
{
    const std::string       group = "pulka/installed/group_console"_i18n;
    std::vector<ui::Choice> lines;
    lines.emplace_back("pulka/saves_local/action"_i18n, [game_id, name]() {
        klog::info("library", "action: back up saves of {:016X}", game_id);
        local_saves_flow::open(game_id, name);
    }, "save", "", group);
    lines.emplace_back("pulka/saves_local/restore_action"_i18n, [game_id, name]() {
        klog::info("library", "action: restore saves of {:016X}", game_id);
        local_saves_flow::open_restore(game_id, name);
    }, "restore", "", group);
    lines.emplace_back("pulka/check/action"_i18n, [game_id, name]() {
        klog::info("library", "action: check {:016X}", game_id);
        const insights::Pick found = insights::found_of(game_id);
        check_flow::open(game_id, name, found.data, found.index);
    }, "check", "", group);
    if (config::get().compression && sys_capable(SysCap_Compression))
        lines.emplace_back("pulka/compress/action"_i18n, [game_id]() {
            klog::info("library", "action: compress {:016X}", game_id);
            compress_flow::open_game(game_id);
        }, "save", "", group);
    // Asked first: its base game, update and add-ons; its saves stay.
    lines.emplace_back("pulka/installed/delete"_i18n, [game_id, name, deleted]() {
        klog::info("library", "action: delete {:016X}", game_id);
        if (ui::refuse_read_only()) {
            klog::warn("library", "delete of {:016X} refused: read-only mode", game_id);
            return;
        }
        ui::confirm_danger(aurore::getStr("pulka/installed/delete_body", name), "pulka/installed/delete"_i18n, [game_id, name, deleted]() {
            klog::info("library", "delete of {:016X} confirmed", game_id);
            installed_flow::remove(game_id, name, [deleted](const Games& games) {
                insights::refresh();
                if (deleted) deleted(games);
            });
        });
    }, "trash", "", group, ui::Choice::Tone::DANGER);
    return lines;
}

void open_console(uint64_t game_id, const std::function<void(const Games&)>& deleted)
{
    const Games games = installed_flow::games();
    const auto  at = games ? std::ranges::find(*games, game_id, [](const installed_flow::Game& g) { return g.game.id; })
                           : std::vector<installed_flow::Game>::const_iterator{};
    if (!games || at == games->end()) {
        klog::warn("library", "game page: {:016X} is not on the console", game_id);
        return;
    }
    const installed_flow::Game& own = *at;
    const insights::Pick        found = insights::found_of(game_id);
    klog::info("library", "game page of the console's {:016X}, in a catalogue {}", game_id, found.data != nullptr);
    GameActivity::Page page;
    page.name = insights::name_of(game_id, own.name);
    page.title_id = game_id;
    page.icon = console_icon(game_id, own.icon);
    std::vector<ui::Choice> lines = console_lines(game_id, page.name, deleted);
    if (found.data) {
        // Its server's cheats and save backups, when it is an AeroFoil one.
        const auto services = services_flow::game_choices(found.data, game_id);
        lines.insert(lines.begin(), services.begin(), services.end());
        page.again = [found, lines]() { return library_flow::game_lines(found.data, found.index, lines); };
        page.lines = page.again();
        page.data = found.data;
        page.index = found.index;
    } else {
        // In no catalogue read: what the console has of it.
        page.lines.facts = installed_flow::version_text(own);
        if (const size_t dlcs = own.game.dlcs.size())
            page.lines.facts += (page.lines.facts.empty() ? "" : " · ") +
                                (dlcs == 1 ? "pulka/library/dlc_count_one"_i18n : aurore::getStr("pulka/library/dlc_count", dlcs));
        page.lines.installed = true;
        page.lines.installed_version = std::max(own.game.version, own.game.update);
        page.note = "pulka/installed/not_found"_i18n;
        page.lines.more = std::move(lines);
    }
    // More of the console's games of its publisher, of its genre (as far as their facts are known
    // yet), of its series, each opening its own page.
    auto others = [games, game_id, deleted](const std::function<bool(uint64_t)>& like) {
        std::vector<GameActivity::Other> out;
        for (const installed_flow::Game& g : *games) {
            const uint64_t other = g.game.id;
            if (other == game_id || !like(other)) continue;
            out.push_back({ insights::name_of(other, g.name), console_icon(other, g.icon), [other, deleted]() { open_console(other, deleted); } });
        }
        std::ranges::sort(out, {}, [](const GameActivity::Other& o) { return library::fold(o.name); });
        return out;
    };
    page.by_publisher = [others](const std::string& publisher) {
        return others([&](uint64_t other) { return nlib_flow::facts(other).publisher == publisher; });
    };
    page.by_genre = [others](const std::string& genre) {
        return others([&](uint64_t other) { return std::ranges::contains(nlib_flow::facts(other).categories, genre); });
    };
    page.series = [others, game_id]() {
        const library::GameSignals* mine = popular_flow::signals()->find(game_id);
        if (!mine) return std::vector<GameActivity::Other>{};
        return others([&](uint64_t other) {
            const library::GameSignals* g = popular_flow::signals()->find(other);
            return g && library::same_series(*mine, *g);
        });
    };
    page.similar = similar_of(game_id);
    GameActivity::show(std::move(page));
}

}   // namespace game_page
