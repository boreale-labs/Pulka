// source/lantern_app/fetch.cpp, and the kit's session under it, over a scripted network: the address chosen
// (LAN, else WAN), a server not paired yet, a paired one read page by page
// (items and sections), another server answering at a known address.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <functional>
#include <map>

#include "check.h"
#include "temp_dir.hpp"
#include "lantern_app/fetch.hpp"
#include "lantern_kit/session.hpp"
#include "util/services.hpp"

using namespace lantern_app;
using namespace lantern_kit;

namespace
{
struct Reply
{
    uint16_t    status = 200;
    std::string body;
    bool        down = false;   // no connection at all
    bool        untrusted = false;   // a certificate no authority vouches for
};

struct Net final : lantern::Transport
{
    std::function<Reply(const std::string& url)> respond;
    std::vector<std::string>                     asked;
    std::vector<std::string>                     bearer;
    bool                                         with_token = false;   // the request being answered carries one

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        const std::string url(r.url);
        asked.push_back(url);
        with_token = false;
        for (const auto& hd : r.headers)
            if (hd.name == "Authorization") {
                bearer.push_back(std::string(hd.value));
                with_token = true;
            }
        const Reply a = respond(url);
        if (a.down) return lantern::fail(lantern::Category::transport, "connection refused");
        if (a.untrusted) return lantern::fail(lantern::Category::refused, "no CA the client trusts vouches for it");
        if (!h.on_status(a.status)) return {};
        if (!h.on_header("Content-Type", a.status < 400 ? "application/json" : "application/problem+json")) return {};
        const std::span<const std::byte> bytes(reinterpret_cast<const std::byte*>(a.body.data()), a.body.size());
        if (!h.on_body(bytes)) return {};
        return {};
    }
};

struct Random final : lantern::RandomSource
{
    lantern::Result<void> fill(std::span<std::uint8_t> out) override
    {
        for (size_t i = 0; i < out.size(); i++) out[i] = (uint8_t)(i * 31 + 7);
        return {};
    }
};

struct FixedClock final : lantern::Clock
{
    std::int64_t unix_seconds() override { return 1'800'000'000; }
};

struct Store final : lantern::CredentialStore
{
    std::map<std::string, lantern::Credentials> kept;
    lantern::Result<std::optional<lantern::Credentials>> load(std::string_view uid, lantern::Allocator) override
    {
        const auto it = kept.find(std::string(uid));
        if (it == kept.end()) return std::optional<lantern::Credentials>{};
        return std::optional<lantern::Credentials>{it->second};
    }
    lantern::Result<void> store(std::string_view uid, const lantern::Credentials& c) override { kept[std::string(uid)] = c; return {}; }
    lantern::Result<void> erase(std::string_view uid) override { kept.erase(std::string(uid)); return {}; }
};

std::string shake(const char* uid)
{
    return std::string(R"({"schema":1,"uid":")") + uid + R"(","name":"Living room shelf","base":"/api/lantern","versions":[1],
      "platforms":["switch"],"motd":"Welcome","account":{"state":"active","scopes":["library"]},
      "features":{"library":1,"titles":1,"changes":1,"sections":1,"homebrew":0,"saves":0,"cheats":0,"requests":0,"pairing":1}})";
}

std::string app_json(const char* id, const char* app_id, const char* type, int version, const char* name)
{
    return std::string(R"({"id":")") + id + R"(","platform":"switch","title_id":"0100ABCD00010000","app_id":")" + app_id
           + R"(","type":")" + type + R"(","version_code":)" + std::to_string(version) + R"(,"name":")" + name
           + R"(","size":4096,"format":"nsp","sha256":")" + std::string(64, 'a') + R"(","file":"/files/)" + id + R"(.nsp"})";
}

const std::string PAGE1 = R"({"schema":1,"items":[)" + app_json("a1", "0100ABCD00010000", "base", 0, "Tide Runner") + ","
                          + app_json("a2", "0100ABCD00010800", "update", 65536, "Tide Runner") + R"(],"next":"c2"})";
const std::string PAGE2 = R"({"schema":1,"items":[)" + app_json("a3", "0100ABCD00011001", "dlc", 0, "Tide Runner Pack") + R"(],"next":null})";
const std::string SECTIONS = R"({"schema":1,"sections":[{"id":"new","title":"New","apps":["a3","a1"]}]})";

