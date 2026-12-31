// library/titles.cpp: a catalogue's items gathered by game (a base game, its
// updates newest first, its add-ons; an item without a title id on its
// own), each game's name, icon and date; the search (case, accents, a title
// id), a section, the three orders.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/titles.hpp"

using namespace library;

namespace
{
Item item(const std::string& name, uint64_t id, uint32_t version, uint64_t size)
{
    Item it;
    it.name = name;
    it.url = "https://h/" + name;
    it.title_id = id;
    it.version = version;
    it.kind = id ? kind_of(id) : Kind::Unknown;
    it.size = size;
    return it;
}

const Title* find(const std::vector<Title>& titles, uint64_t id)
{
    for (const Title& t : titles)
        if (t.id == id) return &t;
    return nullptr;
}

void test_group()
{
    Catalog c;
    c.items.push_back(item("Aster Update [0100000000010800][v65536].nsp", 0x0100000000010800, 65536, 10));
    c.items.push_back(item("Aster [0100000000010000][v0].nsp", 0x0100000000010000, 0, 1000));
    c.items.push_back(item("Aster Update 2 [0100000000010800][v131072].nsp", 0x0100000000010800, 131072, 20));
    c.items.push_back(item("Aster DLC B", 0x0100000000011002, 0, 5));
    c.items.push_back(item("Aster DLC A", 0x0100000000011001, 0, 5));
    c.items.push_back(item("homebrew.nsp", 0, 0, 7));
    c.items.push_back(item("Comet Update [0100000000020800][v65536].nsz", 0x0100000000020800, 65536, 3));
    // Two sections share a game: it is in both, at its first item's place in each.
    c.sections.push_back({ "updates", "Updates", { 6, 2, 0 }, "", "" });
    c.sections.push_back({ "ranked", "Most played", { 1, 6 }, "most-played", "2026-12-21" });

    const std::vector<Title> titles = group_titles(c);
    CHECK(titles.size() == 3);
    CHECK(select_titles(titles, "", Sort::Name, "updates") == std::vector<size_t>({ 0, 2 }));
    CHECK(select_titles(titles, "", Sort::Section, "updates") == std::vector<size_t>({ 2, 0 }));   // the server's order
    CHECK(select_titles(titles, "", Sort::Section, "ranked") == std::vector<size_t>({ 0, 2 }));
    CHECK(select_titles(titles, "", Sort::Section) == std::vector<size_t>({ 0, 2, 1 }));   // no section: by name
    const Title* aster = find(titles, 0x0100000000010000);
    if (!CHECK(aster)) return;
    CHECK(aster->name == "Aster");
    CHECK(aster->base == 1);
    CHECK(aster->updates == std::vector<size_t>({2, 0}));
    CHECK(latest_update(*aster) == 2);
    CHECK(aster->dlcs == std::vector<size_t>({4, 3}));
    CHECK(aster->size == 1040);
    CHECK((aster->sections == std::map<std::string, size_t>{ { "updates", 1 }, { "ranked", 0 } }));

    const Title* comet = find(titles, 0x0100000000020000);
    if (!CHECK(comet)) return;
    CHECK(comet->name == "Comet Update");   // the first item's, without the file's tags
    CHECK(comet->base == -1);
    CHECK(latest_update(*comet) == 6);

    const Title* hb = find(titles, 0);
    if (!CHECK(hb)) return;
    CHECK(hb->name == "homebrew");
    CHECK(hb->base == 5);
    CHECK(latest_update(*hb) == -1);
}

void test_two_bases()
{
    Catalog c;
    c.items.push_back(item("Game v1", 0x0100000000030000, 65536, 1));
    c.items.push_back(item("Game v0", 0x0100000000030000, 0, 1));
    const std::vector<Title> titles = group_titles(c);
    if (!CHECK(titles.size() == 1)) return;
    CHECK(titles[0].base == 0);
    CHECK(titles[0].dlcs == std::vector<size_t>({1}));
}

// A Switch 2 Edition is the same game as the first Switch one: one title with both, and which one a console
// takes depends on the console.
void test_editions()
{
    constexpr uint64_t GAME = 0x0100000000050000, EDITION = 0x0400000000050001, ALONE = 0x0400000000060001;
    Catalog c;
    c.items.push_back(item("Dune Edition", EDITION, 0, 3000));
    c.items.push_back(item("Dune", GAME, 0, 1000));
    c.items.push_back(item("Dune Update", GAME + 0x800, 65536, 10));
    c.items.push_back(item("Dune Edition, an older dump", EDITION, 0, 2900));
    c.items.push_back(item("Reef Edition", ALONE, 65536, 500));
    c.sections.push_back({ "new", "New", { 0, 4 }, "", "" });

    set_console_switch2(false);   // a Switch 1
    CHECK(!console_switch2());
    std::vector<Title> titles = group_titles(c);
    if (!CHECK(titles.size() == 2)) return;
    const Title* dune = find(titles, GAME);
    if (!CHECK(dune)) return;
    CHECK(dune->name == "Dune" && dune->base == 1 && dune->edition == 0 && dune->dlcs.empty());
    CHECK(dune->updates == std::vector<size_t>({ 2 }));
    CHECK(dune->size == 1010);   // what this console can take
    CHECK(dune->sections.contains("new"));
    CHECK(game_item(*dune) == 1 && edition_item(*dune) == -1);
    CHECK(is_game_item(*dune, 0) && is_game_item(*dune, 1) && !is_game_item(*dune, 2));
    const Title* reef = find(titles, 0x0100000000060000);
    if (!CHECK(reef)) return;
    CHECK(reef->name == "Reef Edition" && reef->base == -1 && reef->edition == 4);
    CHECK(game_item(*reef) == -1);

    set_console_switch2(true);   // a Switch 2
    titles = group_titles(c);
    dune = find(titles, GAME);
    reef = find(titles, 0x0100000000060000);
    if (!CHECK(dune && reef)) return;
    CHECK(dune->size == 6910);
    CHECK(game_item(*dune) == 0 && edition_item(*dune) == 0);
    CHECK(game_item(*reef) == 4);

    // On the console: either is the game, the edition is said, the update is the game's.
    CHECK(installed_edition({ { EDITION, 0 } }, GAME) == EDITION && installed_edition({ { GAME, 0 } }, GAME) == 0);
    CHECK(installed_edition({ { EDITION + 0x800, 0 }, { ALONE, 0 } }, GAME) == 0 && installed_edition({ { EDITION, 0 } }, 0) == 0);
    TitleState st = state_of(*dune, c, { { EDITION, 0 } });
    CHECK(st.base && st.edition && st.version == 0 && st.update_available);
    st = state_of(*dune, c, { { GAME, 0 }, { GAME + 0x800, 65536 } });
    CHECK(st.base && !st.edition && !st.update_available);
    st = state_of(*dune, c, { { GAME, 0 }, { EDITION, 131072 } });
    CHECK(st.base && st.edition && st.version == 131072 && !st.update_available);
    CHECK(!state_of(*dune, c, { { ALONE, 0 } }).base);
    CHECK(is_installed(c.items[0], { { EDITION, 0 } }) && !is_installed(c.items[1], { { EDITION, 0 } }));
    set_console_switch2(false);
}

// What a Switch 1 is shown: what is surely made for a Switch 2 goes, what cannot be told stays.
void test_keep_runnable()
{
    constexpr uint64_t GAME = 0x0100000000050000, NATIVE = 0x0400000000070000;
    CHECK(switch2_title(NATIVE) && switch2_title(NATIVE + 0x800) && switch2_title(0x0400000000050001) && !switch2_title(GAME) && !switch2_title(0));
    Item nup;
    nup.title_id = GAME;
    nup.format   = "nup";
    Item unknown;   // no title id: stays
    CHECK(nup.switch2_only() && !unknown.switch2_only());

    Catalog c;
    Item    game, native, update;
    game.title_id   = GAME;
    native.title_id = NATIVE;
    update.title_id = NATIVE + 0x800;
    c.items         = { native, game, update, nup, unknown };
    c.sections      = { { "mixed", "Mixed", { 0, 4, 1 }, "", "" }, { "two", "Two", { 2, 3 }, "", "" }, { "empty", "Empty", {}, "", "" } };

    set_console_switch2(true);
    Catalog all = c;
    keep_runnable(all);
    CHECK(all.items.size() == 5 && all.sections.size() == 3 && runs_here(NATIVE));

    set_console_switch2(false);
    CHECK(!runs_here(NATIVE) && runs_here(GAME) && runs_here(0));
    keep_runnable(c);
    if (!CHECK(c.items.size() == 2 && c.sections.size() == 2)) return;
    CHECK(c.items[0].title_id == GAME && !c.items[0].placed() && c.items[1].title_id == 0);
    CHECK(c.sections[0].id == "mixed" && c.sections[0].items == std::vector<size_t>({ 1, 0 }));
    CHECK(c.sections[1].id == "empty");   // empty as the server sent it: not ours to drop
}

void test_names()
{
    CHECK(fold("Créatures ÉCARLATE Œuvre") == "creatures ecarlate oeuvre");
    CHECK(fold("ゼルダ") == "ゼルダ");
    CHECK(fold("Straße") == "strasse");
    CHECK(clean_name("Game [0100ABCD00010000][v0].nsp") == "Game");
    CHECK(clean_name("Game (EU) [v0].XCI") == "Game (EU)");
    CHECK(clean_name("archive.tar") == "archive.tar");
    CHECK(clean_name("[only tags]") == "[only tags]");
    // Sorted by folded name, each name folded once; equal names keep their order.
    std::vector<std::pair<std::string, int>> games = {
        { "Étoile", 1 }, { "aster", 2 }, { "etoile", 3 }, { "Comet", 4 }, { "ASTER", 5 } };
    sort_folded(games, [](const auto& g) -> const std::string& { return g.first; });
    std::vector<int> order;
    for (const auto& g : games) order.push_back(g.second);
    CHECK(order == std::vector<int>({ 2, 5, 4, 1, 3 }));
}

void test_select()
{
    std::vector<Title> t(4);
    t[0].name = "Bravo";
    t[0].size = 10;
    t[0].id = 0x0100000000010000;
    t[0].sections = { { "a", 0 } };
    t[1].name = "alpha";
    t[1].size = 30;
    t[1].sections = { { "b", 0 } };
    t[2].name = "Écho";
    t[2].size = 20;
    t[2].id = 0x0100000000030000;
    t[2].sections = { { "a", 0 }, { "b", 0 } };
    t[3].name = "Delta";
    t[3].id = 0x01006F8002326000;
    t[3].size = 20;
    t[3].sections = { { "b", 0 } };

    CHECK(select_titles(t, "", Sort::Name) == std::vector<size_t>({1, 0, 3, 2}));
    CHECK(select_titles(t, "", Sort::Largest) == std::vector<size_t>({1, 3, 2, 0}));
    Selection dated;
    dated.facts = [&](uint64_t id) {
        Facts f;
        if (id == t[0].id) f.release_date = 20200101;
        if (id == t[2].id) f.release_date = 20220101;
        return f;
    };
    CHECK(select_titles(t, "", Sort::Newest, "", dated) == std::vector<size_t>({2, 0, 1, 3}));
    CHECK(select_titles(t, "ECHO", Sort::Name) == std::vector<size_t>({2}));
    CHECK(select_titles(t, "a", Sort::Name, "a") == std::vector<size_t>({0}));
    CHECK(select_titles(t, "", Sort::Name, "b") == std::vector<size_t>({1, 3, 2}));
    // A search also finds a game by the names Atlas gives it (a series, a developer), from 3 letters: not "an".
    {
        Selection rel;
        rel.related = [&](uint64_t id) { return id == t[2].id ? std::string("An Èxample saga\nAcme Studio\n") : std::string(); };
        CHECK(select_titles(t, "saga", Sort::Name, "", rel) == std::vector<size_t>({ 2 }));
        CHECK(select_titles(t, "acme stu", Sort::Name, "", rel) == std::vector<size_t>({ 2 }));
        CHECK(select_titles(t, "ex", Sort::Name, "", rel).empty());   // 2 letters: only by the name
        CHECK(select_titles(t, "saga", Sort::Name).empty());           // no names known
    }
    CHECK(select_titles(t, "6f80023", Sort::Name).empty());   // too short for an id
    CHECK(select_titles(t, "01006F8002326000", Sort::Name) == std::vector<size_t>({3}));
    CHECK(select_titles(t, "zzz", Sort::Name).empty());
}

// By what is known of them: their genre, publisher, players, language,
// demo, and what the console has; sorted by publisher, the date known.
void test_filter()
{
    std::vector<Title> t(4);
    const char* const NAMES[] = { "Alpha", "Bravo", "Charlie", "Delta" };
    for (size_t i = 0; i < t.size(); i++) {
        t[i].name = NAMES[i];
        t[i].id = 0x0100000000010000 + 0x2000 * i;
    }
    std::map<uint64_t, Facts> known;
    known[t[0].id].publisher = "Zeta Games";
    known[t[0].id].categories = { "Puzzle" };
    known[t[0].id].players = 1;
    known[t[0].id].languages = { "en", "fr" };
    known[t[0].id].release_date = 20240101;
    known[t[1].id].publisher = "Acme";
    known[t[1].id].categories = { "Racing", "Action" };
    known[t[1].id].players = 4;
    known[t[1].id].languages = { "en" };
    known[t[2].id].publisher = "Acme";
    known[t[2].id].categories = { "Action" };
    known[t[2].id].demo = true;
    known[t[2].id].players = 2;
    Selection sel;
    sel.facts = [&](uint64_t id) {
        const auto it = known.find(id);
        return it == known.end() ? Facts() : it->second;
    };
    auto pick = [&](Sort sort = Sort::Name) { return select_titles(t, "", sort, "", sel); };

    CHECK(pick() == std::vector<size_t>({ 0, 1, 2, 3 }) && sel.filter.active() == 0);
    // Delta's facts are not known: a filter on them leaves it out.
    sel.filter.genre = "Action";
    CHECK(pick() == std::vector<size_t>({ 1, 2 }) && sel.filter.active() == 1);
    sel.filter.hide_demos = true;
    CHECK(pick() == std::vector<size_t>({ 1 }) && sel.filter.active() == 2);
    sel.filter = Filter();
    sel.filter.publisher = "Acme";
    CHECK(pick() == std::vector<size_t>({ 1, 2 }));
    sel.filter = Filter();
    sel.filter.players = 1;
    CHECK(pick() == std::vector<size_t>({ 0 }));
    sel.filter.players = 2;
    CHECK(pick() == std::vector<size_t>({ 1, 2 }));
    sel.filter = Filter();
    sel.filter.language = "fr";
    CHECK(pick() == std::vector<size_t>({ 0 }));
    // A series and a studio count as set; with no Atlas trait known (no `traits` here) no game has them.
    sel.filter = Filter();
    sel.filter.series = "A saga";
    sel.filter.studio = "A studio";
    CHECK(pick().empty() && sel.filter.active() == 2);

    // A series and a studio: by Atlas' traits, a game it does not know is left out.
    {
        Selection atlas;
        atlas.traits = [&](uint64_t id, const Filter& asked) {
            const bool saga = id == t[0].id || id == t[2].id;
            return (asked.series.empty() || (asked.series == "A saga" && saga)) &&
                   (asked.studio.empty() || (asked.studio == "A studio" && id == t[0].id)) &&
                   (asked.mode.empty() || (asked.mode == "Q1" && id == t[2].id)) &&
                   (asked.theme.empty() || (asked.theme == "Fantasy" && id == t[1].id));
        };
        atlas.filter.series = "A saga";
        CHECK(select_titles(t, "", Sort::Name, "", atlas) == std::vector<size_t>({ 0, 2 }) && atlas.filter.active() == 1);
        atlas.filter.studio = "A studio";
        CHECK(select_titles(t, "", Sort::Name, "", atlas) == std::vector<size_t>({ 0 }) && atlas.filter.active() == 2);
        atlas.filter.series = "";
        CHECK(select_titles(t, "", Sort::Name, "", atlas) == std::vector<size_t>({ 0 }));
        // A mode: by Atlas' traits too, and it counts as set.
        atlas.filter.studio = "";
        atlas.filter.mode = "Q1";
        CHECK(select_titles(t, "", Sort::Name, "", atlas) == std::vector<size_t>({ 2 }) && atlas.filter.active() == 1);
        // A theme: the same, and it counts as set.
        atlas.filter.mode = "";
        atlas.filter.studio = "";
        atlas.filter.theme = "Fantasy";
        CHECK(select_titles(t, "", Sort::Name, "", atlas) == std::vector<size_t>({ 1 }) && atlas.filter.active() == 1);
        atlas.filter.theme = "";
        atlas.filter.studio = "A studio";
        atlas.traits = nullptr;   // no trait known: a game asked for by one is left out
        CHECK(select_titles(t, "", Sort::Name, "", atlas).empty());
        // The Best... sorts: the best score first, the games with none last, by name after that.
        Selection scored;
        scored.score = [&](uint64_t id, Sort sort) {
            const int base = id == t[3].id ? 90 : id == t[1].id ? 40 : 0;
            return sort == Sort::BestKnown ? base : sort == Sort::BestReviewed ? 100 - base : 0;
        };
        CHECK(select_titles(t, "", Sort::BestKnown, "", scored) == std::vector<size_t>({ 3, 1, 0, 2 }));
        CHECK(select_titles(t, "", Sort::BestReviewed, "", scored) == std::vector<size_t>({ 0, 2, 1, 3 }));
        CHECK(select_titles(t, "", Sort::BestRated, "", scored) == std::vector<size_t>({ 0, 1, 2, 3 }));   // all 0: by name
        CHECK(select_titles(t, "", Sort::BestKnown) == std::vector<size_t>({ 0, 1, 2, 3 }));              // no scores known: by name
    }

    // By publisher, those with none last; by date, the facts' when the
    // catalogue has none.
    sel.filter = Filter();
    CHECK(pick(Sort::Publisher) == std::vector<size_t>({ 1, 2, 0, 3 }));
    known[t[1].id].release_date = 20250101;
    CHECK(pick(Sort::Newest) == std::vector<size_t>({ 1, 0, 2, 3 }));

    // What the console has: applied when the list says.
    sel.filter.state = Filter::State::Installed;
    CHECK(pick().size() == 4);   // no state known: not applied
    sel.state = [](const Title& x) {
        TitleState st;
        st.base = x.name == "Bravo" || x.name == "Delta";
        st.update_available = x.name == "Delta";
        st.dlcs_missing = x.name == "Bravo" ? 2 : 0;
        return st;
    };
    CHECK(pick() == std::vector<size_t>({ 1, 3 }));
    sel.filter.state = Filter::State::Missing;
    CHECK(pick() == std::vector<size_t>({ 0, 2 }));
    sel.filter.state = Filter::State::ToUpdate;
    CHECK(pick() == std::vector<size_t>({ 3 }));
    sel.filter.state = Filter::State::DlcsMissing;
    CHECK(pick() == std::vector<size_t>({ 1 }));
}
}   // namespace

