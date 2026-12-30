// source/homebrew/bivouac_moved.cpp: what was kept under Bivouac's earlier
// address follows it to the new one, once.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <filesystem>

#include "check.h"
#include "fs.hpp"
#include "homebrew/bivouac_moved.hpp"
#include "homebrew/install.hpp"
#include "homebrew/sources.hpp"
#include "temp_dir.hpp"
#include "util/http_cache.hpp"

using bivouac_moved::carry;
using bivouac_moved::FORMER;
using open_source::BIVOUAC;

// http_cache.cpp asks through it; nothing is asked here.
http::Result<http::Reply> http::get(const std::string&, size_t, long, const Headers&) { return std::unexpected(http::Failure{}); }

namespace
{
const std::string OTHER = "https://homebrew.example.org/source.json";

std::string line(const std::string& address, const std::string& more) { return R"({"address":")" + address + "\"" + more + "}"; }
std::string document(const std::string& lines, int schema = 1) { return R"({"schema":)" + std::to_string(schema) + R"(,"later":5,"sources":[)" + lines + "]}"; }

void test_source()
{
    TempDir           t("bivouac_source");
    const std::string file = t.path() + "/sources.json", cache = t.path() + "/cache";
    CHECK(carry(t.path(), cache) == 0 && !std::filesystem::exists(file));   // a first start

    // Turned off, it stays off, in its place, what is not known kept
    fs::write(file, document(line(OTHER, R"(,"name":"Example")") + "," + line(FORMER, R"(,"id":"dev.boreale.bivouac","name":"Bivouac","on":false,"colour":"red")")));
    CHECK(carry(t.path(), cache) == 1);
    homebrew::Sources s;
    s.load(file);
    CHECK(s.all().size() == 2 && s.all()[0].address == OTHER && s.all()[0].on && s.all()[1].ours() && !s.all()[1].on);
    CHECK(!fs::read(file).contains(FORMER) && fs::read(file).contains("red") && fs::read(file).contains("later"));
    const std::string after = fs::read(file);
    CHECK(carry(t.path(), cache) == 0 && fs::read(file) == after);

    fs::write(file, document(line(FORMER, R"(,"on":true)")));
    CHECK(carry(t.path(), cache) == 1);
    s.load(file);
    CHECK(s.all().size() == 1 && s.all()[0].ours() && s.all()[0].on);

    // An earlier build ran in between: both are there
    for (const auto& [now, former, on] : { std::tuple("true", "true", true), std::tuple("false", "true", false), std::tuple("true", "false", false) }) {
        fs::write(file, document(line(FORMER, std::string(",\"on\":") + former) + "," + line(BIVOUAC, std::string(",\"on\":") + now)));
        CHECK(carry(t.path(), cache) == 1);
        s.load(file);
        CHECK(s.all().size() == 1 && s.all()[0].ours() && s.all()[0].on == on);
    }

    // A newer version's file is left alone
    const std::string newer = document(line(FORMER, ""), 2);
    fs::write(file, newer);
    CHECK(carry(t.path(), cache) == 0 && fs::read(file) == newer);
}

void test_installed()
{
    TempDir           t("bivouac_installed");
    const std::string file = t.path() + "/homebrew.json";
    homebrew::Book    book;
    homebrew::Record  lamp, clock;
    lamp.id = "paper-lamp", lamp.source = FORMER, lamp.sha256 = "ab", lamp.files = { "/switch/lamp.nro" };
    clock.id = "tide-clock", clock.source = OTHER, clock.files = { "/switch/clock.nro" };
    book.put(lamp);
    book.put(clock);
    CHECK(book.save(file) && carry(t.path(), t.path() + "/cache") == 1);
    homebrew::Book again;
    CHECK(again.load(file) && again.all().size() == 2 && again.find(homebrew::key_of(OTHER, "tide-clock")));
    const homebrew::Record* kept = again.find(homebrew::key_of(BIVOUAC, "paper-lamp"));
    CHECK(kept && kept->sha256 == "ab" && kept->files == lamp.files);
    CHECK(carry(t.path(), t.path() + "/cache") == 0);
}

void test_copies()
{
    TempDir           t("bivouac_copies");
    const std::string cache = t.path() + "/cache", from = homebrew::copies_dir(cache, FORMER), to = homebrew::copies_dir(cache, BIVOUAC);
    const std::string answer = cache + "/http/" + http_cache::file_name(FORMER, false);
    std::filesystem::create_directories(from + "/app");
    std::filesystem::create_directories(cache + "/http");
    fs::write(from + "/app/paper-lamp.json", "kept");
    fs::write(answer, "{}");
    CHECK(carry(t.path(), cache) == 1);
    CHECK(fs::read(to + "/app/paper-lamp.json") == "kept" && !std::filesystem::exists(from) && !std::filesystem::exists(answer));
    // Read at the new address already: the earlier copy goes
    std::filesystem::create_directories(from);
    fs::write(from + "/source.json", "old");
    CHECK(carry(t.path(), cache) == 0);
    CHECK(!std::filesystem::exists(from) && !std::filesystem::exists(to + "/source.json"));
}
}   // namespace

int main()
{
    test_source();
    test_installed();
    test_copies();
    return CHECK_DONE("bivouac_moved");
}
