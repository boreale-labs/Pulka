// source/homebrew/sources.cpp: the list of the sources of homebrew, and what
// of theirs is already on the SD card.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "fs.hpp"
#include "homebrew/sources.hpp"
#include "temp_dir.hpp"

using namespace homebrew;

namespace
{
const std::string OTHER = "https://homebrew.example.org/source.json";

void test_list()
{
    TempDir           t("sources");
    const std::string file = t.path() + "/sources.json";
    std::string       why;
    Sources           s;
    s.load(file);
    CHECK(s.all().size() == 1 && s.all()[0].ours() && s.all()[0].on);
    CHECK(!s.remove(open_source::BIVOUAC) && !s.move(open_source::BIVOUAC, OTHER));
    s.turn(open_source::BIVOUAC, false);
    CHECK(s.add({ OTHER, "org.example.homebrew", "Example source" }) && !s.add({ OTHER, "", "" }) && !s.add({ "http://example.org/source.json", "", "" }));
    CHECK(s.named(OTHER, "org.example.homebrew", "Example") && !s.named(OTHER, "org.example.homebrew", "Example"));
    CHECK(s.save(file, &why));

    Sources again;
    again.load(file);
    CHECK(again.all().size() == 2 && !again.all()[0].on && again.find(OTHER) && again.find(OTHER)->name == "Example");
    CHECK(again.move(OTHER, "https://example.org/new/source.json") && !again.find(OTHER));
    CHECK(again.remove("https://example.org/new/source.json") && again.all().size() == 1);
}

void test_file()
{
    TempDir           t("sources_file");
    const std::string file = t.path() + "/sources.json";
    std::string       why;
    // A newer version's: as if there was none, and left as it is
    fs::write(file, R"({"schema":2,"sources":[{"address":"https://example.org/source.json"}]})");
    Sources s;
    s.load(file);
    CHECK(s.newer() && s.all().size() == 1 && s.all()[0].ours() && !s.save(file, &why) && fs::read(file).contains("\"schema\":2"));
    // What is not known is kept, what is no source passed over
    fs::write(file, R"({"schema":1,"later":5,"sources":[{"address":")" + OTHER + R"(","colour":"red"},{"address":"ftp://x"},{"address":")" + OTHER + R"("},4]})");
    s.load(file);
    CHECK(s.all().size() == 2 && s.all()[0].ours() && s.all()[1].on);
    CHECK(s.save(file, &why) && fs::read(file).contains("later") && fs::read(file).contains("red"));
    fs::write(file, "nope");
    s.load(file);
    CHECK(s.all().size() == 1 && s.save(file, &why));
}

void test_by_hand()
{
    open_source::Row lamp, tide, moon;
    lamp.id = "paper-lamp", lamp.name = "Paper Lamp", lamp.size = 10, lamp.sha256 = std::string(64, 'a'), lamp.version = "1.2", lamp.installs = true;
    tide.id = "tide-clock", tide.name = "Tide-Clock", tide.size = 10, tide.sha256 = std::string(64, 'b'), tide.installs = true;
    moon.id = "moon", moon.name = "Moon", moon.installs = false;
    int        hashed = 0;
    const auto found = by_hand({ lamp, tide, moon }, { { "/switch/x.nro", "Renamed", "9", 10 }, { "/switch/tide.nro", "tide clock", "0.3", 11 }, { "/switch/moon.nro", "Moon", "1", 12 },
                                                       { "/switch/owned.nro", "Paper Lamp", "1", 10 } },
                                [&](const std::string&) { hashed++; return std::string(64, 'a'); }, [](const std::string& p) { return p == "/switch/owned.nro"; });
    CHECK(found.size() == 2 && hashed == 1);
    CHECK(found.contains("paper-lamp") && found.at("paper-lamp").same && found.at("paper-lamp").path == "/switch/x.nro" && found.at("paper-lamp").version == "1.2");
    CHECK(found.contains("tide-clock") && !found.at("tide-clock").same && found.at("tide-clock").version == "0.3");
}
}   // namespace

int main()
{
    test_list();
    test_file();
    test_by_hand();
    return CHECK_DONE("homebrew sources");
}