const std::string TITLES = R"({"schema":1,"titles":[{"platform":"switch","title_id":"0100abcd00010000","language":"en","name":"Tide Runner",
  "publisher":"Example Games","release":"2024-03-08","updated":"2026-10-30T09:12:03.250Z","genres":["Adventure"],"icon":{"url":"/icons/a.jpg"}}],"unknown":[]})";

Reply lantern_server(const std::string& url, const char* uid, const std::string& host)
{
    if (url.find(host) == std::string::npos) return {404, "", true};
    if (url.ends_with("/.well-known/lantern")) return {200, shake(uid)};
    if (url.find("/v1/apps?") != std::string::npos) return {200, url.find("cursor=c2") != std::string::npos ? PAGE2 : PAGE1};
    if (url.ends_with("/v1/sections")) return {200, SECTIONS};
    if (url.find("/v1/titles?ids=0100abcd00010000") != std::string::npos) return {200, TITLES};
    return {404, R"({"status":404})"};
}

struct World
{
    Net         net;
    Random      random;
    FixedClock  clock;
    Store       store;
    lantern::ServerTrust trust;
    Env env{ net, trust, random, clock, "Pulka/test", "switch", "" };
};

Server server(const char* lan, const char* wan, const char* uid)
{
    Server s;
    s.id = "0123456789abcdef";
    s.name = "Shelf";
    s.lan_url = lan;
    s.wan_url = wan;
    s.uid = uid;
    return s;
}

void test_choose()
{
    World w;
    w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "wan.example.org"); };
    // The LAN address does not answer: the WAN one.
    CHECK(choose(server("https://192.168.1.5:8443", "https://wan.example.org", "u-1"), w.env, w.store) == "https://wan.example.org");
    w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "192.168.1.5"); };
    CHECK(choose(server("https://192.168.1.5:8443/", "https://wan.example.org", "u-1"), w.env, w.store) == "https://192.168.1.5:8443");
}

void test_not_paired()
{
    World w;
    w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "wan.example.org"); };
    const Fetched f = fetch(server("", "https://wan.example.org", ""), w.env, w.store);
    CHECK(f.status == Status::NotPaired && f.name == "Living room shelf" && f.uid == "u-1");
    CHECK(f.catalog.items.empty());
}

// A server with a certificate of its own, never signed in to: asked to sign
// in on the local network, where the screen shows its key; an error elsewhere,
// and for a server already signed in to (another key than the one kept).
void test_untrusted()
{
    World w;
    w.net.respond = [](const std::string&) { return Reply{ 200, "", false, true }; };
    CHECK(fetch(server("https://192.168.1.5:8443", "", ""), w.env, w.store).status == Status::NotPaired);
    CHECK(fetch(server("", "https://wan.example.org", ""), w.env, w.store).status == Status::Failed);
    CHECK(fetch(server("https://192.168.1.5:8443", "", "u-1"), w.env, w.store).status == Status::Failed);
    w.net.respond = [](const std::string&) { return Reply{ 404, "", true }; };
    CHECK(fetch(server("https://192.168.1.5:8443", "", ""), w.env, w.store).status == Status::Failed);
}

void test_paired()
{
    World w;
    w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "wan.example.org"); };
    lantern::Credentials c;
    c.token = "et_fictional";
    w.store.kept["u-1"] = c;
    const Fetched f = fetch(server("", "https://wan.example.org", "u-1"), w.env, w.store);
    CHECK(f.status == Status::Ok && !f.on_lan && f.endpoint == "https://wan.example.org");
    CHECK(f.catalog.items.size() == 3 && f.catalog.motd == "Welcome");
    CHECK(f.catalog.items[1].kind == library::Kind::Update && f.catalog.items[1].version == 65536);
    CHECK(f.catalog.items[0].url == "https://wan.example.org/files/a1.nsp");
    CHECK(f.catalog.sections.size() == 1 && f.catalog.sections[0].items == std::vector<size_t>({ 2, 0 }));
    CHECK(!w.net.bearer.empty() && w.net.bearer.back() == "Bearer et_fictional");
    // The sheet of the game, asked once for its three items; its icon on all.
    CHECK(f.titles.size() == 1 && f.titles[0].base == 0x0100ABCD00010000ULL && f.titles[0].facts.publisher == "Example Games");
    CHECK(f.titles[0].facts.release_date == 20240308 && f.catalog.items[0].icon_url == "https://wan.example.org/icons/a.jpg");
}

