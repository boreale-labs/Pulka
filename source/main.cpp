// Pulka — Aurore entry point: loads the preferences, registers the
// custom XML views and shows the tabbed main screen (or the init-error
// screen).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  This program is free software under the GNU
// General Public License v3 or later; it comes with NO WARRANTY. See the
// LICENSE file or <https://www.gnu.org/licenses/gpl-3.0.html> for details.
#include <aurore.hpp>
#include <cxxabi.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <format>
#include <typeinfo>
#ifndef __SWITCH__
#include <fcntl.h>
#include <unistd.h>
#else
#include <switch.h>
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <aurore/cadran/ui/cut_text.hpp>
#include <aurore/cadran/view/cadran_digits.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>
#include <aurore/cadran/view/loading_bar.hpp>
#include <aurore/cadran/view/scroll_view.hpp>

#include "core/sys_platform.h"
#include "action/server_screen_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/lantern_sign_in_flow.hpp"
#include "action/direct_flow.hpp"
#include "ui/keys.hpp"
#include "action/dev_hooks.hpp"
#include "action/appearance_flow.hpp"
#include "action/crypto_flow.hpp"
#include "action/frame_stats_flow.hpp"
#include "action/peer_flow.hpp"
#include "action/screen_flow.hpp"
#include "action/screen_name_logic.hpp"
#include "action/caches_flow.hpp"
#include "action/log_prune_flow.hpp"
#include "action/log_logic.hpp"
#include "action/log_prefs_flow.hpp"
#include "action/platform_report.hpp"
#include "action/report_privacy_flow.hpp"
#include "install/split_stream.hpp"
#include "lantern_app/nup_place.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "homebrew/bivouac_moved.hpp"
#include "library/old_servers.hpp"
#include "library/server_ids.hpp"
#include "library/titles.hpp"
#include "action/companion_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/notice_rules.hpp"
#include "action/notices.hpp"
#include "action/rollback_flow.hpp"
#include "activity/tabs.hpp"
#include "activity/init_error_activity.hpp"
#include "activity/loading_activity.hpp"
#include "activity/main_activity.hpp"
#include "activity/screen_hooks.hpp"
#include "app.hpp"
#include "app_id.h"
#include "core/capabilities.h"
#include "core/platform.h"
#include "core/sim_env.h"
#ifndef __SWITCH__
#include "sim/sim_demo.hpp"
#endif
#include "core/sysinfo.h"
#include "bl_hosver.h"
#include "action/insights.hpp"
#include "action/newer_files.hpp"
#include "action/save_sync_flow.hpp"
#include "action/server_backup_flow.hpp"
#include "activity/insight_notices.hpp"
#include "tab/about_tab.hpp"
#include "tab/catalogue_tab.hpp"
#include "tab/shelf_choice.hpp"
#include "tab/connections_tab.hpp"
#include "tab/downloads_tab.hpp"
#include "tab/home_tab.hpp"
#include "tab/library_tab.hpp"
#include "tab/preferences_tab.hpp"
#include "tab/tab_base.hpp"
#include "ui/festive_overlay.hpp"
#include "action/led_flow.hpp"
#include "action/link_flow.hpp"
#include "action/critical_section_flow.hpp"
#include "util/appearance.hpp"
#include "util/keep_awake.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/developer_mode.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "util/crash_dump.h"
#include "util/crash_report.hpp"
#include "util/diagnostics.hpp"
#include "util/kaihen.hpp"
#include "util/from_playshelf.hpp"
#include "util/app_nro.hpp"
#include "util/boreale_folders.hpp"
#include "util/launcher.hpp"
#include "util/journal_exports.hpp"
#include "util/no_prices.hpp"
#include "util/notices_read.hpp"
#include "util/http.hpp"
#include "util/migrations.hpp"
#include "util/paths.hpp"
#include "util/session_log.hpp"
#include "util/startup.h"
#include "view/cover_placeholder.hpp"
#include "view/loading_mark.hpp"
#include "view/made_in_france.hpp"
#include "view/horizon_scene.hpp"
#include "view/notice_bell.hpp"
#include "view/theme_dial.hpp"
#include "view/reading_covers.hpp"

using namespace aurore::literals;

