// action/export_logic.cpp: the columns of each list exported, the cells left empty when a figure is not known, the
// roundings, the words (translated, but not in JSON), and nothing of a server in any of the four files.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/export_logic.hpp"

#include <aurore/extern/nlohmann/json.hpp>

#include "check.h"

using namespace export_logic;
using table_export::Format;
using Row = std::vector<std::string>;

namespace
{
// A server and a user, made up: none of it may be in a file.
const std::vector<std::string> PRIVATE = { "Attic Shelf", "shelf.example.org", "srv-7f3a", "192.0.2.17", "Camille", "XAW10012345678" };

Words words()
{
    Words w;
    w.title    = "Pulka — Bibliothèque";
    w.subtitle = "Exporté le 2026-12-22 11:30";
    w.sheet    = "Bibliothèque";
    w.column   = [](const std::string& key) { return "<" + key + ">"; };
    w.yes      = "Oui";
    w.no       = "Non";
    w.update   = "Mise à jour";
    w.dlc      = "Contenus additionnels";
    return w;
}

std::vector<std::string> keys(const table_export::Table& t)
{
    std::vector<std::string> out;
    for (const table_export::Column& c : t.columns) {
        CHECK(c.label == "<" + c.key + ">");
        out.push_back(c.key);
    }
    return out;
}

void nothing_private(const table_export::Table& t)
{
    for (const Row& r : t.rows) CHECK(r.size() == t.columns.size());
    for (Format f : { Format::Csv, Format::Json, Format::Xlsx, Format::Pdf }) {
        const std::string file = table_export::render(t, f);
        CHECK(!file.empty());
        for (const std::string& p : PRIVATE) CHECK(file.find(p) == std::string::npos);
    }
}

library::Item item(uint64_t id, uint32_t version, const std::string& version_name = "")
{
    library::Item i;
    i.name         = "Star Kart";
    i.url          = "https://shelf.example.org/srv-7f3a/file.nsp";
    i.icon_url     = "https://192.0.2.17/icon.png";
    i.title_id     = id;
    i.version      = version;
    i.has_version  = true;
    i.kind         = library::kind_of(id);
    i.version_name = version_name;
    return i;
}

void library_games()
{
    Game known;
    known.name             = "Star Kart";
    known.id               = 0x0100000000010000;
    known.version          = "1.2.0";
    known.listed           = true;
    known.update_available = true;
    known.dlcs_missing     = 2;
    known.dlcs             = 1;
    known.size             = 5 * 1024 * 1024 + 1;
    known.play_s           = 3629;
    known.last_played      = "2026-12-21 20:15";
    Game bare;   // in no catalogue, and the console says nothing of it
    bare.name    = "0100000000020000";
    bare.id      = 0x0100000000020000;
    bare.version = "65536";
    Game fresh;   // up to date, never played
    fresh.name    = "Moss Garden";
    fresh.id      = 0x010000000003A000;
    fresh.version = "1.0.0";
    fresh.listed  = true;
    fresh.size    = 1024 * 1024;
    fresh.play_s  = 0;

    const table_export::Table t = library_table({ known, bare, fresh }, words());
    CHECK((keys(t) == Row{ "name", "title_id", "version", "update_available", "dlcs", "dlcs_missing", "size_mb", "play_min", "last_played" }));
    CHECK(t.title == "Pulka — Bibliothèque" && t.subtitle == "Exporté le 2026-12-22 11:30" && t.sheet == "Bibliothèque");
    CHECK((t.rows[0] == Row{ "Star Kart", "0100000000010000", "1.2.0", "Oui", "1", "2", "6", "60", "2026-12-21 20:15" }));
    CHECK((t.rows[1] == Row{ "0100000000020000", "0100000000020000", "65536", "", "0", "", "", "", "" }));
    CHECK((t.rows[2] == Row{ "Moss Garden", "010000000003A000", "1.0.0", "Non", "0", "0", "1", "0", "" }));
    nothing_private(t);

    // What a program reads: numbers, nulls, and the same words in every language.
    const auto j = nlohmann::json::parse(table_export::render(library_table({ known, bare }, words_for(Format::Json, words())), Format::Json));
    CHECK(j.at("schema") == 1);
    const std::string text = j.dump();
    CHECK(text.find("\"update_available\":\"yes\"") != std::string::npos && text.find("Oui") == std::string::npos);
    CHECK(text.find("\"size_mb\":6") != std::string::npos && text.find("\"size_mb\":null") != std::string::npos);
    CHECK(words_for(Format::Csv, words()).yes == "Oui" && words_for(Format::Pdf, words()).dlc == "Contenus additionnels");
}

void what_is_to_get()
{
    library::Catalog catalog;
    catalog.items = { item(0x0100000000010000, 0), item(0x0100000000010800, 131072, "1.3.0"), item(0x0100000000010800, 65536),
                      item(0x0100000000011001, 0), item(0x0100000000011002, 0) };
    const std::vector<library::Title> titles = library::group_titles(catalog);
    CHECK(titles.size() == 1);
    const std::map<uint64_t, uint32_t> installed = { { 0x0100000000010000, 0 }, { 0x0100000000010800, 65536 }, { 0x0100000000011001, 0 } };

    std::vector<ToGet> rows;
    add_to_get(rows, "Star Kart", titles[0], catalog, library::state_of(titles[0], catalog, installed));
    CHECK(rows.size() == 2);
    // A server that names no version: its number. Nothing missing: no row.
    catalog.items[1].version_name.clear();
    add_to_get(rows, "Star Kart", titles[0], catalog, { .update_available = true });
    add_to_get(rows, "Star Kart", titles[0], catalog, {});
    CHECK(rows.size() == 3);
    rows.push_back({ .name = "Moss Garden", .id = 0x010000000003A000, .version = "196608" });   // an update no server has

    const table_export::Table t = to_get_table(rows, words());
    CHECK((keys(t) == Row{ "name", "title_id", "kind", "version", "count", "on_server" }));
    CHECK((t.rows[0] == Row{ "Star Kart", "0100000000010000", "Mise à jour", "1.3.0", "", "Oui" }));
    CHECK((t.rows[1] == Row{ "Star Kart", "0100000000010000", "Contenus additionnels", "", "1", "Oui" }));
    CHECK((t.rows[2] == Row{ "Star Kart", "0100000000010000", "Mise à jour", "131072", "", "Oui" }));
    CHECK((t.rows[3] == Row{ "Moss Garden", "010000000003A000", "Mise à jour", "196608", "", "Non" }));
    CHECK(to_get_table(rows, words_for(Format::Json, words())).rows[1][2] == "dlc");
    nothing_private(t);
}

void wishes()
{
    const table_export::Table t = wishlist_table({ { "Star Kart", 0x0100000000010000, false, true }, { "Moss Garden", 0x010000000003A000, true, false } },
                                                 words());
    CHECK((keys(t) == Row{ "name", "title_id", "installed", "on_server" }));
    CHECK((t.rows[0] == Row{ "Star Kart", "0100000000010000", "Non", "Oui" }));
    CHECK((t.rows[1] == Row{ "Moss Garden", "010000000003A000", "Oui", "Non" }));
    nothing_private(t);
}

void homebrews()
{
    std::map<std::string, homebrew::Record> book;
    for (const char* id : { "org.example.tide", "org.example.alone", "org.example.cut" }) {
        homebrew::Record r;
        r.id         = id;
        r.version    = "1.0.0";
        r.server_uid = "srv-7f3a";
        r.files      = { "/switch/Camille/tool.nro" };
        r.pending    = r.id == "org.example.cut";
        book[r.id]   = r;
    }
    lantern_app::HomebrewList list;
    for (const auto& [id, name] : { std::pair{ "org.example.tide", "Tide Tool" }, { "org.example.cut", "Écume" }, { "org.example.other", "Other" } }) {
        lantern_app::HomebrewItem i;
        i.entry.id = id;
        i.name     = name;
        i.version  = "1.1.0";
        i.url      = "https://shelf.example.org/tide.nro";
        i.icon     = "https://192.0.2.17/tide.png";
        list.items.push_back(i);
    }
    const table_export::Table t = homebrew_table(homebrew_rows(book, &list), words());
    CHECK((keys(t) == Row{ "name", "id", "version", "available_version" }));
    CHECK(t.rows.size() == 3);   // the installed ones only
    CHECK((t.rows[0] == Row{ "Écume", "org.example.cut", "", "1.1.0" }));   // its install cut: the version it runs is not known
    CHECK((t.rows[1] == Row{ "org.example.alone", "org.example.alone", "1.0.0", "" }));
    CHECK((t.rows[2] == Row{ "Tide Tool", "org.example.tide", "1.0.0", "1.1.0" }));
    nothing_private(t);
    // No catalogue read: what the book says.
    CHECK(homebrew_rows(book, nullptr).size() == 3 && homebrew_rows(book, nullptr)[2].available.empty());
    CHECK(homebrew_rows({}, &list).empty());
    // One of a source: its own name and id, never where it is from; a server's of the same id says nothing of it.
    homebrew::Record lamp;
    lamp.id      = "org.example.tide";
    lamp.name    = "Paper Lamp";
    lamp.version = "1.0.0";
    lamp.source  = "https://homebrew.example.org/source.json";
    const std::string key = "a source|org.example.tide";
    const auto        of_source = homebrew_rows({ { key, lamp } }, &list, { { key, "1.2.0" } });
    CHECK(of_source.size() == 1 && of_source[0].name == "Paper Lamp" && of_source[0].id == "org.example.tide" && of_source[0].available == "1.2.0");
    nothing_private(homebrew_table(of_source, words()));
    CHECK(homebrew_rows({ { key, lamp } }, &list)[0].available.empty());
}
}   // namespace

int main()
{
    library_games();
    what_is_to_get();
    wishes();
    homebrews();
    return CHECK_DONE("export_logic: the four lists, their columns and empty cells, nothing of a server");
}
