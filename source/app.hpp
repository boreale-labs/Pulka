// app — process-wide state: version, build identity, and the read-only /
// developer modes.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "kit_app.hpp"   // version(), commit(), repo_url(), read_only(), dev_mode(): the kit asks for them

namespace app
{

// What the app needs from the console before its first screen. Returns true
// on success; the init-error screen says what failed otherwise.
bool init();
void shutdown();
uint32_t    init_result();   // what init() failed with, 0 when it did not

// is_release(), pr() and self_path() (kit_app.hpp) are defined here.
// The number of the release pull request this build comes from (release-please's
// "chore(main): release X.Y.Z"), 0 for any other build: it is a release candidate,
// not a release, and must not be taken for one (PULKA_RELEASE_PR, CI).
int         release_pr();
// What the header's badge shows beside the version: the commit, preceded by
// "RC #<pull request>" for a release candidate.
std::string badge_commit();
// The release a development build leads to (APP_NEXT_VERSION, CI), else
// version(). For what is shown only: the NACP and the update check keep
// version().
std::string display_version();
// The full build, as the agent's (util/app_build.hpp): "1.4.0+<commit>" for a
// release, "<next release>-dev[.<pull request>]+<commit>" otherwise. What the
// console's registry and Home Assistant are told, in at most `max_size` bytes.
std::string build(size_t max_size);
void        set_self_path(const char* argv0);
// The tab another Boréale homebrew opened Pulka at (a click in its bell:
// --open=<tab>, boreale-link's bl_open_route): one of the main screen's
// tabs (activity/tabs.hpp), "" none or one Pulka does not know.
std::string open_route();
void        set_open_route(int argc, char** argv);
// A page of the user guide (docs/<page>.md), with an anchor: a release's as
// published at its tag, main's for a development build.
std::string doc_url(const std::string& page, const std::string& anchor = "");

// Read-only mode (kit_app.hpp): the tabs hide their write controls.
// After a change, call ui::on_mode_changed() to update what is on screen.
void        set_read_only(bool on);

// Developer mode (kit_app.hpp): the developer tools in Help and about › Developer.
// Saved for every Boréale app of the console (util/developer_mode); a toast says it is on, or that it
// could not be saved: it then holds for this run.
void        set_dev_mode(bool on);

// False while the app is in the background (HOME menu, a system applet …):
// periodic refreshes skip their work then.
bool        in_focus();

}   // namespace app
