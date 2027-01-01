// source/homebrew/open_source.cpp: a source of homebrew in Bivouac's open format,
// from what a source may well say to what it should not.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "homebrew/open_source.hpp"

using namespace open_source;

namespace
{
const std::string SHA(64, 'a');
const std::string AT = "https://homebrew.example.org/api/source.json";

std::string file_with(const std::string& name, const std::string& install)
{
    return R"({"console":"switch","version":"1.2.0","name":")" + name + R"(","url":"https://example.org/f","size":10,"sha256":")" + SHA + R"(","install":)" + install + "}";
}

Install install_of(const std::string& name, const std::string& install)
{
    std::string why;
    const auto  sheet = read_sheet(R"({"schema":1,"id":"a","name":"A","files":[)" + file_with(name, install) + "]}", "a", &why);
    return sheet && !sheet->files.empty() ? sheet->files[0].install : Install{};
}

void test_source()
{
    std::string why;
    const auto  s = read_source(R"({"schema":1,"id":"org.example.homebrew","name":"Example source","about":"Two","home":"https://homebrew.example.org/",
        "lists":[{"console":"switch","file":"apps-switch.json","count":2,"sha256":")" + SHA + R"("},{"console":"ps9","file":"x.json","later":1},{"file":"no-console.json"},7],
        "sheets":"app/{id}.json","languages":["fr","es-419","../up"],"texts":"text/{language}/{file}","pictures":"../pictures/","later":{"a":1}})", &why);
    CHECK(s);
    if (!s) return;
    CHECK(s->lists.size() == 2 && s->list_of("switch") && s->list_of("switch")->sha256 == SHA && !s->list_of("switch2"));
    CHECK(s->languages.size() == 2);
    CHECK(address(AT, sheet_path(*s, "paper-lamp")) == "https://homebrew.example.org/api/app/paper-lamp.json");
    CHECK(address(AT, text_path(*s, "fr", "app/paper-lamp.json")) == "https://homebrew.example.org/api/text/fr/app/paper-lamp.json");
    CHECK(text_path(*s, "", "x").empty());
    // No file of a console's texts: a file for each homebrew, as above
    CHECK(s->sheet_texts.empty() && sheet_texts_path(*s, "fr", "switch").empty());
    const std::string head = R"({"schema":1,"id":"org.example.homebrew","name":"Example source","sheets":"app/{id}.json","languages":["fr"],"texts":"text/{language}/{file}",)";
    const auto        whole = read_source(head + R"("sheet_texts":"text/{language}/sheets-{console}.json"})", &why);
    CHECK(whole && address(AT, sheet_texts_path(*whole, "fr", "switch")) == "https://homebrew.example.org/api/text/fr/sheets-switch.json");
    CHECK(whole && sheet_texts_path(*whole, "", "switch").empty() && sheet_texts_path(*whole, "fr", "").empty());   // English, or no console
    // One file for every console, every language, or not a path: as if not announced
    for (const char* odd : { R"("text/{language}/sheets.json")", R"("text/sheets-{console}.json")", "7", R"({"a":1})" }) {
        const auto other = read_source(head + R"("sheet_texts":)" + odd + "}", &why);
        CHECK(other && other->sheet_texts.empty() && sheet_texts_path(*other, "fr", "switch").empty());
    }
    CHECK(picture(*s, AT, "a/icon.webp") == "https://homebrew.example.org/pictures/a/icon.webp");
    CHECK(picture(*s, AT, "").empty());
    CHECK(language_for(*s, "fr-CA") == "fr" && language_for(*s, "es-ES") == "es-419" && language_for(*s, "en-US").empty() && language_for(*s, "ja").empty());