void test_state()
{
    Catalog c;
    c.items.push_back(item("Aster", 0x0100000000010000, 0, 1000));
    c.items.push_back(item("Aster Update", 0x0100000000010800, 131072, 10));
    c.items.push_back(item("Aster DLC A", 0x0100000000011001, 0, 5));
    c.items.push_back(item("Aster DLC B", 0x0100000000011002, 0, 5));
    const std::vector<Title> titles = group_titles(c);
    if (!CHECK(titles.size() == 1)) return;
    const Title& t = titles[0];

    std::map<uint64_t, uint32_t> installed;
    TitleState                   st = state_of(t, c, installed);
    CHECK(!st.base && !st.update_available && st.dlcs_missing == 0);

    installed[0x0100000000010000] = 0;
    st = state_of(t, c, installed);
    CHECK(st.base && st.version == 0 && st.update_available && st.dlcs_missing == 2);

    installed[0x0100000000010800] = 65536;
    installed[0x0100000000011002] = 0;
    st = state_of(t, c, installed);
    CHECK(st.version == 65536 && st.update_available && st.dlcs_missing == 1);
    CHECK(!is_installed(c.items[1], installed));
    CHECK(is_installed(c.items[3], installed));

    // A game rebuilt outside Nintendo's tools has its update inside it: none offered.
    set_rebuilt({0x0100000000010000});
    st = state_of(t, c, installed);
    CHECK(st.rebuilt && !st.update_available && st.dlcs_missing == 1);
    set_rebuilt({});
    st = state_of(t, c, installed);
    CHECK(!st.rebuilt && st.update_available);

    // A game the console no longer has leaves the list; none when what is
    // installed is unknown (empty), nor one installed since it was read.
    std::set<uint64_t> list = { 0x0100000000010000, 0x0100000000020000, 0x0100000000030000 };
    CHECK(!prune_rebuilt(list, {}, {}) && list.size() == 3);
    CHECK(prune_rebuilt(list, installed, { 0x0100000000030000 }) && list == (std::set<uint64_t>{ 0x0100000000010000, 0x0100000000030000 }));
    CHECK(!prune_rebuilt(list, installed, { 0x0100000000030000 }));

    installed[0x0100000000010800] = 196608;   // newer than the server's
    st = state_of(t, c, installed);
    CHECK(st.version == 196608 && !st.update_available);
    CHECK(is_installed(c.items[1], installed));

    Title unknown;   // no title id: nothing known of it
    CHECK(!state_of(unknown, c, installed).base);
}

int main()
{
    test_group();
    test_two_bases();
    test_editions();
    test_keep_runnable();
    test_names();
    test_select();
    test_filter();
    test_state();
    return CHECK_DONE("library titles: items by game, names, search, sections, orders and what is installed passed");
}