namespace
{
// The return addresses from the caller up, for a crash file: "" when
// none could be read (desktop).
std::string backtrace_here()
{
    CrashDump d{};
    if (!platform_code_range(&d.module_base, &d.module_size)) d.module_base = d.module_size = 0;
    d.frames = crash_dump_backtrace((uint64_t)(uintptr_t)__builtin_frame_address(0), platform_read64, nullptr, d.frame,
                                    CRASH_DUMP_FRAMES);
    if (d.frames == 0) return "";
    std::string out = "backtrace (innermost first, from the terminate handler):\n";
    for (size_t i = 0; i < d.frames; i++) {
        char where[40];
        crash_dump_where(&d, d.frame[i], where, sizeof(where));
        out += std::format("  #{:<3} {}\n", i, where);
    }
    return out;
}

// An exception nothing caught: what it said, the backtrace and the last
// lines logged go to a file of its own, logs/crashes/crash_<date>.txt
// (util/crash_report.hpp), then Pulka ends as a crash, so Atmosphère's
// report shows where it was thrown (the stack is not unwound yet). Left to
// std::terminate, it would abort(), which hbloader takes as a normal exit:
// back in hbmenu, Aurore's task thread, still running, crashed hbmenu
// instead.
[[noreturn]] void on_terminate()
{
    std::string what = "no exception (std::terminate called directly)";
    if (std::exception_ptr e = std::current_exception()) {
        try {
            std::rethrow_exception(e);
        } catch (const std::exception& x) {
            what = std::string(typeid(x).name()) + ": " + x.what();
        } catch (...) {
            what = "an exception not derived from std::exception";
        }
    }
    const std::string summary = "uncaught " + what;
    const std::string trace = backtrace_here();
    const char* name = crash_report::write(std::time(nullptr), summary.c_str(), trace.empty() ? nullptr : trace.c_str());
    session_log::end_crash(name);
    std::fprintf(stderr, "%s\n", summary.c_str());
    platform_crash();
    std::abort();
}

// A start-up step timed for the diagnostic report (util/startup.h), and said
// in the journal with the time since main().
void mark_step(StartupStep step, const char* name)
{
    startup_mark(step);
    klog::debug("startup", "{}: {} ms since main()", name, startup_elapsed_ms(StartupStep_Main, step));
}

// "Pulka 1.2.0 (abc1234)" for the session and crash files.
std::string build_name()
{
    return std::format("Pulka {} ({})", app::version(), app::commit().empty() ? "?" : app::commit());
}

// The multi-word prefixes of the app's lines: a module is one word of 11
// characters at most (log_logic::set_prefixes; the table outlives the program).
const log_logic::Prefix LOG_PREFIXES[] = {
    { "insights data: ", "insights" }, { "sharing files: ", "share" },  { "shared look: ", "shared" },
    { "saves before an update: ", "saves" }, { "developer mode: ", "mode" }, { "main screen opened", "ui" },
    { "start-up probe failed", "start-up" }, { "peers.json could not be written", "peers" },
};

// The app's multi-word log prefixes. Aurore's lines reach the journal and the
// session file through the kit's own sink (log_settings_flow::apply), so the app
// no longer subscribes to Logger::getLogEvent: a line would be written twice.
void register_log_prefixes()
{
    log_logic::set_prefixes(LOG_PREFIXES, sizeof(LOG_PREFIXES) / sizeof(LOG_PREFIXES[0]));
}

// This run's session file, and a crash file for the run before it when it
// never ended (no end line: a crash Pulka did not catch, a hang closed
// from the HOME menu, the console turned off).
void start_session()
{
    const std::time_t now = std::time(nullptr);
    std::tm tmv{};
    char when[32] = "?";
    if (localtime_r(&now, &tmv)) std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &tmv);
    const std::string header = std::format("=== Pulka session ===\nstarted : {}\nbuild   : {}\n\n", when, build_name());
    const std::string name = session_log::start(paths::sessions_dir(), now, header);
    crash_report::prepare(paths::crashes_dir(), build_name(), "", name);
    if (name.empty()) aurore::Logger::warning("logs: no session file in {}", paths::sessions_dir());

    session_log::Unfinished before;
    if (session_log::unfinished(paths::sessions_dir(), name, &before)) {
        const std::string details = "last lines of logs/sessions/" + before.name + ":\n" +
                                    session_log::last_lines(before.text, 60);
        const char* crash = crash_report::write(
            now, ("the run of " + before.name + " did not end: a crash Pulka did not catch, closed from the HOME "
                  "menu while it hung, or the console turned off").c_str(),
            details.c_str(), false);
        aurore::Logger::warning("logs: the last run ({}) did not end; {}", before.name,
                              *crash ? std::string("see logs/crashes/") + crash : std::string("no crash file written"));
    }
}

