// util/notices_read: the entries read, carried from notices_read.txt to
// config.json's `notices_read`, the file removed; what was read stays read in
// the kit's bell; a file or a config of a newer schema left as it is.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <filesystem>
#include <string>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>

#include "action/notice_rules.hpp"
#include "check.h"
#include "util/notices_read.hpp"
#include "util/paths.hpp"

namespace
{
namespace fs = std::filesystem;

const fs::path    ROOT = fs::temp_directory_path() / "pulka_notices_read";
const std::string FILE_ = (ROOT / "notices_read.txt").string(), CONFIG = (ROOT / "config.json").string();

void put(const std::string& p, const std::string& text) { CHECK(paths::atomic_write(p, text)); }

std::string get(const std::string& p)
{
    std::string text;
    paths::read_file(p, text);
    return text;
}

void clean()
{
    fs::remove_all(ROOT);
    fs::create_directories(ROOT);
}

size_t carry() { return notices_read::carry(FILE_, CONFIG, 1); }

void test_carried()
{
    clean();
    // As the builds before wrote it: FNV-1a of "3 new games\nEmber Vale" and
    // "Pulka 1.1.0\nOut now"; the prices' keys go.
    put(FILE_, "schema=1\nnew_games:cf7fa88c\nkit.update:121954f8\r\nsale.0100000000010000:0123abcd\nlowest.01:0123abcd\nNOT A KEY\n");
    put(CONFIG, R"({"schema": 1, "theme": "dark", "later": [1], "notices_read": ["already:0123abcd"]})");
    CHECK(carry() == 2 && !fs::exists(FILE_));
    const auto j = nlohmann::json::parse(get(CONFIG));
    CHECK(j["theme"] == "dark" && j["later"][0] == 1);
    auto read = j["notices_read"].get<std::vector<std::string>>();
    CHECK((read == std::vector<std::string>{ "already:0123abcd", "new_games:cf7fa88c", "update:121954f8" }));
    CHECK(carry() == 0);   // again: nothing left to do

    // In the kit's bell: still read, until the words change.
    std::vector<std::string> acked;
    notice_logic::Saved      saved{ read, acked, true, []() { return std::string("2026-11-02"); } };
    notice_logic::Store      store(notice_rules::table());
    store.set(saved, "new_games", notice_logic::Level::Info, "3 new games", "Ember Vale");
    store.set(saved, "update", notice_logic::Level::Info, "Pulka 1.1.0", "Out now");
    CHECK(store.unread_count() == 0);
    store.set(saved, "new_games", notice_logic::Level::Info, "4 new games", "Ember Vale");
    CHECK(store.unread_count() == 1);
}

void test_left()
{
    // A newer file, a newer config: both as they were.
    clean();
    put(FILE_, "schema=2\nnew_games:0123abcd\n");
    put(CONFIG, R"({"schema": 1})");
    CHECK(carry() == 0 && get(FILE_) == "schema=2\nnew_games:0123abcd\n" && get(CONFIG) == R"({"schema": 1})");
    put(FILE_, "schema=1\nnew_games:0123abcd\n");
    put(CONFIG, R"({"schema": 2})");
    CHECK(carry() == 0 && fs::exists(FILE_) && get(CONFIG) == R"({"schema": 2})");
}

void test_config_missing_or_broken()
{
    clean();
    CHECK(carry() == 0 && !fs::exists(CONFIG));   // a first start: nothing made
    put(FILE_, "new_games:0123abcd\n");           // no schema line: 1
    CHECK(carry() == 1 && !fs::exists(FILE_));
    CHECK(nlohmann::json::parse(get(CONFIG))["notices_read"][0] == "new_games:0123abcd");
    put(FILE_, "schema=1\nnew_games:0123abcd\n");
    put(CONFIG, "not json");
    CHECK(carry() == 0 && !fs::exists(FILE_) && get(CONFIG) == "not json");
    // Nothing read: the file goes, the config is not written.
    put(FILE_, "schema=1\n");
    CHECK(carry() == 0 && !fs::exists(FILE_) && get(CONFIG) == "not json");
    fs::remove_all(ROOT);
}
}   // namespace

int main()
{
    test_carried();
    test_left();
    test_config_missing_or_broken();
    return CHECK_DONE("notices_read");
}
