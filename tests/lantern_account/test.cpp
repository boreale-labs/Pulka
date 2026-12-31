// source/lantern_app/account.cpp over a scripted server: what it says of
// itself, the account with and without the right to read it, a server that has
// none, and when signing in again is worth offering, for the account and for
// its messages (which the kit reads: tests/server_messages there).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <algorithm>
#include <functional>
#include <map>

#include "check.h"
#include "lantern_app/account.hpp"
#include "lantern_app/fetch.hpp"
#include "lantern_kit/memory_store.hpp"

using namespace lantern_app;
using namespace lantern_kit;
using server_space::Got;

namespace
{
constexpr const char* HOST = "https://shelf.example.org";

struct Script
{
    std::string account = "1";   // features.account
    std::string state = "active";
    std::string scopes = R"("library","account")";                // of the token
    std::string account_scopes = R"("library","account")";       // of the account
    std::string messages = "0";  // features.messages
    int         days = 30;
    bool        down = false;
    std::string suspension;   // the handshake's `account.suspension`, with its comma
    std::map<std::string, uint16_t> fails;   // the status of a route, by its end
};

struct Net final : lantern::Transport
{
    Script                   s;
    std::vector<std::string> asked;    // "DELETE /account/devices/current"
    std::vector<std::string> bearer;   // of each, "" without one

    static lantern::Result<void> say(lantern::ResponseHandler& h, uint16_t status, const std::string& body)
    {
        if (!h.on_status(status) || !h.on_header("Content-Type", status < 400 ? "application/json" : "application/problem+json")) return {};
        if (!body.empty()) (void)h.on_body({ reinterpret_cast<const std::byte*>(body.data()), body.size() });
        return {};
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        if (s.down) return lantern::fail(lantern::Category::transport, "connection refused");
        std::string token;
        for (const auto& header : r.headers)
            if (header.name == "Authorization") token = std::string(header.value);
        std::string path(r.url.substr(std::string_view(HOST).size()));
        if (path == "/.well-known/lantern") {
            const bool mine = !token.empty();
            return say(h, 200, R"({"schema":1,"uid":"u-1","name":"Living room shelf","base":"/api/lantern","versions":[1],"platforms":["switch"],
              "software":{"name":"ExampleShelf","version":"2.7.0"},
              "about":{"provider":"Camille","text":"The family's shelf.","website":{"url":"https://example.org","external":true},"account_url":"https://shelf.example.org/account"},
              "account":{"name":"lea","state":")" + (mine ? s.state : "anonymous") + R"(","scopes":[)" + (mine ? s.scopes : "") + R"(],"rating_cap":{"age":12})" + (mine ? s.suspension : "") + R"(},
              "limits":{"page_size":200,"message_size":600,"activity_days":)" + std::to_string(s.days) + R"(},
              "features":{"library":1,"pairing":1,"signatures":1,"account":)" + (mine && s.state == "active" ? s.account : "0") + ",\"messages\":" + (mine ? s.messages : "0") + "}}");
        }
        path = path.substr(std::string_view("/api/lantern/v1").size());
        path = path.substr(0, path.find('?'));
        asked.push_back((r.method == lantern::Method::delete_ ? "DELETE " : r.method == lantern::Method::post ? "POST " : "GET ") + path);
        bearer.push_back(token);
        if (const auto it = s.fails.find(path); it != s.fails.end())
            return say(h, it->second, "{\"status\":" + std::to_string(it->second) + (it->second == 401 ? R"(,"code":"unauthorized"})" : "}"));
        if (r.method == lantern::Method::delete_) return say(h, 204, "");
        if (path == "/apps") return say(h, 200, R"({"schema":1,"items":[],"next":null})");
        const std::string device = R"({"id":"d_1","device":"Living room","current":true,"app":{"name":"Pulka","version":"1.2.0"},"scopes":[)" + s.scopes
                                   + R"(],"bound":true,"created":"2026-11-02T09:12:03Z","last_used":"2026-12-21T20:03:00Z","rating_cap":{"age":12}})";
        const bool reads = s.scopes.find("account") != std::string::npos;
        if (path == "/account")
            return say(h, 200, R"({"schema":1,"name":"lea","state":"active","created":"2026-10-30T18:00:00Z",)"
                                   + (reads ? "\"scopes\":[" + s.account_scopes + "]," : "") + "\"device\":" + device + R"(,"totals":{"saves":14}})");
        if (path == "/account/devices") return say(h, 200, R"({"schema":1,"items":[)" + device + R"(],"total":1,"next":null})");
        if (path == "/account/activity")
            return say(h, 200, R"({"schema":1,"next":null,"items":[
              {"id":"a4","kind":"download","time":"2026-12-21T20:03:00Z","device":"Living room","platform":"switch","title_id":"0100ABCD00010000","name":"Tide Runner"},
              {"id":"a3","kind":"download","time":"2026-12-21T20:02:00Z","device":"Living room","platform":"switch","title_id":"0100ABCD00020000"},
              {"id":"a2","kind":"danced","time":"2026-12-21T20:01:00Z","device":"Living room"},
              {"id":"a1","kind":"signed_in","time":"2026-12-21T19:58:00Z","device":"Living room"}]})");
        return say(h, 404, R"({"status":404})");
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

struct World
{
    Net                  net;
    Random               random;
    FixedClock           clock;
    MemoryStore          store;
    lantern::ServerTrust trust;
    Env                  env{ net, trust, random, clock, "Pulka/test", "switch", "" };
    Server               server;