// The console, for the session and crash files: "firmware 22.5.0,
// Atmosphère 1.11.1, sysMMC, over a game".
std::string system_line(const SysInfo& si)
{
    const std::string fw = ui::hos_text(si.hos_version);
    const char* storage = diagnostic::storage_name(sysinfo_storage(&si));
    // A Switch 2 has no Atmosphère, and no emuMMC to tell apart.
    const std::string system = sys_platform_get_is_switch2()
                                   ? std::string("Switch 2")
                                   : "Atmosphère " + (si.ams_valid ? std::format("{}.{}.{}", si.ams_major, si.ams_minor, si.ams_micro) : std::string("unknown")) +
                                         ", " + (storage ? storage : "storage unknown");
    return std::format("firmware {}, {}, {}", fw, system,
                       si.applet_mode ? "from the Album (applet)" : "over a game");
}

// The start-up after the loading screen, one step per frame so the loading
// screen moves along (aurore::sync runs a task after the frame is drawn, and
// one queued from a task waits for the next frame). It took a moment on the
// console (the service probe, the SD-card reads, the main screen's build),
// and the screen stayed black for it. Each step is timed for the diagnostic
// report (util/startup.h).

// The developer mode every Boréale app of the console follows, told once what
// this one's own config.json said. Migration: `dev_mode` in config.json goes
// with the first release after 1.0.0.
void follow_developer_mode()
{
    bool& own = config::get().dev_mode;
    if (!developer_mode::start(own) || !own) return;
    own = false;
    config::Snapshot snap;
    if (!config::snapshot(snap) || !config::write(snap)) klog::warn("dev", "dev_mode stays in config.json: dropped at a later save");
}

// The earlier app's own lines (util/from_playshelf), in the journal.
void log_lines(const from_playshelf::Lines& lines)
{
    for (const auto& [level, line] : lines) {
        if (level == 'W') klog::warn("rename", "{}", line);
        else if (level == 'D') klog::debug("rename", "{}", line);
        else klog::info("rename", "{}", line);
    }
}

// The .nro to switch/boreale/ (boreale-kit's util/app_nro): true when the one
// there was started, and this one must quit. Not while the data folder could
// not be moved.
bool take_nro()
{
    const app_nro::Report report = app_nro::take(paths::sd_root(), app::self_path(), app::version());
    app_nro::log(report);
    if (report.launch.empty()) return false;
    if (!launcher::can_launch() || !launcher::launch_nro(report.launch, app::open_route())) {
        klog::warn("folders", "{} cannot be started from here: going on", report.launch);
        return false;
    }
    klog::info("folders", "starting {}", report.launch);
    return true;
}

// The .nro of before in /switch/pulka/, and the PlayShelf one: once this build
// is known to start.
void remove_former_app()
{
    ui::write_later("the earlier app", [root = paths::sd_root(), self = app::self_path(), version = app::version()]() {
        app_nro::log(app_nro::remove_earlier(root, self, version));
        from_playshelf::Lines lines;
        from_playshelf::remove_app(root, self, &lines);
        log_lines(lines);
    });
}

// The last step: `first` built and shown over the loading screen, which stays
// under it: it holds the focus the first screen hands back, so nothing
// focused is ever freed under the stack (ui::replace_screen pops a lock or
// recovery screen).
void show_first(aurore::Activity* first)
{
    perf::Timed t("first screen");   // the build and first draw of the first screen, in the report
    aurore::Application::pushActivity(first, aurore::TransitionAnimation::NONE);
    perf::set_loading(false);   // the loading scene is over: a freeze counts again
    crypto_flow::apply();  // Developer › Encryption: which AES and SHA-256 the installs run on
    caches_flow::apply();  // Developer › the caches section of the report
    frame_stats_flow::apply();  // Help & diagnostics › Developer › Frame statistics, when on
    // Drawn when something changed, and once a second for what changes without
    // saying so (config.json: redraw_on_demand). The frame statistics count
    // the frames drawn and skipped and say which mode ran, so they no longer
    // switch it off.
    aurore::Application::setRedrawOnDemand(config::get().redraw_on_demand);
    log_prune_flow::run();  // the reports and crashes past the limits of Help and about › Logs and reports
    mark_step(StartupStep_FirstScreen, "FirstScreen");
    rollback_flow::started();   // this build starts: nothing to go back from
    server_backup_flow::start();   // Pulka's own backup of the day, on the server the user agreed to
    remove_former_app();
    aurore::Logger::info("start-up: first screen ready after {} ms", startup_elapsed_ms(StartupStep_Main, StartupStep_FirstScreen));
}

