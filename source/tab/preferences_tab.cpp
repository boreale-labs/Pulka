// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "action/insights.hpp"
#include "tab/shelf_choice.hpp"
#include "ui/shown_kinds_text.hpp"
#include "tab/preferences_tab.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "action/download_flow.hpp"
#include "action/settings_facts.hpp"
#include "action/settings_rules.hpp"
#include "action/sidebar_logic.hpp"
#include "activity/download_screens.hpp"
#include "activity/main_activity.hpp"
#include "activity/prefs_screens.hpp"
#include "activity/tabs.hpp"
#include "kit_text.hpp"
#include "ui/ui.hpp"
#include "util/appearance.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;
using settings_lines::Line;
using settings_lines::Lines;

namespace
{
std::string tab_name(const std::string& tab)
{
    return aurore::getStr("pulka/tabs/" + tab);
}

// The tabs Pulka can start on now: those hidden are not offered.
std::vector<std::string> start_tabs()
{
    return settings_rules::start_choices({ std::begin(config::START_TABS), std::end(config::START_TABS) }, config::get().hidden_tabs);
}

std::string start_now()
{
    return settings_rules::start_tab(config::get().start_tab, start_tabs());
}

// The intro and the shared look live in Pulka's own settings.
prefs_rows::Hooks prefs_hooks()
{
    prefs_rows::Hooks h;
    h.intro = []() { return config::get().intro; };
    h.set_intro = [](bool on) {
        klog::info("prefs", "intro: {} -> {}", config::get().intro, on);
        config::get().intro = on;
        ui::save_config();
    };
    h.look_shared = []() { return config::get().look_shared; };
    h.set_look_shared = [](bool on) {
        klog::info("prefs", "look_shared: {} -> {}", config::get().look_shared, on);
        config::get().look_shared = on;
        ui::save_prefs();
    };
    return h;
}

// Each tab's icon, as the sidebar draws it (activity/screen_hooks).
std::string tab_icon(const std::string& tab)
{
    return tab == "library"       ? "shelf"
           : tab == "catalogue"   ? "server"
           : tab == "downloads"   ? "download"
           : tab == "connections" ? "globe"
           : tab == "preferences" ? "settings"
           : tab == "about"       ? "info"
                                  : "home";
}

// What Home shows of the console's titles (util/shown_kinds): the games unless chosen otherwise.
Line home_kinds_line()
{
    Line line = settings_lines::value("pf_home_kinds", "gamepad", shown_kinds::setting_text(),
                                      []() { return shown_kinds::text(shown_kinds::of_word(config::get().home_kinds)); },
                                      [](std::function<void()> after) {
        std::vector<std::string> labels;
        for (const char* word : shown_kinds::WORDS) labels.push_back(shown_kinds::text(shown_kinds::of_word(word)));
        ui::pick_grid(shown_kinds::setting_text(), labels, { "gamepad", "bolt", "shelf" }, (int)shown_kinds::of_word(config::get().home_kinds), [after = std::move(after)](int i) {
            klog::info("prefs", "home_kinds: {} -> {}", config::get().home_kinds, shown_kinds::WORDS[i]);
            config::get().home_kinds = shown_kinds::WORDS[i];
            ui::save_config();
            insights::refresh();
            after();
        });
    });
    line.help = "pulka/help/home_kinds";
    return line;
}

// The order the Library opens in (tab/shelf_choice), the most played unless chosen otherwise.
// On a Switch 2: the homebrew listed for a Switch 1 alone, hidden unless asked for (tab/homebrew_panel).
Line switch1_homebrew_line()
{
    Line line    = settings_lines::toggle("pf_switch1_homebrew", "gamepad", "pulka/prefs/switch1_homebrew"_i18n,
                                          []() { return config::get().show_switch1_homebrew; }, [](bool shown) {
                                              klog::info("prefs", "show_switch1_homebrew: {}", shown);
                                              config::get().show_switch1_homebrew = shown;
                                              ui::save_config();
                                          });
    line.help    = "pulka/help/switch1_homebrew";
    line.applies = settings_facts::applies(settings_rules::Setting::Switch1Homebrew, settings_facts::downloads);
    return line;
}

Line library_order_line()
{
    Line line = settings_lines::value("pf_library_order", "list", "pulka/prefs/library_order"_i18n,
                                      []() { return shelf_choice::order_text(shelf_choice::default_order()); },
                                      [](std::function<void()> after) {
        std::vector<std::string> labels, icons;
        for (size_t i = 0; i < shelf_choice::ORDERS; i++) {
            labels.push_back(shelf_choice::order_text((shelf_choice::Order)i));
            icons.push_back("list");
        }
        ui::pick_grid("pulka/prefs/library_order"_i18n, labels, icons, (int)shelf_choice::default_order(), [after = std::move(after)](int i) {
            klog::info("prefs", "library_order: {} -> {}", config::get().library_order, shelf_choice::order_word((shelf_choice::Order)i));
            config::get().library_order = shelf_choice::order_word((shelf_choice::Order)i);
            shelf_choice::library().order = (shelf_choice::Order)i;
            ui::save_config();
            after();
        });
    });
    line.help = "pulka/help/library_order";
    return line;
}

Lines start_lines()
{
    return { settings_lines::value("pf_start_tab", "home", "pulka/tiles/start_tab"_i18n, []() { return tab_name(start_now()); }, [](std::function<void()> after) {
        const std::vector<std::string> choices = start_tabs();
        std::vector<std::string>       labels, icons;
        for (const std::string& tab : choices) {
            labels.push_back(tab_name(tab));
            icons.push_back(tab_icon(tab));
        }
        const int at = (int)(std::ranges::find(choices, start_now()) - choices.begin());
        ui::pick_grid("pulka/tools/start_tab"_i18n, labels, icons, at, [choices, after = std::move(after)](int i) {
            klog::info("prefs", "start_tab: {} -> {}", config::get().start_tab, choices[(size_t)i]);
            config::get().start_tab = choices[(size_t)i];
            ui::save_config();
            after();
        });
    }), home_kinds_line(), library_order_line() };
}

// The tabs (config hidden_tabs): each one shown or hidden, at once. They keep their
// data, and the bell still counts what they hold.
Lines tab_lines()
{
    Lines out;
    for (const std::string name : config::HIDEABLE_TABS)
        out.push_back(settings_lines::toggle(std::format("pf_tab_{}", name), tab_icon(name), tab_name(name), [name]() { return !sidebar_logic::is_hidden(config::get().hidden_tabs, name); }, [name](bool shown) {
            klog::info("prefs", "sidebar tab '{}' {}", name, shown ? "shown" : "hidden");
            auto& cfg       = config::get();
            cfg.hidden_tabs = sidebar_logic::set_hidden(tabs::SIDEBAR, cfg.hidden_tabs, name, !shown);
            klog::debug("prefs", "{} tab(s) hidden", cfg.hidden_tabs.size());
            // Pulka cannot start on a tab that is not there: the first of those left
            if (start_now() != cfg.start_tab) {
                klog::info("prefs", "start_tab: {} is hidden, now {}", cfg.start_tab, start_now());
                cfg.start_tab = start_now();
            }
            ui::save_config();
            MainActivity::apply_hidden_tabs();
        }));
    // Once for all of them, on the first.
    out.front().help       = "pulka/help/tabs";
    out.front().help_title = "pulka/prefs/section_tabs"_i18n;
    return out;
}

// The same switches under a look without a sidebar, whose sections stand on Home and
// in its ＋ sheet. Not Downloads: it has a button of its own there, always.
Lines place_lines()
{
    Lines lines = tab_lines();
    std::erase_if(lines, [](const Line& line) { return line.id == "pf_tab_downloads"; });
    lines.front().help       = "pulka/help/places";
    lines.front().help_title = "pulka/prefs/places"_i18n;
    return lines;
}

Line places_line()
{
    return prefs_screens::section({ .id = "pf_screen_places", .icon = "list", .title = "pulka/prefs/places"_i18n, .lines = place_lines,
                                    .says = []() {
                                        const settings_lines::Count c = settings_lines::switches(place_lines());
                                        return kit_text::str("prefs/count", c.on, c.total);
                                    },
                                    .applies = []() { return !appearance::has_sidebar(aurore::Application::getProfileId()); } });
}

Lines menu()
{
    prefs_screens::App app;
    app.hooks      = prefs_hooks();
    app.start      = start_lines;
    app.tabs       = tab_lines;
    app.start_says = []() { return tab_name(start_now()); };
    return settings_lines::join(prefs_screens::menu(std::move(app)), { places_line(), switch1_homebrew_line(), download_screens::line() });
}
}   // namespace

PreferencesTab::PreferencesTab()
    : TabBase("xml/tab/preferences.xml", false), list(this), rows(this->list.content(), menu())
{
    rows.set_on_change(this->refresher());
    this->list.apply(rows.icons());
}

void PreferencesTab::refresh()
{
    perf::Timed timed("Preferences refresh");   // the diagnostic report's timings
    klog::verbose("prefs", "refresh: start tab {}, {} hidden", config::get().start_tab, config::get().hidden_tabs.size());
    rows.refresh();
    this->list.sync();
    download_flow::show_pill();
}

aurore::View* PreferencesTab::create()
{
    return new PreferencesTab();
}