    World()
    {
        server.id = "a1";
        server.wan_url = HOST;
        server.uid = "u-1";
        store.held.emplace();
        store.held->token = "et_fictional";
    }
    server_space::AccountReply account() { return read_account(server, env, store); }
};

void test_server()
{
    World w;
    const ServerReply r = read_server(w.server, w.env, w.store);
    CHECK(r.got == Got::OK && r.server.name == "Living room shelf" && r.server.address == "shelf.example.org");
    CHECK(r.server.provider == "Camille" && r.server.software == "ExampleShelf 2.7.0" && r.server.website == "https://example.org");
    CHECK(r.server.account_url == "https://shelf.example.org/account" && r.server.logo.empty() && !r.server.key_checked);
    w.net.s.down = true;
    CHECK(read_server(w.server, w.env, w.store).got == Got::UNREACHABLE);
}

// A suspended access: why and until when reach the screens of the server and of the account.
void test_suspended()
{
    World w;
    w.net.s.state      = "frozen";
    w.net.s.suspension = R"(,"suspension":{"of":"account","reason":"Closed for a while.","until":"2027-01-05T13:00:00Z"})";
    const ServerReply server = read_server(w.server, w.env, w.store);
    CHECK(server.got == Got::SUSPENDED && server.suspension.reason == "Closed for a while.");
    CHECK(server.suspension.until == 1'799'154'000);
    const server_space::AccountReply account = w.account();
    CHECK(account.got == Got::SUSPENDED && account.suspension.reason == "Closed for a while.");
}

void test_account()
{
    World w;
    const auto r = w.account();
    CHECK(r.got == Got::OK && r.account.name == "lea" && r.account.max_age == 12 && r.account.saves == 14 && r.account.requests == -1);
    CHECK(r.account.since == 1793383200 && !r.account.limited && r.account.activity_days == 30);
    if (!CHECK(r.account.devices && r.account.devices->size() == 1 && r.account.activity)) return;
    CHECK(r.account.devices->front().current && r.account.devices->front().app == "Pulka");
    // The kind it does not know is skipped; a game without a name keeps its id.
    if (!CHECK(r.account.activity->size() == 3)) return;
    CHECK((*r.account.activity)[0].subject == "Tide Runner" && (*r.account.activity)[1].subject == "0100ABCD00020000");
    CHECK((*r.account.activity)[2].kind == server_space::Activity::Kind::SIGNED_IN && (*r.account.activity)[2].subject == "Living room");

    // The server keeps no activity: not an empty list.
    w.net.s.days = 0;
    CHECK(!w.account().account.activity && w.account().account.devices);
    // A list that fails takes nothing else away.
    w.net.s.days = 30;
    w.net.s.fails["/account/devices"] = 500;
    const auto part = w.account();
    CHECK(part.got == Got::OK && !part.account.devices && part.account.activity);
}

// An access of before Pulka asked for the account: said, with no list asked
// for; not when it asked and the server refused, nor on a server without one.
// An access another Boréale app's earlier version asked for, shared since: no
// games with it, so the console signs in again. Not when it did ask.
void test_without_the_games()
{
    World w;
    w.net.s.scopes = R"("account","app_backups")";
    w.server.asked = { "account", "app_backups" };
    CHECK(fetch(w.server, w.env, w.store).status == lantern_kit::Status::NotPaired);
    w.server.asked.push_back("library");
    CHECK(fetch(w.server, w.env, w.store).status != lantern_kit::Status::NotPaired);
}

void test_limited()
{
    World w;
    w.net.s.scopes = R"("library")";
    auto r = w.account();
    CHECK(r.got == Got::OK && r.account.limited && !r.account.devices && !r.account.activity);
    CHECK(w.net.asked == std::vector<std::string>{ "GET /account" });
    CHECK(std::ranges::find(r.account.missing, "account") != r.account.missing.end());
    CHECK(fetch(w.server, w.env, w.store).account_again);
    Connected c = connect(w.server, w.env, w.store);
    if (!CHECK(c.client.has_value())) return;
    CHECK(may_gain_account(w.server, *c.client));
    w.server.asked = { "library", "account" };
    CHECK(!may_gain_account(w.server, *c.client) && !w.account().account.limited);
    CHECK(!fetch(w.server, w.env, w.store).account_again);

    w.server.asked.clear();
    w.net.s.account = "0";
    w.net.asked.clear();
    r = w.account();
    CHECK(r.got == Got::OK && r.account.name == "lea" && r.account.max_age == 12 && !r.account.limited && w.net.asked.empty());

    // The account was given more since: signing in again would show it.
    World more;
    more.server.asked = { "library", "account" };
    more.net.s.account_scopes = R"("library","account","messages")";
    CHECK(more.account().account.limited);
    more.net.s.account_scopes = R"("library","account")";
    CHECK(!more.account().account.limited);
    more.net.s.account_scopes = R"("library","account","saves")";
    r = more.account();
    CHECK(r.account.limited && r.account.missing == std::vector<std::string>{ "saves" });
}

void test_errors()
{
    World w;
    w.net.s.fails["/account"] = 401;
    CHECK(w.account().got == Got::SIGNED_OUT);
    w.net.s.fails["/account"] = 403;
    CHECK(w.account().got == Got::NOT_ALLOWED);
    w.net.s.fails["/account"] = 503;
    CHECK(w.account().got == Got::UNREACHABLE);
    w.net.s.fails["/account"] = 500;
    CHECK(w.account().got == Got::FAILED);
    w.net.s.down = true;
    CHECK(w.account().got == Got::UNREACHABLE);
    w.net.s.down = false;
    w.store.held.reset();
    CHECK(w.account().got == Got::SIGNED_OUT);
}

void test_clear()
{
    World       w;
    std::string why;
    CHECK(clear_activity(w.server, w.env, w.store, &why) && w.net.asked.back() == "DELETE /account/activity");
    w.net.s.fails["/account/activity"] = 500;
    CHECK(!clear_activity(w.server, w.env, w.store, &why) && !why.empty());
}

// Whether signing in again would give the messages, as the bell says it: the
// messages themselves are the kit's to read, not the catalogue's reading.
void test_messages_again()
{
    World w;
    w.net.s.messages = "1";
    w.net.s.scopes = w.net.s.account_scopes = R"("library","account","messages")";
    w.net.asked.clear();
    CHECK(fetch(w.server, w.env, w.store).status == Status::Ok && !fetch(w.server, w.env, w.store).messages_again);
    CHECK(std::ranges::count(w.net.asked, "GET /messages") == 0);

    // Not a right of this access: never asked for, then refused, then given to
    // the account since.
    w.net.s.scopes = w.net.s.account_scopes = R"("library","account")";
    CHECK(fetch(w.server, w.env, w.store).messages_again);
    w.server.asked = { "library", "account", "messages" };
    CHECK(!fetch(w.server, w.env, w.store).messages_again);
    w.net.s.account_scopes = R"("library","account","messages")";
    CHECK(fetch(w.server, w.env, w.store).messages_again);
    w.net.s.messages = "0";
    CHECK(!fetch(w.server, w.env, w.store).messages_again);
}
}   // namespace

int main()
{
    test_server();
    test_suspended();
    test_account();
    test_without_the_games();
    test_limited();
    test_errors();
    test_clear();
    test_messages_again();
    return CHECK_DONE("lantern account: the server's page, the account and its lists, when to sign in again passed");
}