// The first screen once the intro is over: checked once a frame.
void after_intro(LoadingActivity* loading, aurore::Activity* first)
{
    if (loading->inIntro()) {
        aurore::sync([loading, first]() { after_intro(loading, first); });
        return;
    }
    mark_step(StartupStep_Intro, "Intro");
    show_first(first);
}

// The first screen, once the console is probed. Constructed only:
// show_first builds it.
aurore::Activity* choose_first()
{
    return new MainActivity();
}

void start(LoadingActivity* loading)
{
    mark_step(StartupStep_LoadingDrawn, "LoadingDrawn");
    aurore::Logger::info("start-up: loading screen drawn after {} ms", startup_elapsed_ms(StartupStep_Main, StartupStep_LoadingDrawn));
    if (config::get().intro) {
        loading->startIntro();
        aurore::Logger::info("start-up: intro, {} ms at least", LoadingActivity::INTRO_US / 1000);
    }
    const bool probed = app::init();
    mark_step(StartupStep_Probed, "Probed");
    if (!probed) {
        aurore::Logger::error("start-up probe failed (0x{:08X}) — showing InitErrorActivity", app::init_result());
        show_first(new InitErrorActivity(app::init_result()));
        return;
    }
    loading->show(LoadingActivity::Step::Settings);
    aurore::sync([loading]() {
        aurore::Activity* first = choose_first();
        mark_step(StartupStep_Settings, "Settings");
        loading->show(LoadingActivity::Step::Screen);
#ifndef __SWITCH__
        // Desktop simulation, for a screenshot of the loading screen.
        if (sim_env_flag("PULKA_SIM_HOLD_LOADING")) {
            aurore::Logger::info("start-up: held on the loading screen (PULKA_SIM_HOLD_LOADING)");
            delete first;
            return;
        }
#endif
        aurore::sync([loading, first]() { after_intro(loading, first); });
    });
}

// The system in the log and in a crash file.
void log_system()
{
    SysInfo si;
    sysinfo_get(&si);
    const std::string system = system_line(si);
    aurore::Logger::info("start-up: {}, {}", build_name(), system);
    crash_report::prepare(paths::crashes_dir(), build_name(), system, session_log::current_name());
}

// The views the XML layouts name (Cadran's own look, the footer's hints and
// the header's badge and settings come with Aurore).
void register_views()
{
    aurore::Application::registerXMLView("ScrollView",      ScrollView::create);
    aurore::Application::registerXMLView("MadeInFrance",    MadeInFrance::create);
    aurore::Application::registerXMLView("HomeTab",         HomeTab::create);
    aurore::Application::registerXMLView("LibraryTab",      LibraryTab::create);
    aurore::Application::registerXMLView("CatalogueTab",    CatalogueTab::create);
    aurore::Application::registerXMLView("DownloadsTab",    DownloadsTab::create);
    aurore::Application::registerXMLView("ConnectionsTab",  ConnectionsTab::create);
    keys::map_keyboard();   // L3 and R3 on a keyboard (desktop, web)
    aurore::Application::registerXMLView("PreferencesTab",  PreferencesTab::create);
    aurore::Application::registerXMLView("AboutTab",        AboutTab::create);

    aurore::Application::registerXMLView("LoadingMark",     LoadingMark::create);
    aurore::Application::registerXMLView("LoadingDial",     ThemeDial::create);
    aurore::Application::registerXMLView("ReadingCovers",   ReadingCovers::create);
    aurore::Application::registerXMLView("LoadingBar",      LoadingBar::create);
    aurore::Application::registerXMLView("CadranIcon",      CadranIcon::create);
    aurore::Application::registerXMLView("CadranDigits",    CadranDigits::create);

    NoticeBell::install();   // the bell goes in the header's row at the right
    horizon_scene::install_headers();
    dev_hooks::install();    // the Profiler's counters and the Inspector's panel
}

// After the main loop: the tasks and writes still running finished, the
// services closed, the session ended.
void shut_down()
{
    // Network tasks still running (an update check, a sign-in waiting for its
    // code): stopped, and waited for a moment, before what they use goes away.
    // The SD-card writes still queued (ui::write_later) are done first.
    perf::stop_watch();   // nothing left to stop when the exit event did it
    http::abort_all();
    ui::finish_background(std::chrono::seconds(3));
    dev_hooks::remove();
    frame_stats_flow::stop();
    link_flow::stop();
    direct_flow::shutdown();   // the link between two consoles, and their network back
    peer_flow::shutdown();
    screen_flow::stop();
    led_flow::shutdown();   // every light out, the restart one stays
    keep_awake::set_always(false);
    app::shutdown();
    http::cleanup();
    klog::debug("quit", "background tasks and writes finished, services closed");
    aurore::Logger::info("quit: after {} s", session_log::uptime_s());
    session_log::end("clean exit");
}

