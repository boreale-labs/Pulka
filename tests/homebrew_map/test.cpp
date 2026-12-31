// source/lantern_app/homebrew_map.cpp: entries mapped for the tab: file made
// absolute and https only, a bad one counted and left out, texts made safe.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "lantern_app/homebrew_map.hpp"
#include "library/split_grid.hpp"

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

    // On a Switch 2 the package listed for it is taken, and one listed for
    // another console alone is set apart (L-8.2-15); one that says nothing stays.
    const auto one = [](const char* id, std::vector<const char*> consoles, std::vector<const char*> second = {}) {
        lantern::Homebrew h = entry(id, id, "/files/first.nro");
        for (const char* c : consoles) h.package.consoles.emplace_back(c);
        if (!second.empty()) {
            lantern::Package other;
            other.format = "nro";
            other.file = "/files/second.nro";
            other.size = 8192;
            for (const char* c : second) other.consoles.emplace_back(c);
            h.console_packages.push_back(other);
        }
        return h;
    };
    const std::vector<lantern::Homebrew> consoles = {
        one("org.example.old", { "switch1" }),
        one("org.example.silent", {}),
        one("org.example.both", { "switch1" }, { "switch2" }),
        one("org.example.new", { "switch2" }),
        one("org.example.halfsaid", {}, { "switch1" }),
    };
    HomebrewList two;
    add_homebrew(two, consoles, "https://shelf.example.org", "", "switch2");
    if (CHECK(two.items.size() == 5)) {
        CHECK(two.items[0].apart && !two.items[1].apart && !two.items[2].apart && !two.items[3].apart && two.items[4].apart);
        CHECK(two.items[2].url == "https://shelf.example.org/files/second.nro" && two.items[2].size == 8192);
        const auto taken = lantern::pick_package(two.items[2].entry, "");   // what the install takes
        CHECK(taken && std::string((*taken)->file) == "/files/second.nro");
        CHECK(two.items[0].url == "https://shelf.example.org/files/first.nro");
    }
    // A Switch 1, or a console that cannot tell: nothing is set apart, and a Switch 1 is not shown what is for a
    // Switch 2 alone.
    for (const char* mine : { "switch1", "" }) {
        HomebrewList other;
        add_homebrew(other, consoles, "https://shelf.example.org", "", mine);
        const bool switch1 = std::string_view(mine) == "switch1";
        if (CHECK(other.items.size() == (switch1 ? 4u : 5u))) {
            CHECK(std::ranges::none_of(other.items, &HomebrewItem::apart));
            CHECK(std::ranges::none_of(other.items, [switch1](const HomebrewItem& item) { return switch1 && item.name == "org.example.new"; }));
            CHECK(other.items[2].url == "https://shelf.example.org/files/first.nro");
        }
    }
    // Two servers, the same build: the one that has it for this console.
    HomebrewList only_one, for_two;
    add_homebrew(only_one, std::vector<lantern::Homebrew>{ one("org.example.lamp", { "switch1" }) }, "https://a.example.org", "", "switch2");
    add_homebrew(for_two, std::vector<lantern::Homebrew>{ one("org.example.lamp", { "switch2" }) }, "https://b.example.org", "", "switch2");
    const HomebrewTogether best = together({ &only_one, &for_two });
    CHECK(best.list.items.size() == 1 && !best.list.items[0].apart && best.from[0].list == 1);

    // The tiles set apart start a row of their own: four a row, six before them.
    using library::split_cell;
    using library::split_index;
    CHECK(split_cell(5, 6, 4).row == 1 && split_cell(5, 6, 4).column == 1);
    CHECK(split_cell(6, 6, 4).row == 2 && split_cell(6, 6, 4).column == 0);
    CHECK(split_cell(11, 6, 4).row == 3 && split_cell(11, 6, 4).column == 1);
    CHECK(library::split_rows(12, 6, 4) == 4 && library::split_rows(8, 8, 4) == 2 && library::split_rows(5, 0, 4) == 2);
    CHECK(split_index(1, 3, 6, 12, 4) == 5);    // a short row: its last
    CHECK(split_index(2, 3, 6, 12, 4) == 9);
    CHECK(split_index(3, 3, 6, 12, 4) == 11);
    CHECK(library::split_cell(5, 0, 4).row == 1 && split_cell(5, 9, 4).row == 1);

    // The firmware an entry needs and this console is under (SPEC.md 8.7): a
    // warning's version, "" when it is met or cannot be told.
    lantern::Homebrew needy = entry("org.example.needy", "Needy", "/files/needy.nro");
    CHECK(firmware_needed(needy, "20.0.0").empty());   // no `requires`
    needy.requires_.emplace();
    needy.requires_->text = "A recent system";
    CHECK(firmware_needed(needy, "20.0.0").empty());   // words only
    needy.requires_->min.emplace();
    needy.requires_->min->members.emplace_back("atmosphere", "\"1.9.0\"");
    CHECK(firmware_needed(needy, "20.0.0").empty());   // another condition
    needy.requires_->min->members.emplace_back("firmware", "\"21.0.0\"");
    CHECK(firmware_needed(needy, "20.5.0") == "21.0.0");
    CHECK(firmware_needed(needy, "21.0.0").empty() && firmware_needed(needy, "22.1.0").empty());
    CHECK(firmware_needed(needy, "?").empty() && firmware_needed(needy, "").empty());
    for (const char* odd : { "21", "\"latest\"", "{", "" }) {
        needy.requires_->min->members.back().second = odd;
        CHECK(firmware_needed(needy, "20.0.0").empty());
    }

    return CHECK_DONE("homebrew map: files absolute and https, bad made counted, several servers' lists as one");
}
