// source/lantern_app/catalog_map.cpp: Lantern apps and sections as the neutral
// catalogue: kinds, versions, addresses made absolute and https only, an app
// with a bad title id left out, sections over the items by app id.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "lantern_app/catalog_map.hpp"

using namespace lantern_app;

namespace
{
lantern::App app(const char* id, const char* title, const char* type, uint64_t version, const char* file)
{
    lantern::App a;
    a.id = id;
    a.app_id = title;
    a.type = type;
    a.version_code = version;
    a.name = "Tide Runner";
    a.size = 1234;
    a.file = file;
    return a;
}
}   // namespace

int main()
{
    library::Catalog catalog;
    AppIndex index;
    lantern::App named = app("a2", "0100ABCD00010800", "update", 65536, "https://cdn.example.org/a2.nsp");
    named.version_name = "1.0.3";
    named.installed_size = 5000;
    lantern::App first = app("a1", "0100ABCD00010000", "base", 0, "/files/a1.nsp");
    first.chunks.emplace();
    first.chunks->url = "/chunks/a1";
    first.chunks->size = 90'000;
    first.chunks->sha256.fill(0xAB);
    const std::vector<lantern::App> apps = {
        first,
        named,
        app("a3", "0100ABCD00011001", "dlc", 0, "/files/a3.nsp"),
        app("a4", "not-a-title-id", "base", 0, "/files/a4.nsp"),
        app("a5", "0100ABCD00020000", "base", 0, "http://shelf.example.org/a5.nsp"),
        app("a6", "0100ABCD00030000", "weird", 0, "/files/a6.nsp"),
    };
    add_apps(catalog, index, apps, "https://shelf.example.org");

    CHECK(catalog.items.size() == 4 && catalog.skipped == 2);
    CHECK(catalog.items[0].url == "https://shelf.example.org/files/a1.nsp");
    CHECK(catalog.items[0].title_id == 0x0100ABCD00010000ULL && catalog.items[0].kind == library::Kind::Base);
    CHECK(catalog.items[1].url == "https://cdn.example.org/a2.nsp" && catalog.items[1].version == 65536
          && catalog.items[1].has_version && catalog.items[1].kind == library::Kind::Update);
    CHECK(catalog.items[1].version_name == "1.0.3" && catalog.items[1].installed_size == 5000);
    CHECK(catalog.items[0].version_name.empty() && catalog.items[0].installed_size == 0);
    CHECK(catalog.items[2].kind == library::Kind::Dlc);
    std::string ab;
    while (ab.size() < 64) ab += "ab";
    CHECK((catalog.items[0].chunks == library::ChunkList{ "https://shelf.example.org/chunks/a1", 90'000, ab }));
    CHECK(!catalog.items[1].chunks);
    CHECK(catalog.items[3].kind == library::Kind::Base);   // an unknown type: told by its title id
    CHECK(index.at("a2") == 1 && !index.contains("a4"));
    CHECK(catalog.items[0].format.empty() && !catalog.items[0].placed());   // a server that says no format

    // A `nup` is placed, never installed; where the same game (id, version, type) is also offered as an
    // installable package, the `nup` is not listed (SPEC.md Annex B.15).
    {
        library::Catalog c2;
        AppIndex         i2;
        lantern::App     nsp = app("n1", "0100ABCD00040000", "base", 0, "/files/n1.nsp");
        nsp.format = "nsp";
        lantern::App twin = app("n2", "0100ABCD00040000", "base", 0, "/files/n2.nup");
        twin.format = "nup";
        lantern::App alone = app("n3", "0100ABCD00050000", "base", 0, "/files/n3.nup");
        alone.format = "nup";
        lantern::App newer = app("n4", "0100ABCD00040000", "base", 65536, "/files/n4.nup");   // another version: not a twin
        newer.format = "nup";
        const std::vector<lantern::App> two = { nsp, twin, alone, newer };
        add_apps(c2, i2, two, "https://shelf.example.org");
        CHECK(c2.items.size() == 3 && i2.at("n2") == i2.at("n1"));   // a section that names the nup finds the package
        CHECK(c2.items[0].format == "nsp" && !c2.items[0].placed());
        CHECK(c2.items[1].format == "nup" && c2.items[1].placed() && i2.at("n3") == 1);
        CHECK(c2.items[2].placed() && c2.items[2].version == 65536);
    }

    // The system a package asks for: a floor warns, what the package states refuses, anything unread says nothing.
    {
        const auto asking = [](const char* version, bool exact) {
            lantern::App a = app("m1", "0100ABCD00060000", "base", 0, "/files/m1.nsp");
            lantern::AppMinSystem want;
            want.version = version;
            want.exact = exact;
            a.min_system = want;
            library::Catalog c;
            AppIndex i;
            add_apps(c, i, std::span<const lantern::App>(&a, 1), "https://shelf.example.org");
            return c.items.at(0);
        };
        CHECK(asking("18.1.0", true).min_system == "18.1.0" && asking("18.1.0", true).min_system_exact);
        CHECK(system_fit(asking("18.1.0", false), "17.0.2") == SystemFit::Warn);
        CHECK(system_fit(asking("18.1.0", true), "17.0.2") == SystemFit::Refuse);
        CHECK(system_fit(asking("18.1.0", true), "18.1.0") == SystemFit::Ok);
        CHECK(system_fit(asking("9.0.0", true), "18.1.0") == SystemFit::Ok);      // numbers, not text
        for (const char* bad : { "", "latest", "18.x", "18..1", "1.2.3.4.5" })
            CHECK(system_fit(asking(bad, true), "1.0.0") == SystemFit::Ok);
        CHECK(system_fit(asking("18.1.0", true), "?") == SystemFit::Ok);          // this console's is not known
        CHECK(system_fit(asking("18.1.0", true), "") == SystemFit::Ok);
        CHECK(system_fit(catalog.items[0], "1.0.0") == SystemFit::Ok);            // the server said nothing
    }

    lantern::Section s;
    s.id = "new";
    s.title = "New games";
    s.apps = { "a2", "a1", "missing" };
    add_sections(catalog, index, std::span<const lantern::Section>(&s, 1));
    CHECK(catalog.sections.size() == 1 && catalog.sections[0].items == std::vector<size_t>({ 1, 0 }));
    CHECK(catalog.sections[0].kind.empty() && catalog.sections[0].calculated.empty());
    // A ranking keeps its word and its day; one of a later version is a shelf with its title.
    lantern::Section ranked;
    ranked.id = "r1";
    ranked.title = "Les plus joués";
    ranked.kind = "most-played";
    ranked.calculated = "2026-12-21";
    ranked.apps = { "a1", "a2" };
    lantern::Section later = ranked;
    later.id = "r2";
    later.kind = "most-finished";
    const std::vector<lantern::Section> two = { ranked, later };
    add_sections(catalog, index, two);
    CHECK(catalog.sections.size() == 3 && catalog.sections[1].kind == "most-played" && catalog.sections[1].calculated == "2026-12-21");
    CHECK(catalog.sections[1].items == std::vector<size_t>({ 0, 1 }));
    CHECK(catalog.sections[2].kind.empty() && catalog.sections[2].title == "Les plus joués");

    // A server's sheets: the facts, and the icon on the items of the game.
    lantern::Title t;
    t.title_id = "0100abcd00010000";
    t.name = "Tide Runner";
    t.publisher = "Example Games";
    t.release = "2024-03-08";
    t.genres.emplace_back("Adventure");
    t.languages.emplace_back("fr");
    lantern::TitlePlayers pl;
    pl.max = 4;
    t.players = pl;
    lantern::Image icon;
    icon.url = "/icons/runner.jpg";
    t.icon = icon;
    lantern::Image banner;
    banner.url = "/banners/runner.jpg";
    t.banner = banner;
    t.summary = "A sailing\nadventure.";
    lantern::Rating pegi;
    pegi.system = "PEGI";
    pegi.rating = "7";
    t.ratings.push_back(pegi);
    lantern::Title bad;
    bad.title_id = "nope";
    lantern::Title plain;   // an icon on http:// is not kept
    plain.title_id = "0100ABCD00020000";
    lantern::Image insecure;
    insecure.url = "http://shelf.example.org/i.jpg";
    plain.icon = insecure;
    const std::vector<lantern::Title> sheets = { t, bad, plain };
    std::vector<ServerTitle> out;
    add_titles(catalog, out, sheets, "https://shelf.example.org");
    CHECK(out.size() == 2 && out[0].base == 0x0100ABCD00010000ULL);
    CHECK(out[0].facts.name == "Tide Runner" && out[0].facts.publisher == "Example Games" && out[0].facts.release_date == 20240308);
    CHECK(out[0].facts.categories == std::vector<std::string>({ "Adventure" }) && out[0].facts.players == 4);
    // The game's base, update and add-on items all carry the icon.
    CHECK(catalog.items[0].icon_url == "https://shelf.example.org/icons/runner.jpg" && catalog.items[1].icon_url == catalog.items[0].icon_url);
    CHECK(catalog.items[3].icon_url.empty());
    // Its banner and short text once for the game (control characters made spaces), its age rating among the facts.
    const auto sheet = catalog.sheets.find(0x0100ABCD00010000ULL);
    CHECK(sheet != catalog.sheets.end() && sheet->second.banner_url == "https://shelf.example.org/banners/runner.jpg");
    CHECK(sheet->second.summary == "A sailing adventure.");
    CHECK(out[0].facts.rating == std::vector<std::string>({ "PEGI 7" }));
    CHECK(catalog.sheets.at(0x0100ABCD00020000ULL).banner_url.empty());

    // The fuller sheet (§ 7.1): bounded, every address https:// or dropped, a later rater left out.
    {
        lantern::Title full;
        full.title_id = "0100ABCD00030000";
        full.summary = "A short text.";
        full.description = "Line one.\nLine two.";
        lantern::Image shot, clear;
        shot.url = "/shots/1.jpg";
        clear.url = "http://shelf.example.org/shots/2.jpg";
        full.screenshots = { shot, clear };
        lantern::TitleScore critics, other, high;
        critics.source = "OpenCritic";
        critics.by = "critics";
        critics.score = 81;
        other.source = "Someone";
        other.by = "robots";
        other.score = 50;
        high.source = "IGDB";
        high.by = "players";
        high.score = 101;
        full.scores = { critics, other, high };
        lantern::TitlePopularity pop;
        pop.score = 40;
        pop.trend = 25;
        full.popularity = pop;
        full.similar = { "0100ABCD00040000", "nope" };
        lantern::TitleAlsoOn there;
        there.store = "steam";
        there.url = "http://store.example.org/app/1";
        full.also_on = { there };
        lantern::TitleCredit by, empty;
        by.about = "summary";
        by.source = "Wikipedia";
        by.url = "https://wiki.example.org/wiki/Tide";
        by.license = "CC-BY-SA-4.0";
        full.credits = { by, empty };
        const library::Sheet got = sheet_of(full, "https://shelf.example.org");
        CHECK(got.summary == "A short text." && got.description == "Line one.\nLine two.");
        CHECK(got.screenshots == std::vector<std::string>({ "https://shelf.example.org/shots/1.jpg" }));
        CHECK(got.scores.size() == 1 && got.scores[0].source == "OpenCritic" && !got.scores[0].players && got.scores[0].score == 81 && !got.scores[0].count);
        CHECK(got.popularity && got.popularity->score == 40 && got.popularity->trend == 25);
        CHECK(got.similar == std::vector<uint64_t>({ 0x0100ABCD00040000ULL }));
        CHECK(got.also_on.size() == 1 && got.also_on[0].name == "steam" && got.also_on[0].url.empty());
        CHECK(got.credits.size() == 1 && got.credit("summary") && !got.credit("description"));
        CHECK(library::credit_words(got.credits[0]) == "Wikipedia \u00B7 CC BY-SA 4.0 \u00B7 wiki.example.org/wiki/Tide");
        CHECK(library::license_words("MIT") == "MIT");

        // Two servers' sheets: each field the first one's that gives it, with that field's credit only.
        library::Sheet both;
        both.summary = "Another's words.";
        library::merge_sheet(both, got);
        CHECK(both.summary == "Another's words." && !both.credit("summary"));
        CHECK(both.description == got.description && both.scores == got.scores && both.popularity == got.popularity);
        library::Sheet none;
        library::merge_sheet(none, got);
        CHECK(none == got && library::Sheet{}.empty() && !got.empty());
    }

    // The requests a server lists, as lantern-bridge writes them: how each stands, and the words of a refusal
    // whole, their lines kept.
    {
        const auto listed = lantern::read_title_requests(R"({"schema":1,"requests":[
          {"id":"r_1","platform":"switch","title_id":"0100ABCD00F00000","name":"Lighthouse Letters","status":"open",
           "created":"2026-12-22T11:59:13Z","updated":"2026-12-22T11:59:13Z"},
          {"id":"r_2","platform":"switch","title_id":"0100ABCD00F10000","name":"Harbor Lanterns","status":"done","created":"2026-12-22T11:59:13Z"},
          {"id":"r_3","platform":"switch","title_id":"0100ABCD00F20000","name":"Quiet Orbit","status":"declined",
           "created":"2026-12-22T11:59:13Z","reason":"Not for now.\r\nAsk me again after the holidays."},
          {"id":"r_4","platform":"vita","title_id":"PCSE00001","status":"postponed","created":"2026-12-22T11:59:13Z"}]})");
        CHECK(listed && *listed && (*listed)->requests.size() == 4);
        std::vector<library::TitleRequest> r;
        for (const lantern::TitleRequest& one : (*listed)->requests) r.push_back(title_request(one));
        CHECK(library::request_state(r[0].status) == library::RequestState::Open && r[0].reason.empty());
        CHECK(r[0].title_id == 0x0100ABCD00F00000ULL && r[0].title_name == "Lighthouse Letters" && r[0].created == 1797940753);
        CHECK(library::request_state(r[1].status) == library::RequestState::Done);
        CHECK(library::request_state(r[2].status) == library::RequestState::Declined);
        CHECK(r[2].reason == "Not for now.\nAsk me again after the holidays.");
        // A status from a newer version stays the server's word; another console's title id is no game here.
        CHECK(library::request_state(r[3].status) == library::RequestState::Other && r[3].status == "postponed" && r[3].title_id == 0);
        // The longest reason the protocol allows is not cut.
        lantern::TitleRequest longest;
        longest.reason = std::string(library::MAX_REASON, 'x');
        CHECK(title_request(longest).reason.size() == library::MAX_REASON);
    }

    // Where nothing installs, a Switch package with no `requires` is placed for a launcher (L-A.1-7).
    {
        lantern::App a;
        a.title_id = a.app_id = "0100ABCD00020000";
        a.type = "base";
        a.format = "nsz";
        a.file = "/files/a.nsz";
        lantern::App nup = a;
        nup.format = "nup";
        nup.file = "/files/a.nup";
        const std::vector<lantern::App> both{ a, nup };
        const auto mapped = [&](bool installs) {
            library::set_console_installs(installs);
            library::Catalog made;
            lantern_app::AppIndex ids;
            lantern_app::add_apps(made, ids, both, "https://shelf.example.org");
            return made;
        };
        const library::Catalog on1 = mapped(true);
        CHECK(on1.items.size() == 1 && !on1.items[0].placed());
        const library::Catalog on2 = mapped(false);
        CHECK(on2.items.size() == 1 && on2.items[0].format == "nsz" && on2.items[0].placed() && !on2.items[0].switch2_only());
        a.requires_.emplace_back("something");
        const std::vector<lantern::App> held{ a, nup };
        library::Catalog made;
        lantern_app::AppIndex ids;
        lantern_app::add_apps(made, ids, held, "https://shelf.example.org");
        CHECK(made.items.size() == 2 && !made.items[0].placed() && made.items[1].placed());
        library::set_console_installs(true);
    }

    return CHECK_DONE("lantern catalogue: kinds, absolute https addresses, sections by app id passed");
}
