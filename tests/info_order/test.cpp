// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/about.hpp"
#include "library/info_order.hpp"

using namespace info_order;
using V = std::vector<Source>;
using enum Source;

int main()
{
    // Without an order, each kind keeps its own.
    Prefs p;
    CHECK((listed(p) == V{ Console, Server, Nlib, Atlas }));
    CHECK((of(Kind::Identity, p) == V{ Console, Database, Nlib, Server, Atlas }));
    CHECK((of(Kind::Banner, p) == V{ Server, Nlib, Atlas }));
    CHECK((of(Kind::Text, p) == V{ Nlib, Server }));
    CHECK((of(Kind::Rank, p) == V{ Server, Atlas }));
    CHECK(before(Kind::Text, Nlib, Server, p));
    CHECK(!before(Kind::Text, Server, Nlib, p));

    // A source turned off is asked for nothing; the title database stays.
    p.nlib = false;
    CHECK((of(Kind::Text, p) == V{ Server }));
    CHECK((of(Kind::Identity, p) == V{ Console, Database, Server, Atlas }));
    CHECK(!before(Kind::Text, Nlib, Server, p));
    CHECK(before(Kind::Text, Server, Nlib, p));
    p.server = p.console = p.atlas = false;
    CHECK(of(Kind::Text, p).empty());
    CHECK((of(Kind::Identity, p) == V{ Database }));

    // The user's order is one for everything.
    p = {};
    p.order = "server,atlas,console,nlib";
    CHECK((listed(p) == V{ Server, Atlas, Console, Nlib }));
    CHECK((of(Kind::Identity, p) == V{ Server, Atlas, Console, Database, Nlib }));
    CHECK((of(Kind::Banner, p) == V{ Server, Atlas, Nlib }));
    CHECK((of(Kind::Text, p) == V{ Server, Nlib }));
    CHECK((of(Kind::Rank, p) == V{ Server, Atlas }));

    // Unknown words and repeats are left out, the missing ones come after.
    p.order = "nlib,,moon,nlib,console";
    CHECK((listed(p) == V{ Nlib, Console, Server, Atlas }));

    // Moving one place, from the order shown.
    p.order.clear();
    CHECK(moved(p, Server, -1) == "server,console,nlib,atlas");
    CHECK(moved(p, Server, 1) == "console,nlib,server,atlas");
    CHECK(moved(p, Console, -1).empty());
    CHECK(moved(p, Atlas, 1).empty());
    CHECK(moved(p, Database, -1).empty());

    // A page's texts: Nlib API's first as it always was, the server's where it has none.
    const library::Told  nlib{ "Nlib intro", "", { "n1" } };
    library::Sheet       sheet;
    sheet.summary = "Server summary";
    sheet.description = "Server description";
    sheet.screenshots = { "s1" };
    sheet.credits = { { "summary", "Wikipedia", "", "" } };
    p = {};
    library::About a = library::about_of(nlib, sheet, p);
    CHECK(a.intro == "Nlib intro" && !a.intro_served);
    CHECK(a.summary == "Server summary");   // credited: still shown
    CHECK(a.description == "Server description" && a.description_served);
    CHECK((a.screenshots == std::vector<std::string>{ "n1" }) && !a.screenshots_served);

    // The server first: its words, Nlib API's where it has none.
    p.order = "server,nlib";
    a = library::about_of(nlib, sheet, p);
    CHECK(a.intro == "Server summary" && a.intro_served && a.summary.empty());
    CHECK((a.screenshots == std::vector<std::string>{ "s1" }) && a.screenshots_served);
    a = library::about_of(nlib, library::Sheet{}, p);
    CHECK(a.intro == "Nlib intro" && !a.intro_served);

    // A source turned off says nothing.
    p.server = false;
    a = library::about_of(nlib, sheet, p);
    CHECK(a.intro == "Nlib intro" && a.description.empty() && a.summary.empty());

    return CHECK_DONE("info order: each kind's own, the user's, the sources turned off, moved one place");
}
