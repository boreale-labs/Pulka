// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/screen_hooks.hpp"

#include <aurore.hpp>

#include <filesystem>
#include <string>

#include <aurore/cadran/ui/hooks.hpp>
#include <aurore/cadran/ui/prefs.hpp>

#include "action/caches_flow.hpp"
#include "action/component_flow.hpp"
#include "action/frame_stats_flow.hpp"
#include "action/log_prefs_flow.hpp"
#include "bl_cache.h"
#include "action/shared_look.hpp"
#include "action/upload_flow.hpp"
#include "activity/main_activity.hpp"
#include "activity/tabs.hpp"
#include "app.hpp"
#include "core/sim_env.h"
#include "tab/dev_tab.hpp"
#include "tab/tab_base.hpp"
#include "link/agent_conf.hpp"
#include "ui/app_hooks.hpp"
#include "ui/ui.hpp"
#include "util/paths.hpp"
#include "util/config.hpp"

namespace
{
// Pulka's logo (branding/mark.svg), Cadran's mark in the header: a frame in
// the aurora's colours (Aurore's teal to violet) around the night, and in it a
// Nordic sled, a pulka, carrying two game cases.
void mark(NVGcontext* vg, float w, float h)
{
    nvgScale(vg, w / 256.0f, h / 256.0f);
    const NVGpaint aurora = nvgLinearGradient(vg, 42, 40, 214, 216, nvgRGB(0x00, 0xFF, 0xCC), nvgRGB(0x8A, 0x5C, 0xFF));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 42, 40, 172, 176, 16);
    nvgFillColor(vg, nvgRGB(0x0E, 0x1A, 0x33));
    nvgFill(vg);
    nvgStrokeWidth(vg, 16);
    nvgStrokePaint(vg, aurora);
    nvgStroke(vg);
    // The two cases: one flat, a play triangle cut out of it, one leaning on it.
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 68, 76, 54, 76, 9);
    nvgMoveTo(vg, 84.6f, 102.5f);
    nvgQuadTo(vg, 84.6f, 97.5f, 89, 100);
    nvgLineTo(vg, 109.5f, 111.6f);
    nvgQuadTo(vg, 113.5f, 114, 109.5f, 116.4f);
    nvgLineTo(vg, 89, 128);
    nvgQuadTo(vg, 84.6f, 130.5f, 84.6f, 125.5f);
    nvgClosePath(vg);
    nvgPathWinding(vg, NVG_HOLE);
    nvgFillColor(vg, nvgRGB(0xE8, 0xEE, 0xF7));
    nvgFill(vg);
    nvgSave(vg);
    nvgTranslate(vg, 130, 152);
    nvgRotate(vg, nvgDegToRad(-14));
    nvgBeginPath(vg);
    nvgRoundedRect(vg, 5, -61, 24, 60, 6);
    nvgFill(vg);
    nvgRestore(vg);
    // The sled's runner.
    nvgBeginPath(vg);
    nvgMoveTo(vg, 64, 168);
    nvgLineTo(vg, 148, 168);
    nvgBezierTo(vg, 178, 168, 190, 150, 190, 120);
    nvgLineCap(vg, NVG_ROUND);
    nvgStrokeWidth(vg, 15);
    nvgStrokePaint(vg, nvgLinearGradient(vg, 64, 120, 190, 168, nvgRGB(0x00, 0xFF, 0xCC), nvgRGB(0x8A, 0x5C, 0xFF)));
    nvgStroke(vg);
    nvgLineCap(vg, NVG_BUTT);
}
// The look Pulka shares with the other Boréale homebrews (config
// look_shared): its words, as config::sanitize keeps them.
shared_look::Look look_of(const config::Config& c)
{
    return { c.look.language, c.look.theme, c.look.text_size, c.look.effects };
}

bool look_ok(const std::string& key, const std::string& value)
{
    config::Config c = config::get();
    std::string*   field = key == "language"  ? &c.look.language
                         : key == "theme"     ? &c.look.theme
                         : key == "text_size" ? &c.look.text_size
                         : key == "effects"   ? &c.look.effects
                                              : nullptr;
    if (!field) return false;
    *field = value;
    config::sanitize(c);
    return *field == value;
}

void write_shared(const std::string& text)
{
    std::string       error;
    const std::string file = shared_look::file(paths::sd_root());
    if (text.empty()) return;
    if (!paths::ensure_dir(file.substr(0, file.rfind('/'))) || !paths::atomic_write(file, text, &error))
        aurore::Logger::warning("shared look: {} not written: {}", file, error);
}

// At start: the shared look's values replace Pulka's, before the first
// screen is drawn.
void follow_shared_look()
{
    config::Config& c = config::get();
    if (!c.look_shared) return;
    std::string text;
    paths::read_file(shared_look::file(paths::sd_root()), text);
    shared_look::Look look = look_of(c);
    write_shared(shared_look::follow(text, look, look_ok));
    c.look.language = look.language;
    c.look.theme = look.theme;
    c.look.text_size = look.text_size;
    c.look.effects = look.effects;
}