// What the person turned off is neither asked nor shown (SPEC.md § 5.12), and what was read before loses it too.
void test_switched_off()
{
    const TempDir tmp("switches", TempDir::Enter);   // services.json goes to its data folder
    World w;
    w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "wan.example.org"); };
    lantern::Credentials c;
    c.token = "et_fictional";
    w.store.kept["u-1"] = c;
    const Server s = server("", "https://wan.example.org", "u-1");
    Fetched      before = fetch(s, w.env, w.store);
    std::string  why;
    CHECK(services::turn("u-1", services::Extra::GAMES, false, &why));
    w.net.asked.clear();
    const Fetched f = fetch(s, w.env, w.store);
    CHECK(f.status == Status::Ok && f.games_off && !f.no_library);
    CHECK(f.catalog.items.empty() && f.catalog.sections.empty() && f.titles.empty());
    for (const std::string& url : w.net.asked) CHECK(url.find("/v1/apps") == std::string::npos && url.find("/v1/titles") == std::string::npos);
    apply_switches(before, services::load("u-1").off);
    CHECK(before.games_off && before.catalog.items.empty() && before.titles.empty());
    CHECK(!may_go_without("u-1") && may_go_without("u-2"));
    CHECK(services::turn("u-1", services::Extra::GAMES, true, &why));
    CHECK(fetch(s, w.env, w.store).catalog.items.size() == 3 && may_go_without("u-1"));
}

// The server started again between two pages and does not know the next one any more: read from the start, once.
void test_pages_lost()
{
    for (const uint16_t how : { 400, 410 }) {
        for (const bool for_ever : { false, true }) {
            World w;
            int   refused = 0, first = 0;
            w.net.respond = [&](const std::string& url) {
                first += url.find("/v1/apps?") != std::string::npos && url.find("cursor=") == std::string::npos;
                if (url.find("cursor=c2") != std::string::npos && (for_ever || !refused)) {
                    refused++;
                    return Reply{ how, "{\"status\":" + std::to_string(how) + "}" };
                }
                return lantern_server(url, "u-1", "wan.example.org");
            };
            lantern::Credentials c;
            c.token = "et_fictional";
            w.store.kept["u-1"] = c;
            const Fetched f = fetch(server("", "https://wan.example.org", "u-1"), w.env, w.store);
            CHECK(first == 2 && refused == (for_ever ? 2 : 1));
            CHECK(for_ever ? f.status == Status::Failed : f.status == Status::Ok && f.catalog.items.size() == 3 && f.catalog.motd == "Welcome");
            CHECK(for_ever || (f.catalog.sections.size() == 1 && f.catalog.sections[0].items == std::vector<size_t>({ 2, 0 })));
        }
    }
}

// A token the server no longer takes (revoked there): the session is closed,
// not a mere failure; a clock it disagrees with is one.
void test_closed()
{
    for (const char* code : { "unauthorized", "signature_required", "signature_expired" }) {
        World w;
        w.net.respond = [code](const std::string& url) -> Reply {
            if (url.find("/v1/apps?") != std::string::npos) return {401, std::string(R"({"schema":1,"type":"about:blank","title":"Unauthorized","status":401,"code":")") + code + "\"}"};
            return lantern_server(url, "u-1", "wan.example.org");
        };
        lantern::Credentials c;
        c.token = "et_fictional";
        w.store.kept["u-1"] = c;
        const Fetched f = fetch(server("", "https://wan.example.org", "u-1"), w.env, w.store);
        const bool    clock = std::string(code) == "signature_expired";
        CHECK(f.status == (clock ? Status::Failed : Status::Closed));
        CHECK((f.why.find("sign in again") == std::string::npos) == clock);
    }
}

// A private server offers nothing to who is not signed in (SPEC.md § 4.2): its
// handshake is read again with the token; revoked there, the token gets a 401
// from the handshake; a frozen account is said so.
void test_private_server()
{
    const std::string open = R"("account":{"state":"active","scopes":["library"]})";
    for (const std::string how : { "taken", "revoked", "frozen" }) {
        World w;
        w.net.respond = [&](const std::string& url) -> Reply {
            if (!url.ends_with("/.well-known/lantern")) return lantern_server(url, "u-1", "wan.example.org");
            if (w.net.with_token && how == "revoked")
                return {401, R"({"schema":1,"type":"about:blank","title":"Unauthorized","status":401,"code":"unauthorized"})"};
            std::string doc = shake("u-1");
            if (!w.net.with_token || how == "frozen") {
                doc.replace(doc.find(open), open.size(), R"("account":{"state":")" + std::string(w.net.with_token ? "frozen" : "anonymous") + R"(","scopes":[]})");
                for (const char* family : { "library", "titles", "changes", "sections" }) {
                    const std::string on = std::string("\"") + family + "\":1";
                    doc.replace(doc.find(on), on.size(), std::string("\"") + family + "\":0");
                }
            }
            return {200, doc};
        };
        lantern::Credentials c;
        c.token = "et_fictional";
        w.store.kept["u-1"] = c;
        const Fetched f = fetch(server("", "https://wan.example.org", "u-1"), w.env, w.store);
        CHECK(f.status == (how == "taken" ? Status::Ok : how == "revoked" ? Status::Closed : Status::Failed));
        CHECK(f.catalog.items.empty() == (how != "taken"));
        CHECK(how != "frozen" || f.why.find("suspended") != std::string::npos);
    }
}

