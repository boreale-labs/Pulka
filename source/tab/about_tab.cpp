// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "tab/about_tab.hpp"

#include "action/download_flow.hpp"
#include "activity/about_screens.hpp"
#include "activity/changelog_activity.hpp"
#include "activity/prefs_screens.hpp"
#include "app.hpp"
#include "kit_text.hpp"
#include "tab/dev_tab.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "util/update.hpp"
#include "view/made_in_france.hpp"

using namespace aurore::literals;

namespace
{
// The newer release the last update check found; empty without one.
std::string newer_version()
{
    const std::string& latest = config::get().update_latest;
    return !latest.empty() && update::compare_versions(latest, app::version()) > 0 ? latest : "";
}

// What Pulka does its own way in boreale-kit's hero.
about_rows::Hooks hooks()
{
    about_rows::Hooks h;
    h.tagline = "pulka/cadran/about/tagline"_i18n;
    // The changes of the running version (the bundled CHANGELOG.md).
    h.open_notes = []() { aurore::Application::pushActivity(new ChangelogActivity()); };
    // With the newer release, in amber.
    h.newer_status = [](bool* newer) {
        const std::string latest = newer_version();
        *newer = !latest.empty();
        if (!*newer) return std::string();
        klog::verbose("about", "newer release known: {}", latest);
        return kit_text::str("about/version", aurore::getStr("pulka/about/version_newer", app::version(), latest));
    };
    // A build of the release pull request says "RC #n" on the version line.
    h.release_pr = []() { return app::release_pr(); };
    h.display_version = app::display_version;   // the release a development build leads to
    h.turn_dev_mode_on = []() { app::set_dev_mode(true); };
    return h;
}

settings_lines::Lines menu()
{
    settings_lines::Line dev = settings_lines::opens(about_rows::ID_DEV, "code", kit_text::str("dev/section"), {}, []() {
        ui::open_screen(new DevTab(), kit_text::str("dev/section"));
    });
    dev.applies = app::dev_mode;
    return { about_screens::updates_line([]() {
                 const std::string latest = newer_version();
                 return latest.empty() ? "" : aurore::getStr("pulka/about/newer", latest);
             }),
             about_screens::help_line(), prefs_screens::logs_line(), dev,
             about_screens::credits_line({ { "pulka/about/credit_base"_i18n, "PlayGuard" } }),   // what Pulka is built on
             about_screens::support_line() };
}
}   // namespace

AboutTab::AboutTab()
    : TabBase("xml/tab/about.xml", false), list(this), about(hooks())
{
    klog::debug("about", "about tab built");
    aurore::Box* column = this->list.content();
    about.add_hero(column);
    this->rows = std::make_unique<settings_rows::Rows>(column, menu());
    auto* france = new MadeInFrance();
    france->setMarginTop(32);
    france->setMarginBottom(8);
    column->addView(france);
    this->list.apply(this->rows->icons());
}

void AboutTab::refresh()
{
    perf::Timed timed("About refresh");   // the diagnostic report's timings
    klog::debug("about", "refresh: version {}, latest known \"{}\", last check \"{}\"", app::version(),
                config::get().update_latest, config::get().update_checked);
    about.refresh();
    this->rows->refresh();
    this->list.sync();
    download_flow::show_pill();
}

aurore::View* AboutTab::create()
{
    return new AboutTab();
}
