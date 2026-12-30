// source/lantern_app/homebrew_map.cpp: entries mapped for the tab: file made
// absolute and https only, a bad one counted and left out, texts made safe.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "lantern_app/homebrew_map.hpp"

using namespace lantern_app;

namespace
{
lantern::Homebrew entry(const char* id, const char* name, const char* file)
{
    lantern::Homebrew h;
    h.id = id;
    h.name = name;
    h.platform = "switch";
    h.version = "1.2.0";
    h.package.format = "nro";
    h.package.file = file;
    h.package.size = 4096;
    return h;
}
}   // namespace

int main()
{
    HomebrewList list;
    const std::vector<lantern::Homebrew> entries = {
        entry("org.example.tide", "Tide Tool", "/files/tide.nro"),
        entry("org.example.cdn", "Cdn Tool", "https://cdn.example.org/cdn.nro"),
        entry("org.example.plain", "Plain", "http://shelf.example.org/plain.nro"),
        entry("org.example.blank", "", "/files/blank.nro"),
    };
    add_homebrew(list, entries, "https://shelf.example.org", "");
    CHECK(list.items.size() == 3 && list.skipped == 1);
    CHECK(list.items[0].url == "https://shelf.example.org/files/tide.nro");
    CHECK(list.items[1].url == "https://cdn.example.org/cdn.nro");
    CHECK(list.items[0].size == 4096 && list.items[0].name == "Tide Tool");
    CHECK(list.items[2].name == "org.example.blank");   // no name: the id

    // A port is listed when its data lies where § 8.6 allows, and counted as
    // skipped when it does not.
    lantern::Homebrew good = entry("org.example.frost", "Frost", "/files/frost.nro");
    good.kind = "port";
    good.port.emplace();
    good.port->data_root = "/switch/frost/";
    lantern::Homebrew bad = good;
    bad.id = "org.example.bad";
    bad.port->data_root = "/etc/";
    HomebrewList ports;
    add_homebrew(ports, std::vector<lantern::Homebrew>{good, bad}, "https://shelf.example.org", "");
    CHECK(ports.items.size() == 1 && ports.skipped == 1);

    // The same app under another id: its name and author, case aside; one
    // with no author is nobody's.
    HomebrewList same;
    std::vector<lantern::Homebrew> apps;
    for (const char* id : { "org.example.lamp", "org.example.lamp-switch2", "org.example.other", "org.example.anon", "org.example.anon2" })
        apps.push_back(entry(id, "Lamp", "/files/a.nro"));
    apps[0].author = "Noor";
    apps[1].author = "noor";
    apps[2].author = "Somebody";
    add_homebrew(same, apps, "https://shelf.example.org", "");
    CHECK(same_app(same, 0) == std::vector<size_t>{ 1 } && same_app(same, 1) == std::vector<size_t>{ 0 });
    CHECK(same_app(same, 2).empty() && same_app(same, 3).empty() && same_app(same, 99).empty());

    // Two servers' lists as one: each id once, its highest build, the earlier
    // server's when both have it, and the server each entry is from.
    const auto listed = [](std::vector<std::pair<const char*, uint64_t>> of, const char* origin) {
        std::vector<lantern::Homebrew> made;
        for (const auto& [id, build] : of) {
            made.push_back(entry(id, id, "/files/a.nro"));
            made.back().build = build;
        }
        HomebrewList out;
        add_homebrew(out, made, origin, "");
        return out;
    };
    const HomebrewList here = listed({ { "org.example.lamp", 2 }, { "org.example.frost", 1 }, { "org.example.tide", 5 } }, "https://a.example.org");
    const HomebrewList there = listed({ { "org.example.frost", 3 }, { "org.example.book", 1 }, { "org.example.lamp", 2 }, { "org.example.tide", 4 } }, "https://b.example.org");
    const HomebrewTogether all = together({ &here, &there });
    if (CHECK(all.list.items.size() == 4 && all.from.size() == 4)) {
        CHECK(all.from[0].list == 0 && all.from[0].item == 0);   // the same build on both
        CHECK(all.from[1].list == 1 && all.from[1].item == 0 && all.list.items[1].url == "https://b.example.org/files/a.nro");
        CHECK(all.from[2].list == 0 && all.list.items[2].entry.build == 5);
        CHECK(all.from[3].list == 1 && all.from[3].item == 1);
    }
    CHECK(together({}).list.items.empty());

    return CHECK_DONE("homebrew map: files absolute and https, bad made counted, several servers' lists as one");
}
