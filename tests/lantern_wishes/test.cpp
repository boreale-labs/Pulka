// source/lantern_app/wishes.cpp over a scripted server: nothing of the
// account's list asked for before the player agreed, the list read page after
// page then what changed in it, what changed here told with its time by the
// server's clock, a list deleted there never written back, the server's copy
// deleted when asked, and an access older than the list.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <map>

#include "check.h"
#include "lantern_app/wishes.hpp"
#include "lantern_kit/memory_store.hpp"

using namespace lantern_app;
using namespace lantern_kit;
using wish_book::Change;
using wish_book::Choice;
using Got = WishLook::Got;

namespace
{
constexpr const char* HOST = "https://shelf.example.org";
constexpr uint64_t    A = 0x0100ABCD00010000, B = 0x0100ABCD00020000, C = 0x0100ABCD00030000;
constexpr int64_t     NOW = 1'800'000'000;

struct Net final : lantern::Transport
{
    std::string scopes = R"("library","account","sync.read","sync.write")", account_scopes = scopes, offered = "1", generation = "g_1";
    bool        down = false;
    std::map<std::string, uint16_t> fails;   // the status of a request, by its start
    std::vector<std::string>        asked;   // "PATCH /sync/wishes {...}"

    static lantern::Result<void> say(lantern::ResponseHandler& h, uint16_t status, const std::string& body)
    {
        if (!h.on_status(status) || !h.on_header("Content-Type", status < 400 ? "application/json" : "application/problem+json")
            || !h.on_header("Date", "Fri, 15 Jan 2027 08:01:40 GMT"))   // 100 s ahead of the console
            return {};
        if (!body.empty()) (void)h.on_body({ reinterpret_cast<const std::byte*>(body.data()), body.size() });
        return {};
    }
    static std::string item(const std::string& id, const std::string& name, int rev)
    {
        return R"({"key":"switch/)" + id + R"(","value":{"platform":"switch","title_id":")" + id + R"(","name":")" + name
               + R"(","note":"kept there"},"updated":"2026-12-24T09:12:00.250Z","rev":)" + std::to_string(rev) + "}";
    }
    std::string list(const std::string& items, int rev, const std::string& next = "null") const
    {
        return R"({"schema":1,"collection":"wishes","generation":")" + generation + R"(","rev":)" + std::to_string(rev) + R"(,"next":)" + next + R"(,"items":[)" + items + "]}";
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        if (down) return lantern::fail(lantern::Category::transport, "connection refused");
        std::string token;
        for (const auto& header : r.headers)
            if (header.name == "Authorization") token = std::string(header.value);
        std::string path(r.url.substr(std::string_view(HOST).size()));
        if (path == "/.well-known/lantern") {
            const bool mine = !token.empty();
            return say(h, 200, R"({"schema":1,"uid":"u-1","name":"Living room shelf","base":"/api/lantern","versions":[1],"platforms":["switch"],
              "account":{"name":"lea","state":")" + std::string(mine ? "active" : "anonymous") + R"(","scopes":[)" + (mine ? scopes : "") + R"(]},
              "features":{"library":1,"pairing":1,"signatures":1,"account":)" + (mine ? "1" : "0") + ",\"sync\":" + (mine ? offered : "0") + "}}");
        }
        path = path.substr(std::string_view("/api/lantern/v1").size());
        const std::string how = r.method == lantern::Method::patch ? "PATCH " : r.method == lantern::Method::delete_ ? "DELETE " : r.method == lantern::Method::get ? "GET " : "? ";
        const std::string body(reinterpret_cast<const char*>(r.body.data()), r.body.size());
        asked.push_back(how + path + (body.empty() ? "" : " " + body));
        for (const auto& [start, status] : fails)
            if (asked.back().starts_with(start)) return say(h, status, "{\"status\":" + std::to_string(status) + (status == 409 ? ",\"code\":\"conflict\"" : status == 503 ? ",\"code\":\"maintenance\",\"schema\":1,\"title\":\"In maintenance\"" : "") + "}");
        if (path == "/account")
            return say(h, 200, R"({"schema":1,"name":"lea","state":"active","created":"2026-10-30T18:00:00Z","scopes":[)" + account_scopes
                                   + R"(],"device":{"id":"d_1","device":"Living room","current":true,"scopes":[)" + scopes + R"(],"app":{"name":"Pulka","version":"1.2.0"},"bound":true,"created":"2026-11-02T09:12:03Z","last_used":"2026-12-21T20:03:00Z"},"totals":{}})");
        if (how == "DELETE ") return say(h, 204, "");
        if (how == "PATCH ") return say(h, 200, list(item("0100ABCD00020000", "Starhop Voyage", 9) + R"(,{"key":"switch/0100ABCD00030000","deleted":true,"updated":"2026-12-24T09:12:00Z","rev":10})", 10));
        if (path.find("since=") != std::string::npos)
            return say(h, 200, list(R"({"key":"switch/0100ABCD00010000","deleted":true,"updated":"2026-12-24T10:12:00Z","rev":8})", 8));
        if (path.find("cursor=") != std::string::npos) return say(h, 200, list(item("0100ABCD00030000", "Moss and Lanterns", 6), 7));
        return say(h, 200, list(item("0100ABCD00010000", "Frostline Tales", 5) + "," + item("0100ABCD00010800", "An update", 5)
                                    + R"(,{"key":"ps5/PPSA00001","value":{"platform":"ps5","title_id":"PPSA00001"},"updated":"2026-12-24T09:12:00Z","rev":3})", 6, "\"p2\""));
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
    std::int64_t unix_seconds() override { return NOW; }
};

struct World
{
    Net                  net;
    Random               random;
    FixedClock           clock;
    MemoryStore          store;
    lantern::ServerTrust trust;
    Env                  env{ net, trust, random, clock, "Pulka/test", "switch", "" };
    Server               server;
    wish_book::Of        mine;

