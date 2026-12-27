// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_home.hpp"

#include <utility>
#include <vector>

#include "action/notices.hpp"
#include "action/sidebar_logic.hpp"
#include "activity/shore_catalogue.hpp"
#include "activity/shore_downloads.hpp"
#include "activity/shore_library.hpp"
#include "activity/shore_play.hpp"
#include "activity/tab_screen_activity.hpp"
#include "activity/tabs.hpp"
#include "tab/tab_base.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "view/horizon_parts.hpp"

using namespace aurore::literals;

namespace shore_home
{

namespace
{
namespace scene = horizon_scene;

bool shown(int position)
{
    return !sidebar_logic::is_hidden(config::get().hidden_tabs, tabs::name_of(position));
}

// The places that may be hidden, those this screen was made with.
struct Named
{
    bool library = true, catalogue = true;
};
Named s_named;

// A place made of a Kind, which goes once another one is shown: its timers, what it asked.
template <typename Kind>
horizon_home::Place place(const char* id, const std::string& name, const std::shared_ptr<std::unique_ptr<shore_parts::Place>>& held,
                          const shore_parts::Home& home, const std::function<void(bool)>& on_place)
{
    return { id, name,
             [held, home, on_place, first = std::string(id) == PLAY](scene::Canvas& canvas, scene::Scene& over) {
                 held->reset();
                 *held = std::make_unique<Kind>(home, canvas, over);
                 if (*home) on_place(first);
             },
             [held]() {
                 if (*held) (*held)->refresh();
             } };
}
}   // namespace

std::string place_of(int position, const std::string& row)
{
    if (!row.empty()) return "";
    switch (position) {
        case tabs::home: return PLAY;
        case tabs::library: return LIBRARY;
        case tabs::catalogue: return CATALOGUE;
        case tabs::downloads: return DOWNLOADS;
        default: return "";
    }
}

horizon_home::HorizonHome* make(std::function<void(bool first)> on_place)
{
    // Known by the places once it is there: the first one is made in its constructor
    const shore_parts::Home home = std::make_shared<horizon_home::HorizonHome*>(nullptr);
    const auto              held = std::make_shared<std::unique_ptr<shore_parts::Place>>();
    horizon_home::Setup setup;
    setup.places.push_back(place<ShorePlay>(PLAY, "pulka/tabs/home"_i18n, held, home, on_place));
    // A tab hidden in Preferences has no place here: this screen is made again (outdated())
    s_named = { shown(tabs::library), shown(tabs::catalogue) };
    if (s_named.library) setup.places.push_back(place<ShoreLibrary>(LIBRARY, "pulka/tabs/library"_i18n, held, home, on_place));
    if (s_named.catalogue) setup.places.push_back(place<ShoreCatalogue>(CATALOGUE, "pulka/tabs/catalogue"_i18n, held, home, on_place));
    setup.places.push_back(place<ShoreDownloads>(DOWNLOADS, "pulka/tabs/downloads"_i18n, held, home, on_place));
    auto* made = new horizon_home::HorizonHome(std::move(setup));
    *home = made;
    // A server's message over the landscape, in place of the bar until it is dealt with
    made->addView(new horizon_parts::MessagePlace(*made, scene::SIDES, scene::BAR), 1);
    made->registerAction("pulka/shore/all"_i18n, aurore::BUTTON_START, [](aurore::View*) {
        open_all();
        return true;
    });
    return made;
}

bool outdated()
{
    return s_named.library != shown(tabs::library) || s_named.catalogue != shown(tabs::catalogue);
}

int tab_of(const std::string& place)
{
    if (place == LIBRARY && shown(tabs::library)) return tabs::library;
    if (place == CATALOGUE && shown(tabs::catalogue)) return tabs::catalogue;
    return place == DOWNLOADS ? tabs::downloads : tabs::home;
}

void open_all()
{
    // Those named at the top are not said twice
    std::vector<std::pair<int, const char*>> others = { { tabs::home, "eye" } };
    if (!s_named.library) others.emplace_back(tabs::library, "shelf");
    if (!s_named.catalogue) others.emplace_back(tabs::catalogue, "server");
    others.emplace_back(tabs::connections, "globe");
    others.emplace_back(tabs::preferences, "settings");
    others.emplace_back(tabs::about, "info");
    // What a section holds, under its name
    const auto holds = [](const std::string& section) { return aurore::getStr("pulka/sections/" + section); };
    std::vector<horizon_parts::Tab> entries;
    entries.push_back({ .name = "pulka/shore/notices"_i18n, .icon = "bell", .open = []() { notices::open(); }, .note = holds("notices"),
                        .recount = notices::bell_count });
    for (const auto& [position, icon] : others)
        if (shown(position)) {
            const std::string tab = tabs::name_of(position);
            entries.push_back({ .name = TabScreenActivity::name_of(position), .icon = icon, .open = [position]() { TabScreenActivity::open(position); },
                                .note = holds(tab), .recount = [tab]() { return notices::tab_count(tab); } });
        }
    klog::info("home", "everything: {} entries in the sheet", entries.size());
    horizon_parts::open_all_tabs("pulka/shore/all"_i18n, std::move(entries));
}

}   // namespace shore_home
