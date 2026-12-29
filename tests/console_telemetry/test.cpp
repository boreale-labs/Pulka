// Host tests for source/util/console_telemetry.cpp and source/homebrew/on_card.cpp:
// what Pulka tells a Lantern server of the console. The games, updates and
// add-ons with their versions, never a homebrew's forwarder; the homebrew a
// server gave and the rest of the card, never a file's name nor a server; the
// words of the system. The document is always one a server takes.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "homebrew/on_card.hpp"
#include "temp_dir.hpp"
#include "util/console_telemetry.hpp"
#include "util/paths.hpp"

using namespace console_telemetry;

namespace
{
constexpr uint64_t ASTER = 0x0100AAAABBBBC000ull, COMET = 0x0100CCCCDDDD0000ull, FORWARDER = 0x050537E2542E2000ull, PROGRAM = 0x0100000000001000ull;

// As the kit completes it before it leaves.
bool sound(lantern::Telemetry d)
{
    d.consent     = "abcdefgh12345678";
    d.uses        = { "view" };
    d.app.name    = "Pulka";
    d.app.version = "1.0.0";
    return lantern::telemetry_problem(d).empty();
}

void test_apps()
{
    const std::map<uint64_t, uint32_t> installed = {
        { ASTER, 0 }, { ASTER + 0x800, 131072 }, { ASTER + 0x1001, 65536 },
        { COMET, 0 },
        { FORWARDER, 0 }, { PROGRAM, 0 },
    };
    const auto apps = apps_of(installed, { { ASTER, "1.3.0" }, { COMET, "1.0.0" }, { FORWARDER, "9" } });
    if (!CHECK(apps.size() == 4)) return;
    CHECK(apps[0].title_id == "0100AAAABBBBC000" && apps[0].app_id == "0100AAAABBBBC000" && apps[0].type == "base");
    // The version shown is the update's: the base's own is not known then.
    CHECK(apps[0].version_code == 0 && apps[0].version_name.empty());
    CHECK(apps[1].app_id == "0100AAAABBBBC800" && apps[1].type == "update" && apps[1].version_code == 131072 && apps[1].version_name == "1.3.0");
    CHECK(apps[2].app_id == "0100AAAABBBBD001" && apps[2].title_id == "0100AAAABBBBC000" && apps[2].type == "dlc" && apps[2].version_code == 65536);
    CHECK(apps[3].app_id == "0100CCCCDDDD0000" && apps[3].version_name == "1.0.0");
    lantern::Telemetry document;
    document.apps = apps;
    CHECK(sound(document));
    // A version no server would take is left out, not the game.
    document.apps = apps_of({ { COMET, 0 } }, { { COMET, "1.0\n" } });
    CHECK(document.apps->size() == 1 && (*document.apps)[0].version_name.empty() && sound(document));
}

// A Switch 2 Edition is a base of the first Switch game's title (Annex A.1, L-A.1-6): said with its own id.
void test_editions()
{
    constexpr uint64_t ASTER_EDITION = 0x0400AAAABBBBC001ull, COMET_EDITION = 0x0400CCCCDDDD0001ull;
    const auto apps = apps_of({ { ASTER, 0 }, { ASTER_EDITION, 65536 }, { ASTER + 0x800, 131072 }, { COMET_EDITION, 0 } },
                              { { ASTER, "1.3.0" }, { COMET, "2.0.0" } });
    if (!CHECK(apps.size() == 4)) return;
    CHECK(apps[0].title_id == "0100AAAABBBBC000" && apps[0].app_id == "0100AAAABBBBC000" && apps[0].type == "base" && apps[0].version_name.empty());
    CHECK(apps[1].title_id == "0100AAAABBBBC000" && apps[1].app_id == "0400AAAABBBBC001" && apps[1].type == "base" && apps[1].version_code == 65536);
    CHECK(apps[1].version_name.empty());   // the update's is the one shown
    CHECK(apps[2].app_id == "0100AAAABBBBC800" && apps[2].version_name == "1.3.0");
    // The edition alone: the game's title, the version the console shows.
    CHECK(apps[3].title_id == "0100CCCCDDDD0000" && apps[3].app_id == "0400CCCCDDDD0001" && apps[3].type == "base" && apps[3].version_name == "2.0.0");
    lantern::Telemetry document;
    document.apps = apps;
    CHECK(sound(document));
}

void test_homebrew()
{
    const auto record = [](const char* id, const char* version, uint64_t build, const char* file) {
        homebrew::Record r;
        r.id         = id;
        r.version    = version;
        r.platform   = "switch";
        r.server_uid = "a-server";
        r.build      = build;
        r.files      = { file };
        return r;
    };
    const homebrew::Record lamp = record("dev.example.lamplight", "2.1.0", 42, "/switch/Lamplight/lamplight.nro");
    homebrew::Record       cut = record("dev.example.cut", "1.0.0", 7, "switch/cut.nro");
    cut.pending = true;
    const std::vector<homebrew::OnCard> card = {
        { "switch/lamplight/Lamplight.nro", "Lamplight", "2.1.0" },   // the book's, in another case
        { "switch/cut.nro", "Cut", "1.0.0" },                         // being installed
        { "switch/notes.nro", "Field Notes", "0.4" },
        { "switch/notes/notes.nro", "Field Notes", "0.4" },           // twice on the card
        { "switch/blank.nro", "  ", "1" },
        { "switch/odd.nro", "Odd Version", "\x01" },
    };
    const auto all = homebrew_of({ { lamp.id, lamp }, { cut.id, cut } }, card);
    if (!CHECK(all.size() == 3)) return;
    CHECK(std::string(all[0].id) == lamp.id && all[0].name.empty() && all[0].version == "2.1.0" && all[0].source == "server");
    CHECK(all[0].build && *all[0].build == 42);
    CHECK(all[1].id.empty() && all[1].name == "Field Notes" && all[1].version == "0.4" && all[1].source == "manual" && !all[1].build);
    CHECK(all[2].name == "Odd Version" && all[2].version.empty());
    // One of a source: a name and a version, as if put there by hand, and nothing of the source
    homebrew::Record timer = record("sand-timer", "0.8", 0, "/switch/sand-timer.nro");
    timer.server_uid.clear();
    timer.source = "https://homebrew.example.org/source.json";
    timer.name   = "Sand Timer";
    const auto sourced = homebrew_of({ { "a source|sand-timer", timer } }, { { "switch/sand-timer.nro", "Sand Timer", "0.8" } });
    CHECK(sourced.size() == 1 && sourced[0].id.empty() && sourced[0].name == "Sand Timer" && sourced[0].version == "0.8" && sourced[0].source == "manual");
    lantern::Telemetry document;
    document.homebrew = all;
    CHECK(sound(document));
}

void test_system()
{
    const auto model = [](uint32_t m, bool s2 = false) { return std::string(system_of({ m, s2, "", "", "", "" }).model); };
    CHECK(model(1) == "switch" && model(3) == "switch" && model(4) == "switch-lite" && model(6) == "switch-oled");
    CHECK(model(0).empty() && model(2).empty() && model(0, true) == "switch-2");
    const auto full = system_of({ 6, false, "23.6.0", "1.12.0", "boreale-agent", "2.0.0" });
    CHECK(full.version == "23.6.0" && full.custom && full.custom->name == "atmosphere" && full.custom->version == "1.12.0");
    CHECK(full.modules && full.modules->size() == 1 && (*full.modules)[0].version == "2.0.0");
    const auto bare = system_of({});
    CHECK(!bare.custom && !bare.modules);
    lantern::Telemetry document;
    document.system = full;
    CHECK(sound(document));
}

void put32(std::string* s, size_t at, uint32_t v)
{
    for (int i = 0; i < 4; i++) (*s)[at + i] = (char)(v >> (8 * i));
}

// A program of `code` bytes, then its assets with a NACP that names it.
std::string nro(const std::string& name, const std::string& version, uint32_t code = 0x100)
{
    std::string out(code + 0x38 + 0x4000, '\0');
    out.replace(0x10, 4, "NRO0");
    put32(&out, 0x18, code);
    out.replace(code, 4, "ASET");
    put32(&out, code + 0x18, 0x38);
    put32(&out, code + 0x20, 0x4000);
    out.replace(code + 0x38, name.size(), name);
    out.replace(code + 0x38 + 0x3060, version.size(), version);
    return out;
}

void test_on_card()
{
    const TempDir dir("console_telemetry");
    const std::string sd = dir.path();
    const auto put = [&sd](const std::string& path, const std::string& bytes) {
        CHECK(paths::ensure_dir(sd + "/" + path.substr(0, path.rfind('/'))) && paths::atomic_write(sd + "/" + path, bytes));
    };
    CHECK(homebrew::on_card(sd).empty());   // no sd:/switch
    put("switch/notes.nro", nro("Field Notes", "0.4"));
    put("switch/Lamplight/lamplight.nro", nro("Lamplight", "2.1.0"));
    put("switch/Lamplight/deep/other.nro", nro("Too Deep", "1"));       // the Homebrew Menu does not go there
    put("switch/nameless.nro", nro("", "1.0"));
    put("switch/short.nro", nro("Short", "1.0").substr(0, 0x200));
    put("switch/text.nro", "not a program");
    put("switch/._notes.nro", nro("A Mac's", "1"));
    put("switch/readme.txt", "nothing");
    const auto all = homebrew::on_card(sd);
    if (!CHECK(all.size() == 2)) return;
    CHECK(all[0].path == "switch/Lamplight/lamplight.nro" && all[0].name == "Lamplight" && all[0].version == "2.1.0");
    CHECK(all[1].path == "switch/notes.nro" && all[1].name == "Field Notes" && all[1].version == "0.4");
}
}   // namespace

int main()
{
    test_apps();
    test_editions();
    test_homebrew();
    test_system();
    test_on_card();
    return CHECK_DONE("console_telemetry tests passed");
}