void test_other_server()
{
    World w;
    w.net.respond = [](const std::string& url) { return lantern_server(url, "someone-else", "wan.example.org"); };
    lantern::Credentials c;
    c.token = "et_fictional";
    w.store.kept["u-1"] = c;
    const Fetched f = fetch(server("", "https://wan.example.org", "u-1"), w.env, w.store);
    CHECK(f.status == Status::Failed && f.why.find("another server") != std::string::npos);
    CHECK(w.net.bearer.empty());   // the token was never sent to it
}

void test_down_and_no_address()
{
    World w;
    w.net.respond = [](const std::string&) { return Reply{0, "", true}; };
    CHECK(fetch(server("", "https://wan.example.org", "u-1"), w.env, w.store).status == Status::Failed);
    Server s = server("", "", "u-1");
    CHECK(fetch(s, w.env, w.store).why == "the server has no https:// address");
}

// A saved LAN address that no longer answers: the server of the same uid asked for on the network,
// its new address used (and told as the LAN one); not asked when the saved one answers, nor for a
// server without a uid; one found with another uid is refused as ever.
void test_relocated()
{
    lantern::Credentials c;
    c.token = "et_fictional";
    {
        World w;
        w.store.kept["u-1"] = c;
        w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "192.168.1.9"); };
        int asked = 0;
        w.env.relocate = [&](const std::string& uid) { asked++; return uid == "u-1" ? std::string("https://192.168.1.9:8443/") : std::string(); };
        const Fetched f = fetch(server("https://192.168.1.5:8443", "", "u-1"), w.env, w.store);
        CHECK(f.status == Status::Ok && f.on_lan && f.endpoint == "https://192.168.1.9:8443" && asked == 1);
        CHECK(f.catalog.items.size() == 3 && f.catalog.items[0].url == "https://192.168.1.9:8443/files/a1.nsp");
    }
    {
        World w;   // the saved address answers: nobody is asked
        w.store.kept["u-1"] = c;
        w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "192.168.1.5"); };
        int asked = 0;
        w.env.relocate = [&](const std::string&) { asked++; return std::string("https://192.168.1.9:8443"); };
        CHECK(fetch(server("https://192.168.1.5:8443", "", "u-1"), w.env, w.store).status == Status::Ok && asked == 0);
    }
    {
        World w;   // no uid to look for, or nothing found: the failure stays
        w.net.respond = [](const std::string& url) { return lantern_server(url, "u-1", "192.168.1.9"); };
        int asked = 0;
        w.env.relocate = [&](const std::string&) { asked++; return std::string(); };
        CHECK(fetch(server("https://192.168.1.5:8443", "", "u-1"), w.env, w.store).status == Status::Failed && asked == 1);
        w.env.relocate = [&](const std::string&) { asked++; return std::string("https://192.168.1.9:8443"); };
        CHECK(fetch(server("https://192.168.1.5:8443", "", ""), w.env, w.store).status == Status::Failed && asked == 1);
    }
    {
        World w;   // the address found is another server's: refused, the token never sent
        w.store.kept["u-1"] = c;
        w.net.respond = [](const std::string& url) { return lantern_server(url, "someone-else", "192.168.1.9"); };
        w.env.relocate = [&](const std::string&) { return std::string("https://192.168.1.9:8443"); };
        const Fetched f = fetch(server("https://192.168.1.5:8443", "", "u-1"), w.env, w.store);
        CHECK(f.status == Status::Failed && w.net.bearer.empty());
    }
}
}   // namespace

int main()
{
    test_choose();
    test_not_paired();
    test_untrusted();
    test_private_server();
    test_paired();
    test_switched_off();
    test_pages_lost();
    test_closed();
    test_other_server();
    test_down_and_no_address();
    test_relocated();
    return CHECK_DONE("lantern session: address choice, not paired, paged apps and sections, a session closed, another server refused, a server found again by uid passed");
}
