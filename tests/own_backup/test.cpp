// util/own_backup: what a backup of Pulka holds (never a server, a token, an
// address the user typed), read back whole or not at all, the settings put
// into another console's config.json without touching the rest.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"

#include <aurore/extern/nlohmann/json.hpp>

#include "util/own_backup.hpp"

using backup_pack::Status;
using nlohmann::json;

namespace
{
constexpr uint64_t A = 0x0100000000010000, B = 0x0100000000020000, C = 0x0100000000030000;
const std::string CONFIG = R"({
  "schema": 1, "language": "fr", "theme": "light", "hidden_tabs": ["about"], "connections": 6, "dev_mode": true,
  "title_sources": ["https://user:secret@db.example.org/list.json"], "custom_servers": ["ntp.example.org"], "ntp_server": "ntp.example.org",
  "share_files": true, "notices_read": ["x:1"], "crash_seen": "2026-12-01", "github_token": "secret", "from_the_future": "secret",
  "look_extra": { "schema": 1, "values": { "kit/festive": "off" } }
})";

std::tm at(int day)
{
    std::tm t{};
    t.tm_year = 126;
    t.tm_mon  = 11;
    t.tm_mday = day;
    t.tm_hour = 9;
    t.tm_min  = 5;
    return t;
}

// A pack with these files, under Pulka's name.
std::string pack_of(std::map<std::string, std::string> files, const char* app = own_backup::APP)
{
    backup_pack::Pack p;
    p.app = app, p.version = "1.0.0", p.created = "2026-12-23 09:05", p.files = std::move(files);
    return backup_pack::write(at(23), p);
}

// What the screen names: the three entries, their size in clear, the games of each list.
void test_parts()
{
    std::string print;
    const std::vector<own_backup::Part> parts = own_backup::parts(own_backup::make(at(23), "1.2.3", { CONFIG, { B, A }, { C } }, &print));
    CHECK(parts.size() == 3);
    if (parts.size() == 3) {
        CHECK(parts[0].entry == own_backup::SETTINGS && parts[0].size == own_backup::settings_from(CONFIG, false).size() && parts[0].games == 0);
        CHECK(parts[1].entry == own_backup::WISHLIST && parts[1].games == 2 && parts[1].size > 0);
        CHECK(parts[2].entry == own_backup::PUT_AWAY && parts[2].games == 1 && parts[2].size > 0);
    }
    CHECK(own_backup::parts("no backup").empty());
}

void test_round()
{
    std::string print, other;
    const std::string bytes = own_backup::make(at(23), "1.2.3", { CONFIG, { B, A }, { C } }, &print);
    own_backup::Contents c;
    CHECK(!bytes.empty() && own_backup::read(bytes, &c) == Status::Ok);
    CHECK(c.created == "2026-12-23 09:05" && c.version == "1.2.3");
    CHECK(c.wishlist == std::vector<uint64_t>({ B, A }) && c.put_away == std::vector<uint64_t>({ C }));
    // The date and the version are not a change; a game more is, and in which list.
    CHECK(!own_backup::make(at(24), "1.2.4", { CONFIG, { B, A }, { C } }, &other).empty() && other == print);
    CHECK(!own_backup::make(at(23), "1.2.3", { CONFIG, { B, A, C }, {} }, &other).empty() && other != print);
    // Nothing made of settings that are not read, or a newer build's.
    CHECK(own_backup::make(at(23), "1", { "nope", {}, {} }, nullptr).empty());
    CHECK(own_backup::make(at(23), "1", { R"({"schema":2})", {}, {} }, nullptr).empty());
}

// What must never leave the console.
void test_left_out()
{
    const std::string kept = own_backup::settings_from(CONFIG, false);
    for (const char* word : { "secret", "example.org", "dev_mode", "share_files", "notices_read", "crash_seen", "token", "from_the_future" })
        CHECK(kept.find(word) == std::string::npos);
    const json j = json::parse(kept);
    CHECK(j["schema"] == 1 && j["language"] == "fr" && j["connections"] == 6 && j["look_extra"]["values"]["kit/festive"] == "off");
    CHECK(own_backup::settings_from("[]", false).empty() && own_backup::settings_from(R"({"schema":9})", false).empty());
}

