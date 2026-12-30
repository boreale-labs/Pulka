// source/lantern_app/kept_catalogue.cpp: a server's catalogue kept on the card
// for a maintenance, read back as it was; another server's, a damaged file, a
// newer one and the keys this build does not know; the permit of its games
// kept in it, taken back, another server's, of a newer form.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "lantern_app/kept_catalogue.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

#include <aurore/extern/nlohmann/json.hpp>

using namespace lantern_app;
using nlohmann::json;

namespace
{
Fetched shelf()
{
    Fetched f;
    f.status   = lantern_kit::Status::Ok;
    f.uid      = "u-1";
    f.name     = "Shelf";
    f.endpoint = "https://shelf.example.org";
    f.on_lan   = true;
    f.saves    = true;
    library::Item game;
    game.name           = "Lighthouse Keepers";
    game.url            = "https://shelf.example.org/files/a.nsz";
    game.size           = 5'000'000'000;
    game.title_id       = 0x0100000000010000ull;
    game.kind           = library::kind_of(game.title_id);
    game.sha256         = std::string(64, 'a');
    game.format         = "nsz";
    game.chunks         = library::ChunkList{ "https://shelf.example.org/chunks/a", 90'000, std::string(64, 'c') };
    library::Item update = game;
    update.url          = "https://shelf.example.org/files/b.nsz";
    update.title_id     = 0x0100000000010800ull;
    update.kind         = library::kind_of(update.title_id);
    update.version      = 65536;
    update.has_version  = true;
    update.version_name = "1.1.0";
    update.chunks.reset();   // not every file has them
    f.catalog.items     = { game, update };
    f.catalog.sections  = { { "all", "All", { 0, 1 }, "", "" }, { "played", "Most played", { 1 }, "most-played", "2026-12-21" } };
    f.catalog.motd      = "Welcome";
    library::Sheet& sheet = f.catalog.sheets[game.title_id];
    sheet.banner_url  = "https://shelf.example.org/banners/a.jpg";
    sheet.summary     = "A short text.";
    sheet.description = "A long one.";
    sheet.screenshots = { "https://shelf.example.org/shots/a1.jpg" };
    sheet.scores      = { { "OpenCritic", false, 81, 0 }, { "Steam", true, 92, 1200 } };
    sheet.popularity  = library::Popularity{ 40, 25 };
    sheet.similar     = { 0x0100000000020000ull };
    sheet.also_on     = { { "Steam", "https://store.example.org/app/1" }, { "Elsewhere", "" } };
    sheet.credits     = { { "summary", "Wikipedia", "https://wiki.example.org/wiki/Keepers", "CC-BY-SA-4.0" } };
    return f;
}

bool same(const Fetched& a, const Fetched& b)
{
    return kept_to_json(a) == kept_to_json(b);
}

void test_round()
{
    const Fetched f    = shelf();
    const auto    back = kept_from_json(kept_to_json(f));
    REQUIRE(back);
    CHECK(back->status == lantern_kit::Status::Ok && back->uid == "u-1" && back->name == "Shelf" && back->endpoint == f.endpoint && back->saves);
    REQUIRE(back->catalog.items.size() == 2);
    const library::Item& u = back->catalog.items[1];
    CHECK(u.url == f.catalog.items[1].url && u.title_id == 0x0100000000010800ull && u.version == 65536 && u.has_version && u.version_name == "1.1.0" &&
          u.sha256 == std::string(64, 'a') && u.size == 5'000'000'000 && u.kind == f.catalog.items[1].kind && u.format == "nsz");
    CHECK(back->catalog.items[0].chunks == f.catalog.items[0].chunks && !u.chunks);
    REQUIRE(back->catalog.sections.size() == 2);
    CHECK(back->catalog.sections[1].items == std::vector<size_t>{ 1 } && back->catalog.sections[1].kind == "most-played");
    CHECK(back->catalog.motd == "Welcome" && same(f, *back));
    CHECK(back->catalog.sheets == f.catalog.sheets);
}

void test_damaged()
{
    CHECK(!kept_from_json("") && !kept_from_json("[]") && !kept_from_json("{") && !kept_from_json("{}"));
    // Chunks that are not at an https:// address, or whose own size or hash is missing: a file without them.
    for (const char* key : { "url", "size", "sha256" }) {
        json k = json::parse(kept_to_json(shelf()));
        for (auto& i : k["items"])
            if (i.contains("chunks")) i["chunks"][key] = "http://x";
        const auto f = kept_from_json(k.dump());
        CHECK(f && f->catalog.items.size() == 2 && !f->catalog.items[0].chunks);
    }
    // A section that points past the items, values of another type.
    json j = json::parse(kept_to_json(shelf()));
    for (auto& [key, value] : j.items())
        if (key == "sections")
            for (auto& s : value) s["items"] = json::array({ 0, 77, -3, "x" });
    if (const auto f = kept_from_json(j.dump()))
        for (const auto& s : f->catalog.sections)
            for (const size_t at : s.items) CHECK(at < f->catalog.items.size());
}

void test_schema()
{
    json j       = json::parse(kept_to_json(shelf()));
    j["later"]   = { { "a", 1 } };
    const auto f = kept_from_json(j.dump());   // a key it does not know changes nothing
    REQUIRE(f);
    CHECK(json::parse(kept_to_json(*f, j.dump()))["later"] == j["later"]);
    j["schema"] = KEPT_SCHEMA + 1;
    CHECK(!kept_from_json(j.dump()));
}

void test_files()
{
    TempDir tmp("lantern_kept", TempDir::Enter);
    CHECK(!kept_catalogue("one", "u-1"));
    CHECK(keep_catalogue("one", shelf()).empty() && keep_catalogue("two", shelf()).empty());
    CHECK(kept_catalogue("one", "u-1") && !kept_catalogue("one", "u-2"));   // another server at that address since
    drop_other_catalogues({ "one" });
    CHECK(kept_catalogue("one", "u-1") && !kept_catalogue("two", "u-1"));
    CHECK(!keep_catalogue("../one", shelf()).empty());   // never outside its folder

    // A newer build's: absent, and left as it is.
    json j      = json::parse(kept_to_json(shelf()));
    j["schema"] = KEPT_SCHEMA + 1;
    CHECK(paths::atomic_write(kept_file("one"), j.dump()));
    CHECK(!kept_catalogue("one", "u-1") && !keep_catalogue("one", shelf()).empty());
    std::string text;
    CHECK(paths::read_file(kept_file("one"), text) && text == j.dump());
    drop_catalogue("one");
    CHECK(!paths::read_file(kept_file("one"), text));
}
lantern::KeySeed seed(std::uint8_t with)
{
    lantern::KeySeed s{};
    s.fill(with);
    return s;
}

constexpr const char *UID = "11111111-2222-4333-8444-555555555555", *OTHER = "11111111-2222-4333-8444-666666666666";

// What the server `uid` gave this console for the two games.
std::shared_ptr<const lantern::KeptPermit> permit_of(const std::string& uid)
{
    auto p = std::make_shared<lantern::KeptPermit>();
    p->uid = uid;
    p->key = lantern::ed25519_public_key(seed(4));
    p->files.push_back(lantern::Sha256::of("a game"));
    lantern::PermitClaims c;
    std::string_view("account1").copy(c.account_text.data(), 8);
    c.account_size = 8;
    c.count = 1;
    c.iat = 1'000'000;
    c.exp = 1'086'400;
    c.key = lantern::DeviceKey::from_seed(seed(9)).public_key();
    c.root = lantern::files_root(p->files);
    p->permit = *lantern::sign_permit(seed(4), uid, c);
    p->claims = c;
    p->asked = 1'000'000;
    lantern::OfflineMirror m;
    m.url = "https://north.example.net/lantern";
    p->mirrors.push_back(std::move(m));
    return p;
}

void test_permit()
{
    TempDir tmp("lantern_permit", TempDir::Enter);
    Fetched f = shelf();
    CHECK(!json::parse(kept_to_json(f)).contains("permit") && !kept_from_json(kept_to_json(f))->permit);   // none: no key
    f.uid = UID;
    f.permit = permit_of(UID);
    const auto back = kept_from_json(kept_to_json(f));
    REQUIRE(back && back->permit);
    CHECK(std::string_view(back->permit->permit) == std::string_view(f.permit->permit) && back->permit->files.size() == 1 && back->permit->mirrors.size() == 1);

    // Known once kept; that of another server than the one asked about is not given.
    CHECK(!known_permit("p1") && keep_catalogue("p1", f).empty() && known_permit("p1"));
    CHECK(kept_permit("p1", UID) && !kept_permit("p1", OTHER));
    // Taken back: gone from the card too, the games stay.
    drop_permit("p1");
    CHECK(!known_permit("p1") && !kept_permit("p1", UID));
    CHECK(kept_catalogue("p1", UID) && !kept_catalogue("p1", UID)->permit);
    Fetched none = f;
    none.permit.reset();
    // The server gives none any more: neither does the file.
    CHECK(keep_catalogue("p1", f).empty() && keep_catalogue("p1", none).empty() && !kept_catalogue("p1", UID)->permit);
    // First asked in this run: read off the card.
    CHECK(paths::atomic_write(kept_file("p2"), kept_to_json(f)));
    CHECK(!known_permit("p2") && kept_permit("p2", UID) && known_permit("p2"));
    drop_catalogue("p2");
    CHECK(!known_permit("p2"));

    // Another server's in this one's file, a damaged one: the catalogue without it.
    json j = json::parse(kept_to_json(f));
    j["uid"] = OTHER;
    CHECK(kept_from_json(j.dump()) && !kept_from_json(j.dump())->permit);
    for (const json& bad : { json("x"), json::object(), json::array() }) {
        j = json::parse(kept_to_json(f));
        j["permit"] = bad;
        CHECK(kept_from_json(j.dump()) && !kept_from_json(j.dump())->permit);
    }
    // A field it does not know changes nothing; a newer form is absent, and written over by nothing.
    j = json::parse(kept_to_json(f));
    j["permit"]["later"] = 1;
    CHECK(kept_from_json(j.dump())->permit);
    j["permit"]["schema"] = 2;
    CHECK(kept_from_json(j.dump()) && !kept_from_json(j.dump())->permit);
    CHECK(json::parse(kept_to_json(f, j.dump()))["permit"] == j["permit"]);
}
}   // namespace

int main()
{
    test_round();
    test_damaged();
    test_schema();
    test_files();
    test_permit();
    return CHECK_DONE("lantern kept: a catalogue kept and read back, another server's, damaged, newer, unknown keys, its permit passed");
}
