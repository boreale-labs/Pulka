// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/console_telemetry.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <utility>

#include "library/installed.hpp"
#include "util/title_id.hpp"

namespace console_telemetry
{

namespace
{
// A game's own id: not a homebrew's forwarder, nor a program of the system.
bool is_game(uint64_t id)
{
    constexpr uint64_t FIRST = 0x0100000000010000ULL, PAST = 0x0200000000000000ULL, PART = 0x1FFF;
    return id >= FIRST && id < PAST && (id & PART) == 0;
}

// One text a server would refuse would keep all the rest from it.
bool taken(const std::string& name, const std::string& version)
{
    lantern::Telemetry one;
    one.consent     = "0000000000000000";
    one.uses        = { "view" };
    one.app.name    = name;
    one.app.version = "1";
    lantern::TelemetryHomebrew h;
    h.name    = name;
    h.version = version;
    one.homebrew.emplace();
    one.homebrew->push_back(std::move(h));
    return lantern::telemetry_problem(one).empty();
}
std::string version_of(const std::string& s) { return taken("name", s) ? s : ""; }

// As two paths of the card compare: no slash first, in any case.
std::string place(std::string path)
{
    path.erase(0, path.find_first_not_of('/'));
    std::ranges::transform(path, path.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return path;
}
}   // namespace

lantern::TelemetrySystem system_of(const System& console)
{
    lantern::TelemetrySystem out;
    // The words of the Switch's profile (Annex A.1); any other model is not said.
    if (console.switch2) out.model = "switch-2";
    else
        switch (console.model) {
            case 1:
            case 3:  out.model = "switch"; break;
            case 4:  out.model = "switch-lite"; break;
            case 6:  out.model = "switch-oled"; break;
            default: break;
        }
    out.version = console.version;
    if (!console.atmosphere.empty()) {
        out.custom.emplace();
        out.custom->name    = "atmosphere";
        out.custom->version = console.atmosphere;
    }
    if (!console.agent.empty()) {
        lantern::TelemetryModule agent;
        agent.name    = console.agent;
        agent.version = console.agent_version;
        out.modules.emplace();
        out.modules->push_back(std::move(agent));
    }
    return out;
}

lantern::Vector<lantern::TelemetryApp> apps_of(const std::map<uint64_t, uint32_t>& installed, const std::map<uint64_t, std::string>& shown)
{
    lantern::Vector<lantern::TelemetryApp> out;
    for (const library::InstalledGame& g : library::installed_games(installed)) {
        if (!is_game(g.id)) continue;
        const auto add = [&](uint64_t id, const char* type, uint32_t version, bool runs) {
            lantern::TelemetryApp app;
            app.title_id     = title_id::text(g.id);
            app.app_id       = title_id::text(id);
            app.type         = type;
            app.version_code = version;
            if (const auto it = shown.find(g.id); runs && it != shown.end()) app.version_name = version_of(it->second);
            out.push_back(std::move(app));
        };
        const uint64_t update = g.id | 0x800;
        const bool     updated = installed.contains(update);
        // The first Switch game, its Switch 2 Edition, or both: each a base of the same title (Annex A.1, L-A.1-6).
        if (g.first) add(g.id, "base", g.version, !updated && !g.edition);
        if (g.edition) add(g.edition, "base", g.edition_version, !updated);
        if (updated) add(update, "update", g.update, true);
        for (const uint64_t id : g.dlcs) {
            const auto it = installed.find(id);
            add(id, "dlc", it == installed.end() ? 0 : it->second, false);
        }
    }
    return out;
}

lantern::Vector<lantern::TelemetryHomebrew> homebrew_of(const std::map<std::string, homebrew::Record>& book, const std::vector<homebrew::OnCard>& card)
{
    lantern::Vector<lantern::TelemetryHomebrew> out;
    std::set<std::string>                       known;   // what the book's put on the card
    std::set<std::pair<std::string, std::string>> named;
    for (const auto& [key, r] : book) {
        for (const std::string& f : r.files) known.insert(place(f));
        if (r.pending) continue;   // neither the old version nor the new one
        lantern::TelemetryHomebrew h;
        if (!r.source.empty()) {
            // From a source: said as one put there by hand, never where it is from
            const std::string name = taken(r.name, "") ? r.name : r.id, version = version_of(r.version);
            if (!taken(name, "") || !named.emplace(name, version).second) continue;
            h.name    = name;
            h.version = version;
            h.source  = "manual";
            out.push_back(std::move(h));
            continue;
        }
        h.id      = r.id;
        h.version = version_of(r.version);
        if (r.build) h.build = r.build;
        h.source = "server";
        out.push_back(std::move(h));
    }
    for (const homebrew::OnCard& c : card) {
        const std::string version = version_of(c.version);
        if (!taken(c.name, "") || known.contains(place(c.path)) || !named.emplace(c.name, version).second) continue;
        lantern::TelemetryHomebrew h;
        h.name    = c.name;
        h.version = version;
        h.source  = "manual";
        out.push_back(std::move(h));
    }
    return out;
}

}   // namespace console_telemetry
