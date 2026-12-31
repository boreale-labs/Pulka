// Which settings mean something, for each thing they depend on.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"

#include "action/settings_rules.hpp"

using namespace settings_rules;

int main()
{
    // Nothing known: nothing hidden, but the lines that stand in for another or say why something is stopped.
    {
        const Facts f;
        for (Setting s : { Setting::Prefetch, Setting::Launcher, Setting::NupPlace, Setting::Compression, Setting::OwnKey, Setting::TitleDatabase,
                           Setting::AtlasPictures, Setting::AtlasData, Setting::Publish, Setting::AgentClock })
            CHECK(applies(s, f));
        CHECK(!applies(Setting::SharingPaused, f) && !applies(Setting::InstallAgent, f));
    }
    // No launcher: where its packages go means nothing.
    {
        Facts f;
        f.launcher = false;
        CHECK(applies(Setting::Launcher, f) && !applies(Setting::NupPlace, f));
        // A console that cannot install only places them, whatever the setting says.
        f.installer = false;
        CHECK(applies(Setting::NupPlace, f));
        CHECK(!applies(Setting::Launcher, f) && !applies(Setting::Prefetch, f) && !applies(Setting::Compression, f));
    }
    {
        Facts f;
        f.compression = false;
        CHECK(!applies(Setting::Compression, f) && applies(Setting::Prefetch, f));
    }
    // The fingerprint is asked of a console that shares, and that has one.
    {
        Facts f;
        f.sharing = false;
        CHECK(!applies(Setting::OwnKey, f));
        f.sharing = true;
        f.own_key = false;
        CHECK(!applies(Setting::OwnKey, f));
        f.paused = true;
        CHECK(applies(Setting::SharingPaused, f));
    }
    {
        Facts f;
        f.atlas = false;
        CHECK(!applies(Setting::AtlasPictures, f) && !applies(Setting::AtlasData, f) && applies(Setting::TitleDatabase, f));
        f.sources = false;
        CHECK(!applies(Setting::TitleDatabase, f));
    }
    // Without the agent, the line that installs it stands in for what it carries.
    {
        Facts f;
        f.agent = false;
        CHECK(!applies(Setting::Publish, f) && !applies(Setting::AgentClock, f) && applies(Setting::InstallAgent, f));
    }
    // A Switch 2: no sysmodule to install or set up; the agent's kaiHEN plugin carries what Pulka publishes.
    {
        Facts f;
        CHECK(!applies(Setting::AgentPlugin, f));
        f.switch2 = true;
        f.agent = false;
        CHECK(applies(Setting::AgentPlugin, f) && applies(Setting::Publish, f));
        CHECK(!applies(Setting::InstallAgent, f) && !applies(Setting::AgentClock, f));
        f.agent = true;
        CHECK(!applies(Setting::AgentClock, f) && !applies(Setting::InstallAgent, f));
    }
    // The tab to start on is never a hidden one.
    {
        const std::vector<std::string> all = { "home", "library", "catalogue", "about" };
        CHECK(start_choices(all, {}) == all);
        const auto left = start_choices(all, { "library", "nowhere" });
        CHECK((left == std::vector<std::string>{ "home", "catalogue", "about" }));
        CHECK(start_tab("library", left) == "home");
        CHECK(start_tab("about", left) == "about");
        CHECK(start_tab("library", {}) == "library");
    }
    return CHECK_DONE("settings_rules");
}