void test_into()
{
    const std::string here = R"({"schema":1,"language":"de","connections":6,"title_sources":["https://mine.example.org"],"mine":3,
        "look_extra":{"schema":1,"values":{"kit/appearance":"native"}}})";
    const std::string kept = own_backup::settings_from(CONFIG, false);
    size_t n = 0;
    const json j = json::parse(own_backup::settings_into(here, kept, false, &n));
    CHECK(n == 4);   // language, theme, hidden_tabs, kit/festive
    CHECK(j["language"] == "fr" && j["title_sources"][0] == "https://mine.example.org" && j["mine"] == 3 && !j.contains("dev_mode"));
    CHECK(j["look_extra"]["values"]["kit/festive"] == "off" && j["look_extra"]["values"]["kit/appearance"] == "native");
    // A key a backup should not have is not taken from one.
    const json k = json::parse(own_backup::settings_into(here, R"({"schema":1,"title_sources":["https://x.example.org"],"dev_mode":true})", false, &n));
    CHECK(n == 0 && k["title_sources"][0] == "https://mine.example.org" && !k.contains("dev_mode"));
    // Newer on either side: nothing. A newer look_extra here: left alone.
    CHECK(own_backup::settings_into(R"({"schema":2})", kept, false).empty() && own_backup::settings_into(here, R"({"schema":2})", false).empty());
    const json l = json::parse(own_backup::settings_into(R"({"look_extra":{"schema":2,"values":{}}})", kept, false));
    CHECK(l["look_extra"] == json::parse(R"({"schema":2,"values":{}})"));
}

// A setting of one console model is never put on the other, nor taken from a backup that does not say its model.
void test_models()
{
    const char* one = R"({"schema":1,"language":"fr","compression":true,"controller_led":true,"deposit_dir":"/a/"})";
    const char* two = R"({"schema":1,"language":"fr","compression":false,"controller_led":false,"deposit_dir":"/nx2-flow/games/"})";
    const json  s1 = json::parse(own_backup::settings_from(one, false)), s2 = json::parse(own_backup::settings_from(two, true));
    CHECK(s1["console"] == "switch1" && s1.contains("compression") && !s1.contains("deposit_dir"));
    CHECK(s2["console"] == "switch2" && s2.contains("deposit_dir") && !s2.contains("compression") && !s2.contains("controller_led"));

    const std::string here = R"({"schema":1,"language":"de","compression":false,"controller_led":false,"deposit_dir":"/mine/"})";
    size_t            n = 0, left = 0;
    // Same model: everything it holds.
    json j = json::parse(own_backup::settings_into(here, s1.dump(), false, &n, &left));
    CHECK(n == 3 && left == 0 && j["compression"] == true && j["controller_led"] == true && j["deposit_dir"] == "/mine/");
    // The other model's, on this one: left, and counted.
    j = json::parse(own_backup::settings_into(here, s2.dump(), false, &n, &left));
    CHECK(n == 1 && left == 1 && j["language"] == "fr" && j["deposit_dir"] == "/mine/");
    j = json::parse(own_backup::settings_into(here, s1.dump(), true, &n, &left));
    CHECK(n == 1 && left == 2 && j["compression"] == false && j["controller_led"] == false);
    // An older backup does not say its model: none of either.
    for (const bool switch2 : { false, true }) {
        j = json::parse(own_backup::settings_into(here, one, switch2, &n, &left));
        CHECK(n == 1 && left == 3 && j["compression"] == false && j["deposit_dir"] == "/mine/");
    }
}

void test_refused()
{
    own_backup::Contents c;
    c.version = "untouched";
    const std::string ids = "schema=1\n0100000000010000\n", none = "schema=1\n", settings = R"({"schema":1})";
    const auto files = [&](std::string s, std::string w, std::string p) {
        return std::map<std::string, std::string>{ { "settings.json", std::move(s) }, { "wishlist.txt", std::move(w) }, { "not_interested.txt", std::move(p) } };
    };
    CHECK(own_backup::read("", &c) == Status::NotABackup && own_backup::read("nope", &c) == Status::NotABackup);
    CHECK(own_backup::read(pack_of(files(settings, ids, none), "PlayGuard"), &c) == Status::OtherApp);
    CHECK(own_backup::read(pack_of(files(R"({"schema":2})", ids, none)), &c) == Status::Newer);
    CHECK(own_backup::read(pack_of(files(settings, "schema=2\n", none)), &c) == Status::Newer);
    CHECK(own_backup::read(pack_of(files(settings, ids, "schema=2\n")), &c) == Status::Newer);
    CHECK(own_backup::read(pack_of(files("[]", ids, none)), &c) == Status::Damaged);
    // Nothing in it that Pulka knows.
    CHECK(own_backup::read(pack_of({ { "later.json", "{}" } }), &c) == Status::Damaged && c.version == "untouched");
    std::string cut = pack_of(files(settings, ids, none));
    cut.resize(cut.size() / 2);
    CHECK(own_backup::read(cut, &c) != Status::Ok && c.version == "untouched");
    // An entry of a later build is passed over.
    auto more = files(settings, ids, none);
    more["later.json"] = "{}";
    CHECK(own_backup::read(pack_of(more), &c) == Status::Ok && c.wishlist && c.wishlist->size() == 1 && c.put_away &&
          c.put_away->empty());
}

// Only what the person ticked goes in, and an empty list says nothing.
void test_chosen()
{
    using std::string;
    const std::vector<string> all = { own_backup::PART_SETTINGS, own_backup::PART_WISHLIST, own_backup::PART_PUT_AWAY };
    std::vector<string> parts = { own_backup::PART_WISHLIST };
    own_backup::Contents c;
    // Settings left out: they need not even be read.
    CHECK(own_backup::read(own_backup::make(at(23), "1", { "nope", { A }, { C } }, nullptr, &parts), &c) == Status::Ok);
    CHECK(c.settings.empty() && c.wishlist && c.wishlist->size() == 1 && !c.put_away);
    CHECK(parts == std::vector<string>({ own_backup::PART_WISHLIST }));
    parts = all;
    std::string print, fewer;
    CHECK(own_backup::read(own_backup::make(at(23), "1", { CONFIG, {}, { C } }, &print, &parts), &c) == Status::Ok);
    CHECK(!c.settings.empty() && !c.wishlist && c.put_away && c.put_away->size() == 1);
    CHECK(parts == std::vector<string>({ own_backup::PART_SETTINGS, own_backup::PART_PUT_AWAY }));
    parts = { own_backup::PART_SETTINGS };
    CHECK(!own_backup::make(at(23), "1", { CONFIG, {}, { C } }, &fewer, &parts).empty() && fewer != print);
    // Nothing but empty lists: they go in, a backup holds something.
    parts = { own_backup::PART_WISHLIST, own_backup::PART_PUT_AWAY };
    c = {};
    CHECK(own_backup::read(own_backup::make(at(23), "1", { "nope", {}, {} }, nullptr, &parts), &c) == Status::Ok);
    CHECK(c.wishlist && c.wishlist->empty() && c.put_away && c.put_away->empty() && parts.size() == 2);
    parts = { "later" };
    CHECK(own_backup::make(at(23), "1", { CONFIG, { A }, {} }, nullptr, &parts).empty());
}

// A part left out of a backup is not an empty one: it says nothing about what
// this console has.
// Which part each file of a backup is, for a restore of some of them.
void test_parts_of()
{
    CHECK(own_backup::parts_of("settings.json") == std::vector<std::string>({ own_backup::PART_SETTINGS }));
    CHECK(own_backup::parts_of("wishlist.txt") == std::vector<std::string>({ own_backup::PART_WISHLIST }));
    CHECK(own_backup::parts_of("not_interested.txt") == std::vector<std::string>({ own_backup::PART_PUT_AWAY }));
    CHECK(own_backup::parts_of("later.json").empty());   // every restore takes it
}

void test_partial()
{
    const std::string ids = "schema=1\n0100000000010000\n", settings = R"({"schema":1})";
    own_backup::Contents c;
    CHECK(own_backup::read(pack_of({ { "settings.json", settings } }), &c) == Status::Ok);
    CHECK(c.settings == settings && !c.wishlist && !c.put_away);
    CHECK(own_backup::read(pack_of({ { "wishlist.txt", ids } }), &c) == Status::Ok);
    CHECK(c.settings.empty() && c.wishlist && c.wishlist->size() == 1 && !c.put_away);
    CHECK(own_backup::read(pack_of({ { "not_interested.txt", "schema=1\n" } }), &c) == Status::Ok);
    CHECK(c.settings.empty() && !c.wishlist && c.put_away && c.put_away->empty());
    // A part that is there is still checked.
    CHECK(own_backup::read(pack_of({ { "wishlist.txt", "schema=2\n" } }), &c) == Status::Newer);
    CHECK(own_backup::read(pack_of({ { "settings.json", "[]" } }), &c) == Status::Damaged);
    CHECK(own_backup::read(pack_of({ { "settings.json", "" } }), &c) == Status::Damaged);
    // The screen lists what is there, nothing else.
    const std::vector<own_backup::Part> only = own_backup::parts(pack_of({ { "wishlist.txt", ids } }));
    CHECK(only.size() == 1 && only[0].entry == own_backup::WISHLIST && only[0].games == 1 && only[0].size == ids.size());
}
}   // namespace

int main()
{
    test_parts();
    test_round();
    test_left_out();
    test_into();
    test_models();
    test_refused();
    test_parts_of();
    test_partial();
    test_chosen();
    return CHECK_DONE("own_backup");
}
