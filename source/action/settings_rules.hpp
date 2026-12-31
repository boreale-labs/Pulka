// settings_rules — which of Pulka's settings mean something now. One table,
// read by the screens of settings (a line that does not apply is not shown, and
// its value is kept) and tested on its own. Pure: no console, no UI
// (tests/settings_rules). What it is asked with is read by action/settings_facts.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

namespace settings_rules
{

// What the settings depend on. Something that is not known hides nothing: each
// default is the one that shows the most.
struct Facts
{
    bool installer   = true;    // the console can install (kit core/capabilities)
    bool compression = true;    // and rebuild what is installed
    bool launcher    = true;    // a launcher for NUP packages is said to be there
    bool agent       = true;    // the Boréale agent is on the SD card
    bool switch2     = false;   // a Switch 2: the agent there is a kaiHEN plugin, installed and started from an app
    bool atlas       = true;    // Atlas' data is read
    bool sources     = true;    // the title database has a source, or a pack already
    bool sharing     = true;    // this console gives its homebrew files to the others
    bool own_key     = true;    // it has a fingerprint the others can compare
    bool paused      = false;   // the parental controls refuse the exchange with the others
};

enum class Setting
{
    // Downloads
    Prefetch,         // packages fetched ahead of their install
    Launcher,         // "I have a launcher for NUP packages"
    NupPlace,         // where a NUP goes, and in how many files
    Compression,
    // Exchange with other consoles
    SharingPaused,    // why nothing goes through
    OwnKey,
    // Game information
    TitleDatabase,    // what it holds, and its update
    AtlasPictures,
    AtlasData,        // the day of what was read
    // Home Assistant
    Publish,          // Pulka's state, which the agent carries
    InstallAgent,     // in its place without one
    AgentClock,       // the time server the agent measures the clock against
    AgentPlugin,      // a Switch 2: the agent's kaiHEN plugin, and whether it runs
};

// Whether the setting has any effect now.
bool applies(Setting s, const Facts& f);

// The tabs Pulka can start on, of `all`: not those hidden.
std::vector<std::string> start_choices(const std::vector<std::string>& all, const std::vector<std::string>& hidden);
// The tab to start on once `hidden` are: `now`, or the first of the choices when it is not one of them any more.
std::string start_tab(const std::string& now, const std::vector<std::string>& choices);

}   // namespace settings_rules