#ifndef __SWITCH__
FILE* s_stats = nullptr;   // PULKA_SIM_STATS's file, when asked (main())
aurore::Time s_stats_last = 0;
#endif

void close_stats()
{
#ifndef __SWITCH__
    if (s_stats) std::fclose(s_stats);
    s_stats = nullptr;
#endif
}

// A class name as the code spells it ("GamesActivity"), for the journal.
std::string readable_type(const char* mangled)
{
    int status = 0;
    char* name = abi::__cxa_demangle(mangled, nullptr, nullptr, &status);
    std::string out = status == 0 && name ? name : mangled;
    std::free(name);
    return out;
}

// Debug: which screen is on top, logged when it changes (looked at every few
// frames: a screen that opens and closes in between is not seen). Verbose: the
// whole stack. Developer › Frame statistics: the screen on top by its name (the
// main screen goes by its tab).
void trace_screens()
{
    static unsigned frame = 0;
    static aurore::Activity* last_top = nullptr;
    static size_t last_depth = 0;
    if (++frame % 6 != 0) return;
    const std::vector<aurore::Activity*> stack = aurore::Application::getActivitiesStack();
    aurore::Activity* top = stack.empty() ? nullptr : stack.back();
    if (top == last_top && stack.size() == last_depth) return;
    if (top)
        aurore::Logger::debug("screen: {} {} (depth {})", stack.size() >= last_depth ? "opened" : "back to",
                              readable_type(typeid(*top).name()), stack.size());
    if (stack.size() > 1) {
        std::string names;
        for (aurore::Activity* a : stack) names += (names.empty() ? "" : " > ") + readable_type(typeid(*a).name());
        aurore::Logger::verbose("screen: stack {}", names);
    }
    last_top = top;
    last_depth = stack.size();
    if (top) {
        const std::string name = dynamic_cast<MainActivity*>(top)
                                     ? TabBase::shown_screen()
                                     : screen_name_logic::activity_screen(readable_type(typeid(*top).name()));
        if (!name.empty()) frame_stats_flow::set_screen(name);
    }
}

// One frame; false once Pulka quits.
bool run_frame()
{
    if (!aurore::Application::mainLoop()) return false;
    led_flow::tick();   // the HOME light, looked at twice a second at most
    trace_screens();
    // The lines the session file waits for, written off the UI thread
    // once they waited long enough (util/session_log.hpp).
    if (session_log::due()) ui::write_later("session log", []() { session_log::flush(); }, "session_log");
    frame_stats_flow::sample();   // Developer › Frame statistics, when on
    cut_text::sample();           // the desktop's texts cut short (PULKA_SIM_CUT_TEXT)
#ifndef __SWITCH__
    if (s_stats) {
        int draws = 0, fill = 0, stroke = 0, text = 0;
        nvgDebugGetStats(aurore::Application::getNVGContext(), &draws, &fill, &stroke, &text);
        const aurore::Time now = aurore::getCPUTimeUsec();
        std::fprintf(s_stats, "%lld %lld %d %d %d %d\n", (long long)now, (long long)(now - s_stats_last), draws, fill,
                     stroke, text);
        s_stats_last = now;
    }
#endif
    return true;
}
}   // namespace

