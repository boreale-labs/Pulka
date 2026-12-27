// shore_home — Pulka's main screen under the "horizon" look (the kit's
// view/horizon_home): four places over one landscape, Home (activity/
// shore_play), the Library (shore_library), the Catalogue (shore_catalogue) and
// Downloads (shore_downloads), named at the top between L and R. The rest is in
// the sheet of ＋, each tab on a screen of its own (activity/tab_screen_activity).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "view/horizon_home.hpp"

namespace shore_home
{

// The places' ids.
constexpr const char* PLAY = "home";
constexpr const char* LIBRARY = "library";
constexpr const char* CATALOGUE = "catalogue";
constexpr const char* DOWNLOADS = "downloads";

// The whole content view. `on_place`: a place was shown; true for the first one, which B quits.
horizon_home::HorizonHome* make(std::function<void(bool first)> on_place);

// The place that says what the tab `position` (activity/tabs) does; "" when only the tab does, or
// for a line of it.
std::string place_of(int position, const std::string& row = "");

// The sheet with the notifications and the tabs that have no place.
void open_all();
// Whether a tab was hidden or shown again since this screen was made: its places are no longer those of the settings.
bool outdated();
// The tab of the place shown, for the screen made again; Home for one that has none left.
int tab_of(const std::string& place);

}   // namespace shore_home
