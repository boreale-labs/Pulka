// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "app.hpp"

#include <cstdlib>

#include <aurore/cadran/ui/live_prefs.hpp>
#include <aurore/cadran/util/text.hpp>

#include "activity/tabs.hpp"
#include "bl_notices.h"
#include "core/platform.h"
#include "core/sim_env.h"
#include "core/write_guard.h"
#include "kit_text.hpp"
#include "ui/ui.hpp"
#include "util/app_build.hpp"
#include "util/config.hpp"
#include "util/developer_mode.hpp"
#include "util/klog.hpp"

#ifndef APP_VERSION
#define APP_VERSION "0.0.0-dev"
#endif
#ifndef APP_PR
#define APP_PR 0
#endif
#ifndef APP_RELEASE_PR
#define APP_RELEASE_PR 0
#endif
#ifndef APP_NEXT_VERSION
#define APP_NEXT_VERSION ""
#endif
#ifndef APP_RELEASE
#define APP_RELEASE 0
#endif

namespace app
{

bool init()
{
    klog::debug("app", "init: install services are opened on demand");
    // Nothing to probe yet: the install services (ncm, es, ns) are opened by
    // the install engine when it needs them.
    return true;
}

void shutdown()
{
    klog::debug("app", "shutdown");
}

uint32_t init_result() { return 0; }

#ifndef __SWITCH__
// Desktop simulation: the smoke test runs as one made-up build, whatever this
// build's version and commit (PULKA_SIM_VERSION="1.0.0:abcdef0", or "1.0.0:"
// for a release), so its screenshots and its update offer (a simulated 1.1.0)
// do not change with each release.
static const char* sim_version() { return sim_env("PULKA_SIM_VERSION"); }
static std::string sim_part(bool want_commit)
{
    const std::string s = sim_version();
    const size_t colon  = s.find(':');
    if (!want_commit) return s.substr(0, colon);
    return colon == std::string::npos ? "" : s.substr(colon + 1);
}
std::string version()    { return sim_version() ? sim_part(false) : APP_VERSION; }
std::string commit()     { return sim_version() ? sim_part(true) : APP_COMMIT; }
bool        is_release() { return sim_version() ? commit().empty() : APP_RELEASE != 0; }
int         pr()         { return sim_version() ? 0 : APP_PR; }
#else
std::string version()          { return APP_VERSION; }
std::string commit()           { return APP_COMMIT; }
bool        is_release()       { return APP_RELEASE != 0; }
int         pr()               { return APP_PR; }
#endif

// Desktop simulation: PULKA_SIM_RELEASE_PR=<number> is a release candidate
// built from that pull request (for the smoke test's screenshots).
int release_pr()
{
#ifndef __SWITCH__
    if (sim_version()) {
        const char* s = sim_env("PULKA_SIM_RELEASE_PR");
        return s ? std::atoi(s) : 0;
    }
#endif
    return APP_RELEASE_PR && !is_release() ? APP_PR : 0;
}

std::string badge_commit()
{
    const int rc = release_pr();
    if (rc <= 0) return commit();
    return "RC #" + std::to_string(rc) + (commit().empty() ? "" : " · " + commit());
}

std::string display_version()
{
#ifndef __SWITCH__
    if (sim_version()) return version();   // the smoke test's made-up build, as it says
#endif
    const std::string next = APP_NEXT_VERSION;
    return is_release() || next.empty() ? version() : next;
}

std::string build(size_t max_size)
{
    // display_version() is the release a development build leads to.
    return app_build::text(is_release(), version(), display_version(), pr(), commit(), max_size);
}

namespace
{
std::string s_self_path;
}

std::string self_path() { return s_self_path; }

void set_self_path(const char* argv0)
{
    // hbloader passes "sdmc:/switch/…/x.nro"; anything else (nxlink's
    // "sdmc:/switch/.overlays…", a missing argv) is not a file to replace.
    s_self_path.clear();
    if (!argv0) {
        klog::debug("app", "no argv[0]: no file to replace on update");
        return;
    }
    const std::string path = argv0;
    const std::string prefix = "sdmc:/", suffix = ".nro";
    if (path.size() > prefix.size() + suffix.size() && text::starts_with(path, prefix) &&
        text::ends_with(path, suffix))
        s_self_path = path.substr(prefix.size() - 1);
    klog::debug("app", "started from {}", s_self_path.empty() ? "an unknown place (not a .nro on the SD card)" : s_self_path);
}
namespace
{
std::string s_open_route;
}

std::string open_route() { return s_open_route; }

void set_open_route(int argc, char** argv)
{
    char route[BL_NOTICE_ROUTE_MAX];
    s_open_route.clear();
    if (bl_open_route(argc, argv, route, sizeof(route)) && tabs::position_of(std::string("tab/") + route) >= 0)
        s_open_route = route;
    klog::debug("app", "{} argument(s), open route \"{}\"", argc, s_open_route);
}

const char* repo_url()         { return "https://github.com/boreale-labs/Pulka"; }

std::string doc_url(const std::string& page, const std::string& anchor)
{
    // The user guide lives in the repository's docs/ until Pulka has a
    // site: a release's pages at its tag, main's for a development build.
    std::string url = std::string(repo_url()) + "/blob/" + (is_release() ? "v" + version() : std::string("main")) +
                      "/docs/" + page + ".md";
    if (!anchor.empty()) url += "#" + anchor;
    return url;
}

bool in_focus()
{
    return platform_in_focus();
}

bool read_only()            { return core_read_only(); }
void set_read_only(bool on)
{
    klog::info("app", "read-only mode {}", on ? "on" : "off");
    core_set_read_only(on);
}

bool dev_mode() { return developer_mode::on(); }

void set_dev_mode(bool on)
{
    // Logged: a report's header gives the mode at the time it was made, and
    // the toasts before it may tell otherwise.
    if (on != dev_mode()) aurore::Logger::info("developer mode: {}", on ? "on" : "off");
    const bool saved = developer_mode::set(on);
    // What config.json still said, not handed over at the start.
    if (config::get().dev_mode && (saved || !on)) {
        config::get().dev_mode = false;
        ui::save_config();
    }
    if (!saved) ui::notify(kit_text::str("toast/config_err"), ui::Toast::Refused);
    else if (on) ui::notify(kit_text::str("dev/on_all"), ui::Toast::Done);
}

}   // namespace app