int main(int argc, char* argv[])
{
    // Before the first service command: an NRO on a Switch 2 is told 20.0.0
    // by its loader, which would refuse the play timer (boreale-link's bl_hosver.h).
    bl_hosver_sync();
    mark_step(StartupStep_Main, "Main");
    register_log_prefixes();
    std::set_terminate(on_terminate);
    app::set_self_path(argc > 0 ? argv[0] : nullptr);
    app::set_open_route(argc, argv);

    // config/pulka/ to config/boreale/pulka/, before anything reads or writes
    // the data folder (boreale-kit's util/app_rename). It goes with the first
    // release after Pulka 1.0.0, with the step 6 below and take_nro().
    const app_rename::Report placed = app_rename::relocate();
    // Then what the app kept when it was called PlayShelf (util/from_playshelf).
    // It goes with the same release, with the step 4 below and remove_former_app().
    const app_rename::Report renamed = placed.state == app_rename::State::Stopped
                                           ? app_rename::Report{}
                                           : app_rename::run(from_playshelf::plan());
    if (placed.state == app_rename::State::Stopped || renamed.state == app_rename::State::Stopped) {
        // Nothing written: settings made now would take the place of the
        // user's. Plain ASCII, in English: Aurore is not up yet.
        platform_boot_choice(placed.state == app_rename::State::Stopped
                                 ? "\n  Pulka\n\n  The settings in sd:/config/pulka could not be moved to\n"
                                   "  sd:/config/boreale/pulka. Nothing is lost: they are still there.\n\n"
                                   "  Check the SD card (is it full, or read-only?), then start Pulka again.\n\n  (A) / (B)  Close\n"
                                 : "\n  Pulka (formerly PlayShelf)\n\n  The settings in sd:/config/playshelf could not be moved to\n"
                                   "  sd:/config/boreale/pulka. Nothing is lost: they are still there.\n\n"
                                   "  Check the SD card (is it full, or read-only?), then start Pulka again.\n\n  (A) / (B)  Close\n");
        return EXIT_FAILURE;
    }
    // The card too full for the new folder: the earlier one is used, and what
    // it says of itself is still right, so the step 4 waits.
    const bool moved_in = renamed.state != app_rename::State::Waiting;
    const bool placed_in = placed.state != app_rename::State::Waiting;
    from_playshelf::Lines tidied;
    const from_playshelf::Secrets secrets = from_playshelf::reseal(paths::data_dir(), &tidied);   // before anything opens a secret
    if (renamed.moved && moved_in) from_playshelf::tidy(paths::data_dir(), paths::sd_root(), &tidied);

    // The earlier layouts of the data folder (util/migrations.hpp), the
    // build recorded. Step 1: what the eShop prices left (util/no_prices);
    // step 2: the exported journals to exports/ (util/journal_exports); step
    // 3: what the bell had read to config.json (util/notices_read); step 4:
    // what else PlayShelf is written in (util/from_playshelf); step 5:
    // Bivouac's new address (homebrew/bivouac_moved); step 6: the paths kept
    // under config/pulka/ (util/boreale_folders), which also tells a build from
    // before that going back to it starts it empty. Each goes with the first
    // release after the one that brings it.
    migrations::set_latest(!moved_in ? 3 : placed_in ? 6 : 5);
    std::vector<migrations::Step> steps = {
        { 1, "no_prices", []() { return no_prices::clean(paths::config_file(), config::SCHEMA, paths::cache_dir()); } },
        { 2, "journal_exports", []() { return journal_exports::move(paths::logs_dir() + "/exports", paths::exports_dir()); } },
        { 3, "notices_read",
          []() { return notices_read::carry(paths::data_dir() + "/notices_read.txt", paths::config_file(), config::SCHEMA); } },
    };
    if (moved_in) {
        steps.push_back({ 4, "from_playshelf",
                          [&tidied]() { return from_playshelf::tidy(paths::data_dir(), paths::sd_root(), &tidied); } });
        steps.push_back({ 5, "bivouac_moved", []() { return bivouac_moved::carry(paths::data_dir(), paths::cache_dir()); } });
    }
    if (moved_in && placed_in) {
        steps.push_back({ 6, "boreale_folders", []() {
                             return boreale_folders::rewrite_paths(paths::data_dir(), paths::earlier_data_dir_of(APP_ID));
                         } });
    }
    migrations::run(paths::migrations_file(), steps, app::version());
    mark_step(StartupStep_Migrations, "Migrations");
#ifndef __SWITCH__
    sim_demo::start();   // the simulators' demo: its answers, and on a first start its server and games
#endif
    start_session();
    mark_step(StartupStep_Session, "Session");
    // A way out of main() that skips the end of this function.
    std::atexit([]() { session_log::end("exit"); });
    app_rename::log(placed);
    if (placed_in && take_nro()) {
        session_log::end("moved to switch/boreale");
        return EXIT_SUCCESS;
    }
    // Before anything that could crash: the last start of a build just
    // installed never reached its first screen? Then the previous build is
    // offered (action/rollback_flow.hpp).
    if (rollback_flow::at_start()) {
        session_log::end("exit at start-up (the start-up screen of the previous build)");
        return EXIT_SUCCESS;
    }
    mark_step(StartupStep_Rollback, "Rollback");
    log_system();
    mark_step(StartupStep_System, "System");

    // What the kit asks of the app's screens, before any opens.
    install_screen_hooks();
    report_privacy_flow::install();   // the user's servers, out of all that leaves the console

    // Preferences first: their language replaces the console's once Aurore
    // has read it (Aurore's Cadran, in Application::init()).
    config::load();
    follow_developer_mode();   // before the journal's level: Debug and Verbose are developer levels
    log_prefs_flow::apply();   // the journal's level and rotation (Help and about › Logs and reports), for the app, the kit and the link
    platform_report::log_startup();   // the system, model and firmware, and what this platform lets the app do (kit core/capabilities)
    app_rename::log(renamed);   // what was done at the top, said now that the journal takes lines
    log_lines(tidied);
    // The servers are every Boréale app's (sd:/config/boreale): what Pulka kept
    // for itself goes there, once, before anything reads them, and what it
    // keeps by a server's id follows. Not while a secret of PlayShelf's could
    // not be sealed again: it would be taken for no access at all.
    if (secrets.all) {
        (void)library::carry_old_servers(paths::data_dir() + "/servers.json");   // schema 1, from before Lantern
        const library::ServerIds moved = lantern_sign_in_flow::share_servers();
        library::carry_server_ids(paths::data_dir(), paths::cache_dir(), moved);
        if (!moved.empty()) config::load();   // the servers it chose, under their new ids
    }
    // What is made for a Switch 2 is shown on a Switch 2 alone: said before any catalogue is read (library/titles).
    library::set_console_switch2(sys_platform_get_is_switch2());
    library::set_console_installs(sys_capable(SysCap_Installer));
    shelf_choice::restore();   // the servers the Catalogue showed
    // What Pulka asks to be allowed when it signs in to a Lantern server: all
    // it can use. A server ignores the rights it does not know (SPEC.md § 5.2).
    lantern_kit::set_up({ .scopes = { "library", "saves", "cheats", "requests", "account", "messages", "pickups", "sync.read", "sync.write" },
                          .services         = { services::Service::BACKUPS, services::Service::SAVES },
                          // The families with a switch on a server's page (SPEC.md § 5.12): all of them.
                          .extras           = { services::Extra::GAMES, services::Extra::TITLES, services::Extra::HOMEBREW, services::Extra::CHEATS,
                                                services::Extra::REQUESTS, services::Extra::PICKUPS, services::Extra::WISHES, services::Extra::RANKINGS,
                                                services::Extra::MIRRORS, services::Extra::OFFLINE, services::Extra::COMPANIONS },
                          .kept_connections = install::MAX_CONNECTIONS });   // one for each link of a download (lantern_app/range_source)
    save_sync_flow::carry_consent();  // a sync chosen before saves were a service keeps sending (SPEC.md § 5.12)
    server_sharing_flow::install();   // what Pulka reads: before a server is called (what some require, the ones left alone)
    server_screen_flow::install();    // the servers' screen: after they are shared, and what is sent to them is set up
    lantern_app::set_deposit(lantern_app::resolve_deposit(config::get().deposit_dir, sys_capable(SysCap_Installer)));   // where a `nup` is placed (Preferences › Downloads)
    {
        static const char* LOADED[] = { "missing (first start)", "read", "put aside as config.json.bad", "stuck: not written this run", "newer schema: not written this run" };
        klog::info("config", "config.json {}", LOADED[(int)config::loaded()]);
        const auto& c = config::get();
        klog::debug("config", "language {}, theme {}, text size {}, start tab {}, developer mode {}, read-only {}", c.look.language, c.look.theme,
                    c.look.text_size, c.start_tab, app::dev_mode(), app::read_only());
        klog::debug("config", "downloads: {} connection(s), prefetch {}, screen off {} min; log level {} ({} KB x {} files)",
                    c.connections, c.prefetch, c.screen_off_minutes, c.log_level, c.log_max_kb, c.log_keep_files);
        klog::debug("config", "controller: light {}, haptics {}; console kept awake while running {}", c.controller_led, c.haptics,
                    c.keep_awake);
    }
    // The kit's controller light (Preferences › Controllers and sleep) reads its setting here;
    // "keep the console awake" holds the sleep off for as long as the app runs when on.
    led_flow::install();
    keep_awake::set_always(config::get().keep_awake);
    mark_step(StartupStep_Preferences, "Preferences");

    // Pulka's own theme keys and image slot, before Aurore starts: the
    // theme file the preferences name, read then, knows them.
    ThemeDial::declare();
    CoverPlaceholder::declare();

    appearance_flow::set_home_looks({ appearance::HORIZON });   // its main screen on a shore (activity/shore_home)
    appearance_flow::apply(false);   // the saved Appearance choice, handed to Aurore as the user's profile

    if (!aurore::Application::init()) {
        aurore::Logger::error("Unable to init Aurore Application");
        session_log::end("exit: Aurore could not start");
        return EXIT_FAILURE;
    }
    critical_section_flow::install();   // a close request is held back while the SD card is being written
    mark_step(StartupStep_Borealis, "Borealis");

    // From 1 to 28 December: the garland and the firs over the screens, and
    // a greeting on the 24th to 26th (boreale-kit). Not in the simulator's
    // comparing screenshots, which must not change with the date.
    if (!sim_env_flag("PULKA_SIM_NO_FESTIVE")) ui::festive_install();

    // Aurore starts Cadran itself: the preferences' language (in init()), then
    // their font and theme, the palettes after the design boards, the text
    // size, the footer's hints, the header's version badge and settings, and
    // every screen's look (in createWindow()).
    aurore::Application::createWindow("pulka/title"_i18n);
    mark_step(StartupStep_Window, "Window");

    // No cross-fade when a screen opens or closes: on the console's LCD the
    // two screens blended for 200 ms read as ghosting. 2 ms, not 0: Aurore
    // still runs (and ends) its animations, in whole milliseconds, and a
    // picker's takes half of it.
    aurore::getStyle().addMetric("aurore/animations/show", 2.0f);

    // We own the quit path (B on the sidebar / error screen).
    aurore::Application::setGlobalQuit(false);

    // The freeze watch (developer mode) goes with the loop it watches: left
    // running, it told Aurore's closing as a freeze, and its thread, never
    // joined, ended every run in std::terminate.
    aurore::Application::getExitEvent()->subscribe([]() { perf::stop_watch(); });

    register_views();
    // A Switch 2's kaiHEN, fork and release, in the diagnostic report.
    diagnostic::add_header_line([]() {
        const std::string k = kaihen::report();
        return k.empty() ? std::string() : "kaihen      : " + k + "\n";
    });
    // The bell's entries, before anything sets one. Home has a badge of its
    // own (the games with something to get): the others show theirs.
    notices::start({ .rules = notice_rules::table(),
                     .tabs  = { { tabs::library, "library" }, { tabs::catalogue, "catalogue" },
                                { tabs::downloads, "downloads" }, { tabs::connections, "connections" }, { tabs::about, "about" } },
                     .kind_shown = nullptr,   // every kind is shown
                     .may_ignore = nullptr,   // nothing to ask before one is ignored
                     // In another language: Pulka's own entries said again.
                     .refresh = []() {
                         newer_files::notify();
                         insight_notices::publish(*insights::now());
                         maintenance_flow::say_again();
                         companion_flow::say_again();
                     } });

    // The loading screen first, with nothing slow before it, and drawn at once
    // (no fade: a frame at alpha 0 is a black one). The rest of the start-up
    // runs from the end of that first frame.
    perf::set_loading(true);   // freezes while the loading scene shows are told, not counted
    auto* loading = new LoadingActivity(LoadingActivity::Mode::Start, config::get().intro);
    aurore::Application::pushActivity(loading, aurore::TransitionAnimation::NONE);
    aurore::sync([loading]() { start(loading); });

#ifndef __SWITCH__
    // Desktop measurement (PULKA_SIM_STATS=<file>): one line per frame,
    // "<time us> <frame us> <draw calls> <fill tris> <stroke tris> <text
    // tris>", the counts nanovg's own. The FPS limiter is turned off so the
    // frame time is the work alone.
    if (const char* path = sim_env("PULKA_SIM_STATS")) {
        // Created with an explicit mode (CodeQL: fopen's depends on the umask).
        const int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) {
            s_stats = fdopen(fd, "w");
            if (!s_stats) close(fd);
        }
        aurore::Application::setLimitedFPS(0);
    }
    s_stats_last = aurore::getCPUTimeUsec();
#endif
#ifdef __EMSCRIPTEN__
    // In a browser a frame must hand the thread back to the page (web/README.md):
    // the browser calls one per display refresh, and main() returns at once.
    emscripten_set_main_loop([]() {
        if (run_frame()) return;
        emscripten_cancel_main_loop();
        close_stats();
        shut_down();
    }, 0, false);
    return EXIT_SUCCESS;
#else
    while (run_frame()) {}
    close_stats();

    shut_down();
    return EXIT_SUCCESS;
#endif
}
