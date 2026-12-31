// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/settings_rules.hpp"

#include <algorithm>

namespace settings_rules
{

bool applies(Setting s, const Facts& f)
{
    switch (s) {
        // Fetched ahead of an install: a console that only places files has none.
        case Setting::Prefetch: return f.installer;
        // A `nup` is for a Switch 2 launcher: a Switch 1 is shown neither the packages nor where they go.
        case Setting::NupPlace: return f.switch2;
        case Setting::Switch1Homebrew: return f.switch2;
        case Setting::Compression: return f.installer && f.compression;

        case Setting::SharingPaused: return f.paused;
        case Setting::OwnKey: return f.sharing && f.own_key;

        case Setting::TitleDatabase: return f.sources;
        case Setting::AtlasPictures:
        case Setting::AtlasData: return f.atlas;

        // A Switch 2 has no sysmodule for Pulka to install or to set up.
        case Setting::Publish: return f.agent || f.switch2;
        case Setting::AgentClock: return f.agent && !f.switch2;
        case Setting::InstallAgent: return !f.agent && !f.switch2;
        case Setting::AgentPlugin: return f.switch2;
    }
    return true;
}

std::vector<std::string> start_choices(const std::vector<std::string>& all, const std::vector<std::string>& hidden)
{
    std::vector<std::string> out;
    for (const std::string& tab : all)
        if (!std::ranges::contains(hidden, tab)) out.push_back(tab);
    return out;
}

std::string start_tab(const std::string& now, const std::vector<std::string>& choices)
{
    return choices.empty() || std::ranges::contains(choices, now) ? now : choices.front();
}

}   // namespace settings_rules