    CHECK(!read_source("", &why) && !read_source("[]", &why) && !read_source("{}", &why));
    CHECK(!read_source(R"({"schema":2,"id":"a","name":"A","sheets":"{id}"})", &why) && why.contains("newer"));
    CHECK(!read_source(R"({"schema":1,"id":"a","name":"A"})", &why));
    // Only https, there too
    const auto away = read_source(R"({"schema":1,"id":"a","name":"A","sheets":"{id}","moved":"http://example.org/source.json"})", &why);
    CHECK(away && away->moved.empty());
}

void test_list()
{
    std::string why;
    auto        rows = read_list(R"({"schema":1,"console":"switch","apps":[
        {"id":"tide-clock","rev":"d1","name":"Tide Clock","summary":"Tides","category":"overlays","risk":"brick","level":"trail","grade":2,"deep":["system","start"],"version":"0.4","size":98304,"sha256":")" + SHA + R"(","installs":true,"firmware":{"min":"18.0.0"}},
        {"id":"paper-lamp","name":"Paper Lamp","category":"overlays","risk":"flood","level":"everest","grade":9,"deep":[],"upkeep":"asleep","status":"later","new-field":[1]},
        {"id":"paper-lamp","name":"Twice"},{"id":"../up","name":"Up"},{"id":"no-name"},{"id":"pulka","name":"Pulka"},12]})", "switch", &why);
    CHECK(rows && rows->size() == 2);
    if (!rows || rows->size() != 2) return;
    const Row &tide = (*rows)[0], &lamp = (*rows)[1];
    CHECK(tide.deep && tide.grade == 2 && tide.size == 98304 && tide.sha256 == SHA && tide.installs && tide.firmware_min == "18.0.0");
    // A word not known is said as other, or not said, never as one of ours
    CHECK(!lamp.deep && lamp.grade == 0 && lamp.upkeep == Upkeep::Unknown && lamp.status == Status::Unsaid && !lamp.installs);
    translate(*rows, read_texts(R"({"schema":1,"summaries":{"tide-clock":"Marées","gone":"x"}})"));
    CHECK((*rows)[0].summary == "Marées");
    CHECK(read_texts(R"({"schema":2,"summaries":{"tide-clock":"Marées"}})").empty());
    // A console's texts in one file: thousands, all of them read
    std::string whole = R"({"schema":1,"texts":{)";
    for (int k = 0; k < 9000; k++) whole += (k ? "," : "") + ("\"Text " + std::to_string(k) + "\":\"Texte " + std::to_string(k) + "\"");
    const Texts all = read_texts(whole + "}}");
    CHECK(all.size() == 9000 && all.at("Text 8999") == "Texte 8999");
    CHECK(!read_list(R"({"schema":1,"console":"ps5","apps":[]})", "switch", &why));
    CHECK(!read_list(R"({"schema":3,"console":"switch","apps":[]})", "switch", &why));
}

void test_sheet()
{
    std::string why;
    auto        s = read_sheet(R"({"schema":1,"id":"tide-clock","name":"Tide Clock","summary":"Tides","know":"Opens over a game","features":["Tides"],
        "controls":[{"press":"L + R","does":"Open"}],"quality":{"level":"ridge","new":1},"touches":{"listens":{"how":"open","where":"a.c#L1"}},"upkeep":{"state":"archived"},
        "owner":{"login":"harbour"},"repository":{"name":"harbour/tide-clock","url":"https://example.org/harbour/tide-clock"},
        "pictures":{"icon":{"file":"t/icon.webp"},"shots":[{"file":"t/1.webp","small":"t/1s.webp"},{"file":"t/2.webp"}]},
        "risks":[{"kind":"crash","what":"May freeze","read":true},{"kind":"new-kind","what":"Something"},{"kind":"brick","what":"Writes the console's memory","protect":"Make a NAND backup"}],
        "links":{"needs":[{"id":"menu"},{"any":[{"id":"loader"},{"name":"Other loader","url":"https://example.org/l"}]},{"any":[]}],
                 "similar":[{"id":"lamp","how":"category"}],"replacements":[{"id":"moon-clock"}],"later":[{"id":"x"}]},
        "files":[)" + file_with("tide.nro", R"({"how":"file","to":"switch/tide.nro"})") + R"(,{"console":"switch2","version":"1","url":"https://example.org/x","size":4}]})", "tide-clock", &why);
    CHECK(s);
    if (!s) return;
    CHECK(s->risks && s->risks->size() == 3 && s->risks->front().kind == Risk::Brick && (*s->risks)[1].read && !s->risks->front().read && s->risks->front().protect == "Make a NAND backup" && s->risks->back().kind == Risk::Other);
    CHECK(s->grade == 4 && s->open_door && s->upkeep == Upkeep::Archived && s->author == "harbour");
    CHECK(s->needed.size() == 2 && s->needed[0].any.size() == 1 && s->needed[1].any.size() == 2 && s->needed[1].any[1].id.empty());
    CHECK(s->similar.size() == 1 && s->replacements.size() == 1 && s->shots.size() == 2 && s->shots[1].small == "t/2.webp");
    CHECK(s->file_of("switch") && s->file_of("switch")->installs());
    // Without its fingerprint, the file is not taken
    CHECK(s->file_of("switch2") && !s->file_of("switch2")->installs() && s->file_of("switch2")->url.empty());
    translate(*s, read_texts(R"({"schema":1,"texts":{"May freeze":"Peut figer","Tides":"Marées"}})"));
    CHECK((*s->risks)[1].what == "Peut figer" && s->features[0] == "Marées" && s->summary == "Marées");

    CHECK(!read_sheet(R"({"schema":1,"id":"other","name":"A"})", "tide-clock", &why));
    CHECK(!read_sheet(R"({"schema":9,"id":"tide-clock","name":"A"})", "tide-clock", &why));
    // Nobody looked, and somebody who found nothing
    const auto unread = read_sheet(R"({"schema":1,"id":"a","name":"A"})", "a", &why), clean = read_sheet(R"({"schema":1,"id":"a","name":"A","risks":[]})", "a", &why);
    CHECK(unread && !unread->risks && !unread->deep && !unread->holds() && !unread->open_door && clean && clean->risks && clean->risks->empty() && !clean->holds());
}