    World()
    {
        server.id = "a1", server.wan_url = HOST, server.uid = "u-1";
        store.held.emplace();
        store.held->token = "et_fictional";
        mine.agree({}, NOW * 1000);
    }
    WishLook look() { return look_at_wishes(server, mine, { { B, "Starhop Voyage" } }, env, store); }
};

void test_not_agreed()
{
    World w;
    w.mine = {};
    CHECK(w.look().got == Got::Yes && w.net.asked.empty());
    w.mine.refuse(false);
    CHECK(!w.look().read && w.net.asked.empty());
    w.mine.was_erased();
    CHECK(w.look().got == Got::Yes && w.net.asked.empty());
}

void test_whole()
{
    World          w;
    const WishLook l = w.look();
    CHECK(l.got == Got::Yes && l.read && l.whole && l.rev == 6 && l.generation == "g_1" && !l.gone);
    // Another platform's and an update's: left as they are there
    CHECK(l.said.size() == 2 && l.said[0].id == A && l.said[0].name == "Frostline Tales" && l.said[0].updated == 1'798'103'520'250);
    CHECK(l.said[1].id == C && w.net.asked.size() == 2);
}

void test_changes()
{
    World w;
    w.mine.generation = "g_1";
    w.mine.rev        = 6;
    w.mine.there      = { { A, "Frostline Tales" }, { C, "Moss and Lanterns" } };
    w.mine.change(B, true, NOW * 1000 + 5);
    w.mine.change(C, false, NOW * 1000 + 6);
    w.mine.change(A, false, NOW * 1000 + 7);   // taken off there too: nothing to say of it
    const WishLook l = w.look();
    CHECK(l.read && !l.whole && l.rev == 8 && l.said.size() == 1 && l.said[0].deleted && l.said[0].id == A);
    CHECK(w.net.asked.size() == 2 && w.net.asked[0].find("since=6") != std::string::npos);
    const std::string& told = w.net.asked[1];
    CHECK(told.starts_with("PATCH /sync/wishes") && told.find("\"g_1\"") != std::string::npos && told.find("switch/0100ABCD00010000") == std::string::npos);
    CHECK(told.find("Starhop Voyage") != std::string::npos && told.find("2027-01-15T08:01:40.005Z") != std::string::npos);
    CHECK(told.find("\"deleted\":true") != std::string::npos && told.find("2027-01-15T08:01:40.006Z") != std::string::npos);
    CHECK(l.done == w.mine.changes && l.kept.size() == 2 && l.kept[1].deleted);
    // Wished for on a page meanwhile, with a note: not written over
    World again;
    again.mine.change(A, true, 1);
    const WishLook m = again.look();
    CHECK(m.done == again.mine.changes && m.kept.empty() && again.net.asked.size() == 2);
}

void test_cut()
{
    World w;
    w.mine.change(B, true, 1);
    w.net.fails["PATCH"] = 503;
    WishLook l = w.look();
    CHECK(l.read && l.done.empty() && !l.gone && !l.full);
    CHECK(l.why.starts_with("maintenance:") && !w.mine.changes.empty());   // told once the maintenance is over
    w.net.fails["PATCH"] = 413;
    l = w.look();
    CHECK(l.read && l.done.empty() && l.full);
    w.net.fails = { { "GET /sync/wishes?since", 410 } };   // too long ago for the server
    w.mine.rev  = 1;
    l = w.look();
    CHECK(l.read && l.whole && l.said.size() == 2 && !l.done.empty());
    w.net.fails = { { "GET /sync/wishes?since", 400 } };   // a server put back as it was before: it never gave that one
    w.mine.rev  = 9;
    l = w.look();
    CHECK(l.read && l.whole && l.rev == 6 && l.said.size() == 2);
    w.net.fails = { { "GET /sync/wishes", 400 } };   // refused whatever is asked
    w.net.asked.clear();
    CHECK(!w.look().read && w.net.asked.size() == 2);
    w.net.fails = { { "GET /sync", 500 } };
    l = w.look();
    CHECK(l.got == Got::Yes && !l.read && l.done.empty() && !l.gone);
}

void test_deleted_there()
{
    World w;
    w.mine.generation = "g_1";
    w.mine.rev        = 6;
    w.mine.change(B, true, 1);
    w.net.generation = "g_2";
    WishLook l = w.look();
    CHECK(l.gone && !l.read && l.done.empty() && w.net.asked.size() == 1);   // nothing written back
    w.net.generation     = "g_1";
    w.net.fails["PATCH"] = 409;
    l = w.look();
    CHECK(l.gone && l.done.empty());
}

void test_erase()
{
    World w;
    w.mine.refuse(true);
    CHECK(w.look().erased && w.net.asked.size() == 1 && w.net.asked[0] == "DELETE /sync/wishes");
    w.net.fails["DELETE"] = 503;
    CHECK(!w.look().erased);
}

void test_not_there()
{
    World down;
    down.net.down = true;
    CHECK(down.look().got == Got::NoAnswer);
    World none;
    none.net.offered = "0";
    none.net.scopes = none.net.account_scopes = R"("library","account")";
    CHECK(none.look().got == Got::No);
    World old;   // signed in before Pulka asked for it
    old.net.offered = "0";
    old.net.scopes = R"("library","account")";
    CHECK(old.look().got == Got::Again);
}
}   // namespace

int main()
{
    test_not_agreed();
    test_whole();
    test_changes();
    test_cut();
    test_deleted_there();
    test_erase();
    test_not_there();
    return CHECK_DONE("lantern wishes: agreed first, pages, changes, times, a cut, deleted there, erased, older access passed");
}
