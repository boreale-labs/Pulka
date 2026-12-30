// What Pulka keeps by a server's id, under the id the server has in the list
// every Boréale app shares (library/server_ids).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "fs.hpp"
#include "library/server_ids.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

namespace
{
const library::ServerIds IDS = { { "aaaa", "bbbb" } };

bool has(const std::string& path, const std::string& part) { return fs::read(path).find(part) != std::string::npos; }

void test_followed()
{
    TempDir           card("server_ids", TempDir::Enter);
    const std::string data = paths::data_dir(), cache = data + "/cache";
    CHECK(paths::ensure_dir(cache + "/catalogues") && paths::ensure_dir(data + "/given"));
    fs::write(data + "/queue.json", R"({"schema":1,"later":true,"jobs":[{"server":"aaaa","served":[{"server":"aaaa","bytes":3},{"server":"cccc"}]}]})");
    fs::write(data + "/seen.json", R"({"schema":1,"servers":{"aaaa":{"known":"1"},"cccc":{"known":"2"}}})");
    fs::write(data + "/config.json", R"({"schema":1,"catalogue_servers":"aaaa","homebrew_from":"aaaa","home_chart":"aaaa/popular","query":"aaaa"})");
    fs::write(cache + "/catalogues/aaaa.json", "kept");
    fs::write(data + "/given/holder-aaaa.txt", "held");

    library::carry_server_ids(data, cache, IDS);

    CHECK(!has(data + "/queue.json", "aaaa") && has(data + "/queue.json", "bbbb") && has(data + "/queue.json", "cccc"));
    CHECK(has(data + "/queue.json", "later"));   // what this build does not know stays
    CHECK(!has(data + "/seen.json", "aaaa") && has(data + "/seen.json", "bbbb") && has(data + "/seen.json", "cccc"));
    CHECK(has(data + "/config.json", "\"catalogue_servers\": \"bbbb\""));
    CHECK(has(data + "/config.json", "\"homebrew_from\": \"bbbb\""));
    CHECK(has(data + "/config.json", "bbbb/popular"));
    CHECK(has(data + "/config.json", "\"query\": \"aaaa\""));   // not a server's id
    CHECK(fs::read(cache + "/catalogues/bbbb.json") == "kept" && !paths::exists_or_pending(cache + "/catalogues/aaaa.json"));
    CHECK(fs::read(data + "/given/holder-bbbb.txt") == "held" && !paths::exists_or_pending(data + "/given/holder-aaaa.txt"));
}

void test_left_alone()
{
    TempDir           card("server_ids_left", TempDir::Enter);
    const std::string data = paths::data_dir(), cache = data + "/cache";
    CHECK(paths::ensure_dir(data));
    const std::string newer = R"({"schema":9,"catalogue_servers":"aaaa"})", chosen = R"({"schema":1,"catalogue_servers":"all","home_chart":"atlas/popular"})";
    fs::write(data + "/config.json", newer);
    library::carry_server_ids(data, cache, IDS);   // no other file: nothing made
    CHECK(fs::read(data + "/config.json") == newer && !paths::exists_or_pending(data + "/queue.json"));
    fs::write(data + "/config.json", chosen);
    library::carry_server_ids(data, cache, IDS);
    CHECK(fs::read(data + "/config.json") == chosen);
}
}   // namespace

int main()
{
    test_followed();
    test_left_alone();
    return CHECK_DONE("server ids: what is kept by a server follows its new id, a newer file is left");
}
