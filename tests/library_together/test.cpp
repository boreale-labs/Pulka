// library/together.cpp: two servers' catalogues as one. A game's packages
// gathered from both, each once; which one is kept when both have it; what
// this console cannot use; where each package comes from; and when a server's
// package can be taken for another's.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/together.hpp"

using namespace library;

namespace
{
constexpr uint64_t ASTER = 0x0100000000010000, COMET = 0x0100000000020000, DUNE = 0x0100000000040000;

Item item(const std::string& name, uint64_t id, uint32_t version, uint64_t size, const std::string& format = "nsp")
{
    Item it;
    it.name = name;
    it.url = "https://h/" + name;
    it.title_id = id;
    it.version = version;
    it.has_version = id != 0;
    it.kind = id ? kind_of(id) : Kind::Unknown;
    it.size = size;
    it.format = format;
    return it;
}

struct Server
{
    Catalog            catalog;
    std::vector<Title> titles;

    explicit Server(std::vector<Item> items)
    {
        this->catalog.items = std::move(items);
        this->titles = group_titles(this->catalog);
    }
};

// A console that installs, no launcher declared.
int installs(const Item& it) { return it.placed() ? 0 : 2; }

OneShelf both(const Server& a, const Server& b, int (*use)(const Item&) = installs)
{
    return together({ { &a.catalog, &a.titles }, { &b.catalog, &b.titles } }, use);
}

const Title* find(const OneShelf& all, uint64_t id)
{
    for (const Title& t : all.titles)
        if (t.id == id) return &t;
    return nullptr;
}

size_t server_of(const OneShelf& all, size_t item) { return all.from[item].catalogue; }

void test_gathered()
{
    const Server a({ item("Aster", ASTER, 0, 1000), item("Aster Update", ASTER | 0x800, 65536, 10), item("Aster DLC A", ASTER + 0x1001, 0, 5),
                     item("Comet", COMET, 0, 70) });
    const Server b({ item("Aster DLC B", ASTER + 0x1002, 0, 6), item("Aster Update 2", ASTER | 0x800, 131072, 20), item("Aster", ASTER, 0, 1001),
                     item("Dune", DUNE, 0, 80) });
    const OneShelf all = both(a, b);
    CHECK(all.titles.size() == 3 && all.first.size() == 3 && all.from.size() == all.catalog.items.size());
    const Title* t = find(all, ASTER);
    if (!CHECK(t)) return;
    const auto& items = all.catalog.items;
    CHECK(t->base >= 0 && server_of(all, (size_t)t->base) == 0);   // both have it: the earlier server's
    if (!CHECK(t->updates.size() == 2 && t->dlcs.size() == 2)) return;
    // The second server's update, the newest, and its add-on
    CHECK(latest_update(*t) == (long)t->updates[0] && items[t->updates[0]].version == 131072 && server_of(all, t->updates[0]) == 1);
    CHECK(items[t->updates[1]].version == 65536 && server_of(all, t->updates[1]) == 0);
    CHECK(items[t->dlcs[0]].name == "Aster DLC A" && server_of(all, t->dlcs[0]) == 0);
    CHECK(items[t->dlcs[1]].name == "Aster DLC B" && server_of(all, t->dlcs[1]) == 1);
    CHECK(t->size == 1000 + 10 + 20 + 5 + 6);
    // Each item is its server's own
    for (size_t i = 0; i < items.size(); i++) CHECK(items[i].url == (all.from[i].catalogue ? b : a).catalog.items[all.from[i].item].url);
    // What the console lacks of it, over the two servers
    const TitleState st = state_of(*t, all.catalog, { { ASTER, 0 }, { ASTER | 0x800, 65536 }, { ASTER + 0x1001, 0 } });
    CHECK(st.base && st.update_available && st.dlcs_missing == 1);
    // The first server that has it, for its name on the screen
    CHECK(all.first[(size_t)(find(all, COMET) - all.titles.data())] == 0 && all.first[(size_t)(find(all, DUNE) - all.titles.data())] == 1);
}

// A Switch 2 Edition stays the game's edition over several servers: beside the base game, the newest one once.
void test_editions()
{
    constexpr uint64_t EDITION = 0x0400000000010001ull;   // Aster's
    const Server a({ item("Aster", ASTER, 0, 1000), item("Comet", COMET, 0, 70) });
    const Server b({ item("Aster Edition", EDITION, 0, 3000), item("Aster Edition, newer", EDITION + 0, 65536, 3100) });
    const Server c({ item("Aster Edition", EDITION, 0, 3000) });
    const OneShelf all = together({ { &a.catalog, &a.titles }, { &b.catalog, &b.titles }, { &c.catalog, &c.titles } }, installs);
    const Title*   t = find(all, ASTER);
    if (!CHECK(all.titles.size() == 2 && t)) return;
    CHECK(t->name == "Aster" && t->base >= 0 && server_of(all, (size_t)t->base) == 0);
    if (!CHECK(t->edition >= 0 && t->edition != t->base)) return;
    CHECK(all.catalog.items[(size_t)t->edition].version == 65536 && server_of(all, (size_t)t->edition) == 1);
    CHECK(t->dlcs.empty() && t->updates.empty());
    // One server alone with it, and every server's own games apart
    const OneShelf one = both(a, c);
    const Title*   u = find(one, ASTER);
    CHECK(u && u->base >= 0 && u->edition >= 0 && server_of(one, (size_t)u->edition) == 1);
    const OneShelf each = apart({ { &a.catalog, &a.titles }, { &c.catalog, &c.titles } });
    if (!CHECK(each.titles.size() == 3)) return;
    CHECK(each.titles[2].id == ASTER && each.titles[2].base == -1 && each.titles[2].edition == 2 && each.from[2].catalogue == 1);
}

void test_once()
{
    // The same version of each on both; an add-on newer on the second; the game itself on the second only
    const Server a({ item("Aster Update", ASTER | 0x800, 65536, 10), item("Aster DLC", ASTER + 0x1001, 0, 5) });
    const Server b({ item("Aster", ASTER, 0, 1000), item("Aster Update", ASTER | 0x800, 65536, 11), item("Aster DLC", ASTER + 0x1001, 65536, 7) });
    const OneShelf all = both(a, b);
    const Title*   t = find(all, ASTER);
    if (!CHECK(t && t->base >= 0 && t->updates.size() == 1 && t->dlcs.size() == 1)) return;
    CHECK(t->name == "Aster");   // by the server that has the game, not "Aster Update"
    CHECK(server_of(all, t->updates[0]) == 0);
    CHECK(server_of(all, t->dlcs[0]) == 1 && all.catalog.items[t->dlcs[0]].version == 65536);

    // Two dumps of the game on a server: one of them, never an add-on of itself
    const Server twice({ item("Aster", ASTER, 0, 1000), item("Aster again", ASTER, 0, 1200) });
    const OneShelf few = both(twice, b);
    const Title*   u = find(few, ASTER);
    CHECK(u && u->dlcs.size() == 1 && few.catalog.items[(size_t)u->base].size == 1000);
}

void test_use()
{
    const Server nup({ item("Aster", ASTER, 0, 900, "nup"), item("Aster Update", ASTER | 0x800, 131072, 9, "nup"), item("Comet", COMET, 0, 70, "nup") });
    const Server nsz({ item("Aster", ASTER, 0, 500, "nsz"), item("Aster Update", ASTER | 0x800, 65536, 5, "nsz") });
    // Installed here: what only a launcher takes is not offered beside it
    OneShelf     all = both(nup, nsz);
    const Title* t = find(all, ASTER);
    if (!CHECK(t && t->base >= 0 && t->updates.size() == 1)) return;
    CHECK(all.catalog.items[(size_t)t->base].format == "nsz" && all.catalog.items[t->updates[0]].version == 65536);
    CHECK(find(all, COMET) && find(all, COMET)->base >= 0);   // the only one there is stays, as with one server
    // A console that only places packages
    all = both(nup, nsz, [](const Item& it) { return it.placed() ? 1 : 0; });
    t = find(all, ASTER);
    CHECK(t && all.catalog.items[(size_t)t->base].placed() && t->updates.size() == 1 && all.catalog.items[t->updates[0]].version == 131072);
}

void test_unnamed()
{
    Item x = item("homebrew.nsp", 0, 0, 7), y = item("other name.nsp", 0, 0, 7), z = item("homebrew.nsp", 0, 0, 8), w = item("aster.nsp", 0, 0, 1000);
    x.sha256 = y.sha256 = std::string(64, 'a');
    z.sha256 = std::string(64, 'b');
    w.sha256 = std::string(64, 'c');
    Item aster = item("Aster", ASTER, 0, 1000);
    aster.sha256 = w.sha256;
    // The same file under two names is one; the same name is not the same file; one another server names is that one
    const OneShelf all = both(Server({ x, w }), Server({ y, z, aster }));
    CHECK(all.titles.size() == 3 && all.catalog.items.size() == 3);
    // Nothing known of the files: both stay
    CHECK(both(Server({ item("a.nsp", 0, 0, 7) }), Server({ item("a.nsp", 0, 0, 7) })).titles.size() == 2);
}

void test_words()
{
    Server a({ item("Aster", ASTER, 0, 1000) }), b({ item("Aster", ASTER, 0, 1000) });
    a.catalog.sheets[ASTER] = { "", "A short text." };
    b.catalog.sheets[ASTER] = { "https://b/banner.jpg", "Another." };
    a.catalog.motd = "Hello";
    a.catalog.sections.push_back({ "s", "S", { 0 }, "", "" });
    a.titles = group_titles(a.catalog);
    const OneShelf all = both(a, b);
    CHECK(all.catalog.sheets.at(ASTER).summary == "A short text." && all.catalog.sheets.at(ASTER).banner_url == "https://b/banner.jpg");
    // A server's own words and shelves are not everyone's
    CHECK(all.catalog.motd.empty() && all.catalog.sections.empty() && all.titles[0].sections.empty());
    CHECK(together({}, installs).titles.empty());
}

void test_apart()
{
    // Every server's own games, one server after the other: Aster twice, each with what its server has of it
    Server a({ item("Aster", ASTER, 0, 1000), item("Comet", COMET, 0, 70) });
    a.catalog.sections.push_back({ "s", "S", { 0 }, "", "" });
    a.titles = group_titles(a.catalog);
    const Server   none({});
    const Server   b({ item("Aster", ASTER, 0, 1000), item("Aster Update", ASTER | 0x800, 65536, 10), item("Aster DLC", ASTER + 0x1001, 0, 5) });
    const OneShelf all = apart({ { &a.catalog, &a.titles }, { &none.catalog, &none.titles }, { &b.catalog, &b.titles } });
    const std::vector<size_t> whose{ 0, 0, 2 };
    if (!CHECK(all.titles.size() == 3 && all.first == whose && all.from.size() == 5)) return;
    const Title& t = all.titles[2];
    CHECK(t.id == ASTER && all.titles[0].updates.empty() && all.titles[0].sections.empty());
    if (!CHECK(t.base >= 0 && t.updates.size() == 1 && t.dlcs.size() == 1)) return;
    for (const size_t i : { (size_t)t.base, t.updates[0], t.dlcs[0] })
        CHECK(all.from[i].catalogue == 2 && all.catalog.items[i].name == b.catalog.items[all.from[i].item].name);
    CHECK(place_apart(all.first, 0) == 0 && place_apart(all.first, 1) == 1 && place_apart(all.first, 2) == 0);
    CHECK(apart({}).titles.empty());
}

void test_same_package()
{
    const Item nsz = item("Aster", ASTER, 0, 500, "nsz");
    CHECK(same_package(nsz, item("Aster [v0]", ASTER, 0, 501, "nsz")));
    CHECK(!same_package(nsz, item("Aster", ASTER, 0, 500, "nup")));
    CHECK(!same_package(nsz, item("Aster", ASTER, 0, 500, "nsp")));
    CHECK(!same_package(nsz, item("Aster", ASTER, 65536, 500, "nsz")));
    CHECK(!same_package(nsz, item("Aster", ASTER + 0x1001, 0, 500, "nsz")));
    CHECK(!same_package(item("a", 0, 0, 1), item("a", 0, 0, 1)));
    // The same bytes, whatever each server says of them
    Item x = item("a.nsp", 0, 0, 7), y = item("b", ASTER, 0, 7, "nsz");
    x.sha256 = y.sha256 = std::string(64, 'a');
    CHECK(same_package(x, y));
    y.size = 8;
    CHECK(!same_package(x, y));
}
}   // namespace

int main()
{
    test_gathered();
    test_editions();
    test_once();
    test_use();
    test_unnamed();
    test_words();
    test_apart();
    test_same_package();
    return CHECK_DONE("library together: the packages of several servers as one catalogue, each once, from its own server passed");
}