// After a change saved: the others take it at their next start.
void share_look()
{
    const config::Config& c = config::get();
    if (!c.look_shared) return;
    std::string text;
    paths::read_file(shared_look::file(paths::sd_root()), text);
    write_shared(shared_look::publish(text, look_of(c)));
}
}   // namespace

void install_screen_hooks()
{
    ui::hooks::Hooks& h = ui::hooks::get();

    h.is_main = [](aurore::Activity* a) { return dynamic_cast<MainActivity*>(a) != nullptr; };
    h.open_tab = [](aurore::Activity* main, int position, const std::string& row) {
        static_cast<MainActivity*>(main)->open_tab(position, row);
    };
    h.update_title = [](aurore::Activity* main) { static_cast<MainActivity*>(main)->update_title(); };
    h.push_main = [](int position, const std::string& row) {
        auto* main = new MainActivity();
        aurore::Application::pushActivity(main, aurore::TransitionAnimation::NONE);
        main->open_tab(position, row);
    };

    h.refresh_shown = []() { TabBase::refresh_shown(); };
    // No tab under the Horizon look's places: Home, where the screens built again open.
    h.shown_screen = []() {
        const std::string tab = TabBase::shown_screen();
        return tab.empty() ? std::string("tab/home") : tab;
    };
    h.main_screen = []() { return TabBase::main_screen(); };
    h.is_tab = [](aurore::View* v) { return dynamic_cast<TabBase*>(v) != nullptr; };
    h.tab_position = [](const std::string& screen) { return tabs::position_of(screen); };
    h.settings_tab = []() { return tabs::preferences; };
    h.rail_icons = []() { return std::vector<std::string>{ "home", "shelf", "server", "download", "", "globe", "settings", "info" }; };

    h.send_report = []() { upload_flow::choose(); };

    // Pulka itself, for the header: its version and commit, its logo,
    // its read-only mode, the console's clock, a tab's name.
    h.version = []() { return app::display_version(); };
    h.commit = []() { return app::badge_commit(); };
    h.is_release = []() { return app::is_release(); };
    h.in_focus = app::in_focus;
    h.read_only = []() { return app::read_only(); };
    h.today = []() { return ui::today_date(); };
    h.mark = mark;
    h.tab_title = [](const std::string& screen) {
        return screen.starts_with("tab/") ? aurore::getStr("pulka/tabs/" + screen.substr(4)) : std::string();
    };
    // The look's preferences live in config.json, and in the look the
    // Boréale homebrews share while Preferences says so (action/shared_look);
    // the simulators' flags are PULKA_SIM_* (core/sim_env.h).
    h.save_prefs = []() {
        const bool saved = ui::save_config();
        share_look();
        return saved;
    };
    // The themes Pulka comes with (the kit's looks/landscape), first in the
    // palette picker after Default.
    h.app_themes_dir = []() { return std::string("@res/themes"); };
    // The user's own theme files, after Aurore's presets in the palette
    // picker (docs/themes.md): sd:/config/boreale/pulka/themes.
    h.themes_dir = []() { return paths::themes_dir(); };
    h.env_flag = [](const char* name) { return sim_env_flag((std::string("PULKA_SIM_") + name).c_str()); };
    follow_shared_look();
    ui::use_prefs(config::get().look);

    // What the kit's own flows ask (ui/app_hooks.hpp).
    ui::app_hooks::Hooks& a = ui::app_hooks::get();
    // The hook is boreale-kit's name for "the screen of the developer switches".
    a.make_dev_tab = []() -> aurore::View* { return new DevTab(); };
    a.mode_changed = []() {
        log_prefs_flow::apply();   // Debug and Verbose are developer levels
        caches_flow::apply();
        frame_stats_flow::apply();
    };
    a.also_at_start = []() { component_flow::at_start(); };   // a newer agent, once a day when "check every day" is on
    // The icons Pulka keeps for the other Boréale homebrews (bl_cache), for the caches section of the report.
    a.icon_cache_stats = [](uint64_t* files, uint64_t* bytes) {
        // Counted, not opened: opening empties a cache of another language.
        char probe[256];
        if (!bl_cache_icon_path(paths::sd_root().c_str(), 0, probe, sizeof(probe))) return false;
        std::error_code ec;
        const std::filesystem::path dir = std::filesystem::path(probe).parent_path();
        *files = 0;
        *bytes = 0;
        for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
            if (!e.is_regular_file(ec) || e.path().extension() != ".jpg") continue;
            (*files)++;
            *bytes += (uint64_t)e.file_size(ec);
        }
        return !ec;
    };

    // The agent's time server follows the one Pulka is set to (ntp_pick_flow).
    a.save_agent_ntp = [](const std::string& host, bool* changed, std::string* error) {
        return agent_conf::save_ntp(host, changed, error);
    };
}