// What asks for care and the grade, from a source that works them out and from one that does not.
void test_care()
{
    std::string why;
    const auto  sheet = [&why](const std::string& more) { return read_sheet(R"({"schema":1,"id":"a","name":"A",)" + more + "}", "a", &why).value_or(Sheet{}); };
    const std::string brick = R"("risks":[{"kind":"brick","what":"Writes the console's memory"}])";
    // Its author's word asks nothing more of a homebrew whose doings are known...
    CHECK(!sheet(brick + R"(,"deep":[])").holds() && !sheet(brick + R"(,"deep":["system"])").holds());
    // ...and saying nothing spares no other one
    for (const char* deep : { "start", "firmware", "hardware" }) CHECK(sheet(std::string(R"("risks":[],"deep":[")") + deep + "\"]").holds());
    // A source of before: the documented brick, or the unlock, is all there is
    CHECK(sheet(brick).holds() && !sheet(R"("risks":[{"kind":"crash","what":"May freeze"}])").holds() && sheet(R"("unlocks":true)").holds());
    // The gravest first, a sign of a later source kept as one, once
    const Sheet many = sheet(R"("deep":["later","system",4,"start","system"])");
    CHECK((many.deep == std::vector<Deep>{ Deep::Start, Deep::System, Deep::Other }));
    CHECK(sheet(R"("quality":{"level":"summit"})").grade == 5 && sheet(R"("quality":{"level":"trail"})").grade == 3 && sheet(R"("quality":{"level":"valley"})").grade == 0);
    CHECK(sheet(R"("quality":{"level":"valley","grade":1})").grade == 1 && sheet(R"("quality":{"level":"valley","grade":0})").grade == 0 && sheet(R"("quality":{"grade":"5"})").grade == 0);
}

