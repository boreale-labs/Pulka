// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sheet_flow.hpp"

#include <optional>
#include <utility>
#include <vector>

#include <aurore.hpp>

#include "action/info_prefs.hpp"
#include "action/library_flow.hpp"
#include "lantern_app/fetch.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "library/installed.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"

namespace sheet_flow
{
namespace
{
struct Held
{
    lantern_kit::Server           server;
    std::optional<library::Sheet> sheet;   // as its catalogue was read
    bool                          ask = false;
};

// Each server read that has the game, in the servers' order.
std::vector<Held> holders(uint64_t game)
{
    std::vector<Held> out;
    for (const lantern_kit::Server& server : lantern_kit::load_servers()) {
        const auto read = library_flow::loaded(server.id);
        if (!read) continue;
        Held held{ server, std::nullopt, false };
        if (const auto it = read->fetch.catalog.sheets.find(game); it != read->fetch.catalog.sheets.end()) held.sheet = it->second;
        // One that is away or in maintenance is not asked.
        held.ask = !read->kept && !read->away && library::title_of(read->titles, game) >= 0;
        if (held.sheet || held.ask) out.push_back(std::move(held));
    }
    return out;
}

library::Sheet merged(const std::vector<Held>& held)
{
    library::Sheet out;
    for (const Held& h : held)
        if (h.sheet) library::merge_sheet(out, *h.sheet);
    return out;
}
}   // namespace

library::Sheet kept(uint64_t title_id)
{
    if (!title_id || !info_prefs::uses(info_order::Source::Server)) return {};
    return merged(holders(library::base_of(title_id)));
}

void read(uint64_t title_id, std::function<void(const library::Sheet&)> done)
{
    if (!title_id || !info_prefs::uses(info_order::Source::Server)) return;
    const uint64_t    game = library::base_of(title_id);
    std::vector<Held> held = holders(game);
    if (std::ranges::none_of(held, &Held::ask)) {
        klog::verbose("library", "sheet of {:016X}: no server to ask again", game);
        return;
    }
    ui::in_background("title sheet", [game, held = std::move(held), done = std::move(done)]() mutable {
        lantern_kit::Platform platform;
        bool                  answered = false;
        for (Held& h : held) {
            if (!h.ask) continue;
            if (auto fresh = lantern_app::read_sheet(h.server, platform.env(), platform.store(), game)) {
                h.sheet = std::move(*fresh);
                answered = true;
            }
        }
        klog::debug("library", "sheet of {:016X} asked again: answered {}", game, answered);
        if (!answered) return;
        aurore::sync([sheet = merged(held), done = std::move(done)]() { done(sheet); });
    });
}

}   // namespace sheet_flow