void test_install()
{
    CHECK(install_of("a.nro", R"({"how":"file","to":"switch/a.nro"})").how == Install::How::File);
    CHECK(install_of("a.nro", R"({"how":"file","to":"../a.nro"})").how == Install::How::None);
    CHECK(install_of("a.nro", R"({"how":"file","to":"/switch/a.nro"})").how == Install::How::None);
    CHECK(install_of("a.nro", R"({"how":"run","to":"switch/a.nro"})").how == Install::How::None);
    CHECK(install_of("a.7z", R"({"how":"archive","from":"","take":["switch/"]})").how == Install::How::None);
    CHECK(install_of("a.zip", R"({"how":"archive","from":"","take":["../"]})").how == Install::How::None);

    std::string                    why;
    const std::vector<std::string> names = { "Release/switch/tide/tide.nro", "Release/config/tide/set.ini", "Release/README.md", "switch/other.nro" };
    const Install                  inner = install_of("a.zip", R"({"how":"archive","from":"Release","take":["config/","switch"]})");
    auto                           at = places(inner, names, &why);
    CHECK(at.size() == 2 && at["Release/switch/tide/tide.nro"] == "/switch/tide/tide.nro" && at["Release/config/tide/set.ini"] == "/config/tide/set.ini");
    at = places(install_of("a.zip", R"({"how":"archive","from":"Release/switch/tide/","to":"switch/tide"})"), names, &why);
    CHECK(at.size() == 1 && at.begin()->second == "/switch/tide/tide.nro");
    // All of it, and a file would land at the root
    CHECK(places(install_of("a.zip", R"({"how":"archive","from":"Release"})"), names, &why).empty() && why.contains("README"));
    CHECK(places(install_of("a.zip", R"({"how":"archive","from":"Nowhere"})"), names, &why).empty());
    CHECK(places(install_of("a.zip", R"({"how":"archive","from":""})"), { "switch/A.nro", "switch/a.nro" }, &why).empty() && why.contains("two"));

    for (const char* path : { "/switch/a.nro", "/switch/.overlays/a.ovl", "/config/tide/set.ini", "/atmosphere/contents/010000000000ABCD/exefs.nsp", "/atmosphere/exefs_patches/lamp/x.ips", "/themes/a.nxtheme" })
        CHECK(may_place(path));
    for (const char* path : { "/hbmenu.nro", "/boot.dat", "/Nintendo/Contents/x", "/atmosphere/package3", "/Atmosphere/reboot_payload.bin", "/atmosphere/config/exosphere.ini", "/atmosphere/kip_patches/x/y.ips",
                              "/atmosphere/exefs_patches/es_patches/x.ips", "/bootloader/update.bin", "/emuMMC/emummc.ini", "/config/Boreale/pulka/settings.json", "/config/boreale/lantern.json", "/switch/boreale/Pulka.nro", "/switch/../boot.dat", "switch/a.nro", "/switch/a?.nro" })
        CHECK(!may_place(path));
    CHECK(!asks("/switch/a.nro") && !asks("/config/a/b") && asks("/atmosphere/contents/1/x"));
    CHECK(wants_restart("/atmosphere/contents/1/x") && !wants_restart("/switch/a.nro"));
}

void test_beside()
{
    const auto row = [](const char* id, int grade, bool deep, Upkeep upkeep = Upkeep::Active) {
        Row r;
        r.id = r.name = id;
        r.grade = grade;
        r.deep = deep;
        r.upkeep = upkeep;
        r.category = "tools";
        r.author = "harbour";
        return r;
    };
    // What goes deep keeps its place: only the grade and the name count
    const std::vector<Row> rows = { row("trail", 3, false), row("ended", 5, false, Upkeep::Archived), row("summit", 5, true), row("summit-two", 5, false), row("unrated", 0, false) };
    CHECK((alike(rows, "unrated", 9) == std::vector<size_t>{ 2, 3, 0, 1 }));
    CHECK(alike(rows, "unrated", 2).size() == 2 && alike(rows, "nobody", 2).empty());
    CHECK((rows_of(rows, { { "trail", "", "", "" }, { "gone", "", "", "" }, { "summit", "", "", "" }, { "trail", "", "", "" } }, false) == std::vector<size_t>{ 0, 2 }));
    CHECK((rows_of(rows, { { "trail", "", "", "" }, { "summit", "", "", "" } }, true) == std::vector<size_t>{ 2, 0 }));
    CHECK(of_author(rows, "trail").size() == 4);
    CHECK(older("18.0.0", "21.0.0") && older("9.2.0", "10.0") && !older("21.0.0", "21.0.0") && !older("21.1.0", "21") && !older("", "21.0.0"));
}

void test_typed()
{
    CHECK(typed_address("homebrew.example.org") == "https://homebrew.example.org/source.json");
    CHECK(typed_address(" HTTPS://Homebrew.Example.org/Api/1/ ") == "https://homebrew.example.org/Api/1/source.json");
    CHECK(typed_address("https://homebrew.example.org/my.json") == "https://homebrew.example.org/my.json");
    for (const char* bad : { "", "http://example.org/source.json", "ftp://example.org", "localhost", "me@example.org", "https://" }) CHECK(typed_address(bad).empty());
    CHECK(host_of("https://homebrew.example.org/a?b") == "homebrew.example.org" && host_of("http://example.org").empty());
}
}   // namespace

int main()
{
    test_source();
    test_list();
    test_sheet();
    test_care();
    test_install();
    test_beside();
    test_typed();
    return CHECK_DONE("open_source");
}
