// action/download_sources.cpp over scripted servers: a package read from the job's server, then from another one at the
// byte where it failed, each asked with its own token and never told of the other; one set apart, in maintenance or
// removed not asked; what each gave and the time it took; a file fetched whole from several, then from one alone when
// what they gave does not match; one list of the file's chunks for all of them, two that say otherwise, one that nobody
// matches; the mirrors a server names, counted apart; a server away, from the start or cut in the middle, whose mirrors
// give the file by its permit: first, last, lying, without the file, turned down; back again; the setting off, a
// maintenance, a refusal, a permit that is over or of another file; two servers at once, and those that are not to be
// read beside another: set apart, with a line, with another list, asking to come back later, lying, slow.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <algorithm>
#include <atomic>
#include <ctime>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "action/download_sources.hpp"
#include "check.h"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_kit/maintenance.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

using namespace download_sources;
using install::RelaySource;

namespace
{
constexpr uint64_t SIZE = 5'000'000;

// A server, at https://<id>.example.org.
struct Server
{
    std::string           id, uid;
    std::atomic<uint64_t> lost_at{ UINT64_MAX };   // its connection breaks at that byte, for good
    std::atomic<int>      status{ 0 };             // what it answers instead of the bytes
    std::atomic<bool>     silent{ false };         // no answer to anything
    std::atomic<bool>     dies{ false };           // silent from then on, once its connection broke
    std::atomic<bool>     begun{ false };          // the start of the file was given
    std::atomic<bool>     full{ false };           // has this console wait in its line
    std::atomic<uint64_t> flips{ UINT64_MAX };     // sends another byte there
    std::string           index;                   // its list of the file's chunks ("": none)
    std::string           mirror;                  // the host of a mirror it names
    std::atomic<double>   rate{ 0 };               // bytes a second, all its connections together; 0: at once
    std::chrono::steady_clock::time_point free{};
    int                   files = 0;               // the requests for the file
    std::atomic<int>      busy_after{ INT32_MAX }; // asks to come back later after so many of them
    int                   asked = 0, wrong_token = 0, tells = 0;
    std::mutex            lock;
};
std::map<std::string, std::unique_ptr<Server>> s_servers;
std::string                                    s_body;
int                                            s_mirrored = 0, s_told_mirror = 0;   // asked of a mirror; with a token
// The mirrors a permit names, by their host: what they answer to it, 200 for the file.
struct Holder
{
    int status = 200;
    int asked = 0;
    bool lies = false;
};
std::map<std::string, Holder> s_holders;
std::mutex                    s_holders_lock;

constexpr size_t CHUNK = 512 << 10;

std::string hex_of(const lantern::Digest& d) { return std::string(lantern::to_hex(d).data(), 64); }

// A list of the file's chunks; the one at `wrong` with another hash.
std::string list_of(size_t wrong = SIZE_MAX, size_t chunk = CHUNK)
{
    std::string chunks;
    for (size_t at = 0; at < s_body.size(); at += chunk) {
        const auto  part = std::string_view(s_body).substr(at, chunk);
        std::string hash = hex_of(lantern::Sha256::of(part));
        if (at / chunk == wrong) hash = std::string(64, '0');
        chunks += (at ? ",[" : "[") + std::to_string(part.size()) + ",\"" + hash + "\"]";
    }
    return R"({"chunker":{"alg":"lantern-fixed-1","size":)" + std::to_string(chunk) + R"(},"chunks":[)" + chunks + R"(],"schema":1,"sha256":")" +
           hex_of(lantern::Sha256::of(s_body)) + R"(","size":)" + std::to_string(SIZE) + "}";
}

lantern::Ed25519Seed grant_seed()
{
    lantern::Ed25519Seed seed{};
    seed.fill(7);
    return seed;
}

std::string grant_of(const Server& s)
{
    const auto        sha = lantern::Sha256::of(s_body);
    const std::time_t until = std::time(nullptr) + 600;
    char              expires[32];
    std::strftime(expires, sizeof expires, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&until));
    return R"({"schema":1,"sha256":")" + hex_of(sha) + R"(","size":)" + std::to_string(SIZE) + R"(,"grant":")" +
           std::string(*lantern::make_grant(grant_seed(), s.uid, sha, SIZE, (std::int64_t)until)) + R"(","expires":")" + expires +
           R"(","sources":[{"url":"https://)" + s.mirror + R"(/blobs/a"}]})";
}

bool s_with_key = false;   // this console has a key of its own at the servers

lantern::KeySeed device_seed()
{
    lantern::KeySeed seed{};
    seed.fill(9);
    return seed;
}

struct Wire final : lantern::Transport
{
    static lantern::Result<void> document(lantern::ResponseHandler& h, const std::string& text)
    {
        if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
        return {};
    }
    static lantern::Result<void> part(lantern::ResponseHandler& h, const std::string& range, uint64_t lost, uint64_t flips)
    {
        if (range.empty()) {   // a small file, whole
            std::string all = s_body;
            if (flips < all.size()) all[flips] ^= 1;
            if (h.on_status(200)) (void)h.on_body(std::as_bytes(std::span(all)));
            return {};
        }
        char*          dash = nullptr;
        const uint64_t first = std::strtoull(range.c_str() + 6, &dash, 10), last = std::strtoull(dash + 1, nullptr, 10);
        if (first >= lost) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
        std::string bytes = s_body.substr((size_t)first, (size_t)(std::min(last + 1, lost) - first));
        if (first <= flips && flips < first + bytes.size()) bytes[flips - first] ^= 1;
        if (h.on_status(206) && h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(SIZE)))
            (void)h.on_body(std::as_bytes(std::span(bytes)));
        if (last >= lost) return lantern::fail(lantern::Category::transport, "the TLS connection broke, or timed out");
        return {};
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        const std::string url(r.url);
        if (url.starts_with("https://mirror-of-")) {
            static std::mutex     one;
            const std::lock_guard g(one);
            std::string           range;
            s_mirrored++;
            for (const auto& hd : r.headers) {
                if (hd.name == "Range") range = std::string(hd.value);
                if (hd.name == "Authorization" || std::string_view(hd.value).contains("token-of-")) s_told_mirror++;
            }
            return part(h, range, UINT64_MAX, UINT64_MAX);
        }
        if (const std::string host = url.substr(8, url.find('/', 8) - 8); s_holders.contains(host)) return holder(r, h, url, host);
        const std::string id = url.substr(8, url.find('.') - 8);
        const auto        it = s_servers.find(id);
        if (it == s_servers.end()) return lantern::fail(lantern::Category::transport, "could not resolve the host");
        Server&     s = *it->second;
        std::string range;
        {
            const std::lock_guard g(s.lock);
            s.asked++;
            for (const auto& hd : r.headers) {
                const std::string value(hd.value);
                if (hd.name == "Range") range = value;
                if (hd.name == "Authorization" && !value.contains("token-of-" + s.uid)) s.wrong_token++;
                for (const auto& [other, server] : s_servers)
                    if (other != id && (value.contains(other + ".example.org") || value.contains(server->uid))) s.tells++;   // its whole name: a signature may hold any three letters
            }
            for (const auto& [other, server] : s_servers)
                if (other != id && url.contains(other)) s.tells++;
        }
        if (s.silent) return lantern::fail(lantern::Category::transport, "the connection timed out");
        const std::string line = R"("state":"waiting","position":3,"wait":600,"retry":15)";
        if (url.ends_with("/queue")) return document(h, s.full ? "{\"schema\":1," + line + "}" : R"({"schema":1,"state":"free"})");
        if (url.contains("/chunks/")) return document(h, s.index);
        if (url.contains("/grants/")) return s.mirror.empty() ? document(h, "{}") : document(h, grant_of(s));
        if (range.empty()) {
            const std::string text = "{\"schema\":1,\"uid\":\"" + s.uid +
                                     "\",\"name\":\"" + id + "\",\"motd\":\"\",\"base\":\"/api/lantern\",\"versions\":[1],\"platforms\":[\"switch\"],"
                                     "\"account\":{\"state\":\"active\",\"scopes\":[\"library\"]},\"features\":{\"library\":1" + (s.full ? ",\"queue\":1" : "") +
                                     (s.mirror.empty() ? "}}" : ",\"peers\":1},\"peers\":{\"grant_lifetime\":600,\"key\":\"" + key() + "\"}}");
            if (h.on_status(200) && h.on_header("Content-Type", "application/json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        if (s.status) {
            const std::string text = "{\"status\":" + std::to_string(s.status) + ",\"title\":\"no\",\"detail\":\"no\"}";
            if (h.on_status((uint16_t)s.status) && h.on_header("Content-Type", "application/problem+json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        if (s.full) {
            const std::string text = R"({"schema":1,"title":"Full","status":503,"code":"queued","queue":{)" + line + "}}";
            if (h.on_status(503) && h.on_header("Content-Type", "application/problem+json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        {
            std::chrono::steady_clock::time_point due;
            {
                const std::lock_guard g(s.lock);
                if (++s.files > s.busy_after) {
                    if (h.on_status(429) && h.on_header("Retry-After", "20") && h.on_header("Content-Type", "application/problem+json"))
                        (void)h.on_body(std::as_bytes(std::span(std::string_view("{\"status\":429}"))));
                    return {};
                }
                char*          dash = nullptr;
                const uint64_t first = std::strtoull(range.c_str() + 6, &dash, 10), last = std::strtoull(dash + 1, nullptr, 10);
                if (s.rate > 0)
                    due = s.free = std::max(s.free, std::chrono::steady_clock::now()) +
                                   std::chrono::microseconds((long long)((double)(last - first + 1) / s.rate * 1e6));
            }
            std::this_thread::sleep_until(due);
        }
        // One connection may run ahead of the one that reads the start: the server dies in the middle, never before it
        const uint64_t first = std::strtoull(range.c_str() + 6, nullptr, 10);
        if (s.dies && first)
            for (int n = 0; n < 2000 && !s.begun; n++) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        const auto done = part(h, range, s.lost_at, s.flips);
        if (!first) s.begun = true;
        if (!done && s.dies) s.silent = true;
        return done;
    }
    // A mirror asked by a permit: over a connection whose key it shows, never told of the token.
    static lantern::Result<void> holder(const lantern::Request& r, lantern::ResponseHandler& h, const std::string& url, const std::string& host)
    {
        const std::string shown = "the key of " + host;
        if (r.witness && !r.witness->accept({ (const std::uint8_t*)shown.data(), shown.size() })) return lantern::fail(lantern::Category::refused, "refused");
        const std::lock_guard g(s_holders_lock);
        Holder&               it = s_holders.at(host);
        if (r.method == lantern::Method::head) return document(h, "");
        std::string range, permit;
        for (const auto& hd : r.headers) {
            if (hd.name == "Range") range = std::string(hd.value);
            if (hd.name == "Lantern-Permit") permit = std::string(hd.value);
            if (hd.name == "Authorization" || std::string_view(hd.value).contains("token-of-")) s_told_mirror++;
        }
        it.asked++;
        CHECK(!permit.empty());
        if (it.status == 0) return lantern::fail(lantern::Category::transport, "the connection timed out");
        if (it.status != 200) {
            const std::string text = "{\"status\":" + std::to_string(it.status) + ",\"title\":\"no\"}";
            if (h.on_status((uint16_t)it.status) && h.on_header("Content-Type", "application/problem+json")) (void)h.on_body(std::as_bytes(std::span(text)));
            return {};
        }
        if (url.contains("/chunks/")) return document(h, s_servers.at("club")->index);
        s_mirrored++;
        return part(h, range, UINT64_MAX, !it.lies ? UINT64_MAX : range.empty() ? 0 : std::strtoull(range.c_str() + 6, nullptr, 10));
    }
    static std::string key()
    {
        lantern::String text;
        const auto      pub = lantern::ed25519_public_key(grant_seed());
        lantern::base64_encode(std::span<const std::uint8_t>(pub.data(), pub.size()), text);
        return std::string(text);
    }
};

struct Store final : lantern::CredentialStore
{
    lantern::Result<std::optional<lantern::Credentials>> load(std::string_view uid, lantern::Allocator allocator) override
    {
        lantern::Credentials c(allocator);
        c.token = "a-token-of-" + std::string(uid);
        if (s_with_key) c.key = device_seed();
        return std::optional<lantern::Credentials>(std::move(c));
    }
    lantern::Result<void> store(std::string_view, const lantern::Credentials&) override { return {}; }
    lantern::Result<void> erase(std::string_view) override { return {}; }
};
}   // namespace

namespace lantern_kit
{
Platform::Platform()
{
    sim_store_ = std::make_unique<Store>();
    transport_ = std::make_unique<Wire>();
    env_ = std::make_unique<Env>(Env{ *transport_, trust_, random_, clock_, "Pulka/test", "switch", "" });
}
Platform::Lane Platform::lane()
{
    Lane lane;
    lane.trust = std::make_unique<lantern::ServerTrust>();
    lane.transport = std::make_unique<Wire>();
    lane.ok = true;
    return lane;
}
void Platform::close_idle() {}
}   // namespace lantern_kit

namespace
{
download::Place place(const std::string& id) { return { id, "The " + id, "https://" + id + ".example.org/files/a.nsp" }; }

Server& at(const char* id) { return *s_servers.at(id); }

struct World
{
    TempDir                          tmp{ "download_sources", TempDir::Enter };
    std::vector<lantern_kit::Server> servers;
    Others                           others;
    std::vector<Move>                moves;
    std::vector<Beside>              besides;
    bool                             together = false;   // two at once
    std::mutex                       besides_lock;
    std::atomic<bool>                stop{ false };
    std::atomic<int>                 stayed{ 0 };
    bool                             without = true, in_turn = false;
    std::string                      told;   // "-club": read without it from then on, "+club" with it again

    // The club gave this console a permit for the file (or for `other`), good for `hours`, that these mirrors take.
    void permit(const std::vector<std::string>& mirrors, int hours = 24, const std::string& other = "")
    {
        s_with_key = true;
        lantern_app::Fetched f;
        f.uid = at("club").uid;
        const auto now = (std::int64_t)std::time(nullptr);
        auto       kept = std::make_shared<lantern::KeptPermit>();
        kept->uid = f.uid;
        kept->key = lantern::ed25519_public_key(grant_seed());
        kept->files.push_back(lantern::Sha256::of(other.empty() ? s_body : other));
        lantern::PermitClaims claims;
        std::string_view("account1").copy(claims.account_text.data(), 8);
        claims.account_size = 8;
        claims.count = 1;
        claims.iat = now - 3600;
        claims.exp = now + hours * 3600;
        claims.key = lantern::DeviceKey::from_seed(device_seed()).public_key();
        claims.root = lantern::files_root(kept->files);
        kept->permit = *lantern::sign_permit(grant_seed(), f.uid, claims);
        kept->claims = claims;
        kept->asked = now - 3600;
        for (const std::string& m : mirrors) {
            lantern::OfflineMirror one;
            one.url = "https://" + m + "/lantern";
            kept->mirrors.push_back(std::move(one));
            s_holders[m];
        }
        f.permit = kept;
        CHECK(lantern_app::keep_catalogue("club", f).empty());
    }

    World()
    {
        s_servers.clear();
        s_holders.clear();
        s_with_key = false;
        s_mirrored = s_told_mirror = 0;
        if (s_body.empty()) {
            s_body.resize(SIZE);
            for (size_t i = 0; i < s_body.size(); i++) s_body[i] = (char)((i * 131 + 17) >> 3);
        }
        for (const char* id : { "club", "home", "den" }) {
            auto s = std::make_unique<Server>();
            s->id = id;
            // Never met before: what is remembered of a server's mirrors is not another test's
            static uint64_t uids = 100'000'000'000;
            s->uid = "11111111-2222-4333-8444-" + std::to_string(++uids);
            lantern_kit::maintenance::forget(s->uid);
            lantern_app::note_away(s->uid, false);
            lantern_app::drop_permit(id);
            lantern_kit::Server known;
            known.id = id;
            known.name = "The " + std::string(id);
            known.lan_url = "https://" + std::string(id) + ".example.org/";
            known.uid = s->uid;
            servers.push_back(known);
            s_servers[id] = std::move(s);
        }
        save();
        others.set({ place("home"), place("den") });
    }
    ~World() { s_servers.clear(); }
    void save()
    {
        std::string why;
        CHECK(lantern_kit::save_servers(servers, &why));
    }
    // `id` lists the file's chunks so; the places are set again by it.
    void lists(const std::string& id, const std::string& index)
    {
        s_servers.at(id)->index = index;
        others.set({ listed("home"), listed("den") });
    }
    static download::Place listed(const std::string& id)
    {
        download::Place    p = place(id);
        const std::string& index = s_servers.at(id)->index;
        if (!index.empty())
            p.chunks = library::ChunkList{ "https://" + id + ".example.org/chunks/a", index.size(), hex_of(lantern::Sha256::of(index)) };
        return p;
    }
    Supplies supplies()
    {
        Options o;
        o.request = { place("club").url, SIZE, hex_of(lantern::Sha256::of(s_body)), {} };
        o.own = listed("club");
        o.others = &others;
        o.request.in_turn = in_turn;
        o.stop = &stop;
        o.connections = 3;
        o.waits.stay = [this]() {
            stayed++;
            return false;
        };
        o.moved = [this](const Move& m) { moves.push_back(m); };
        o.without = without;
        o.beside = [this](const Beside& b) {
            const std::lock_guard g(besides_lock);
            besides.push_back(b);
        };
        o.two.least_file = together ? 0 : UINT64_MAX;
        o.two.least_left = 0;
        o.two.settle = 0.1;
        o.two.pieces = 2;
        o.away = [this](const std::string& id, bool on) { told += (on ? "-" : "+") + id; };
        return Supplies(std::move(o));
    }
};

std::string all_of(RelaySource& relay, std::string* why = nullptr)
{
    std::string got;
    const auto  done = relay.stream(0, SIZE, [&](const uint8_t* d, size_t n) {
        got.append((const char*)d, n);
        return true;
    });
    if (why) *why = done ? "" : done.error();
    else CHECK(done);
    return got;
}

void no_leak()
{
    for (const auto& [id, s] : s_servers) CHECK(s->wrong_token == 0 && s->tells == 0);
}

void test_goes_on()
{
    World w;
    at("club").lost_at = 3'000'001;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    CHECK(w.moves.size() == 1 && w.moves[0].from == "The club" && w.moves[0].to == place("home") && !w.moves[0].wrong);
    const auto served = supplies.served(relay);
    CHECK(served.size() == 2 && served[0].server == "The club" && served[0].bytes + served[1].bytes == SIZE);
    CHECK(at("den").asked == 0);
    const auto stats = supplies.stats();
    CHECK(stats.bytes >= SIZE && stats.retries >= 1);
    no_leak();
}

void test_first_does_not_open()
{
    World w;
    at("club").silent = true;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    CHECK(w.moves.size() == 1 && w.moves[0].from_id == "club" && w.moves[0].to.server_id == "home");
    CHECK(supplies.served(relay).size() == 1);
}

void test_refused_then_the_third()
{
    World w;
    at("club").status = 403;
    at("home").status = 404;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    CHECK(w.moves.size() == 2 && w.moves[1].to.server_id == "den");
    no_leak();
}

void test_nobody()
{
    World w;
    for (const char* id : { "club", "home", "den" }) at(id).lost_at = 100'000;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    CHECK(all_of(relay, &why) == s_body.substr(0, 100'000));
    CHECK(download::cause_of(why) == download::Cause::Network);
}

// Set apart on either side, gone since, or in maintenance: not asked.
void test_not_asked()
{
    for (const int which : { 0, 1, 2 }) {
        World w;
        at("club").lost_at = 1'000'000;
        auto        supplies = w.supplies();
        RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
        // While it runs
        if (which == 0) w.servers[1].elsewhere = false;
        if (which == 1) w.servers.erase(w.servers.begin() + 1);
        if (which == 2) w.servers[0].elsewhere = false;
        w.save();
        std::string why;
        const auto  got = all_of(relay, &why);
        CHECK(at("home").asked == 0);
        if (which == 2) CHECK(!why.empty() && at("den").asked == 0);
        else CHECK(why.empty() && got == s_body);
    }
}

// One list for all: the server that has none is checked by the first one's, and what it gave wrong is not given.
void test_one_list()
{
    World w;
    w.lists("club", list_of());
    at("club").lost_at = 2'000'001;
    at("home").flips = 3'000'000;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);   // in one go: no byte that was wrong came out
    CHECK(w.moves.size() == 2 && !w.moves[0].wrong && w.moves[1].from_id == "home" && w.moves[1].wrong);
    const auto served = supplies.served(relay);
    CHECK(served.size() == 3 && !served[0].wrong && served[1].wrong && !served[2].wrong);
    CHECK(at("den").asked > 0);
    no_leak();
}

// Two servers that list the same cut with other hashes: their bytes are never in one content together.
void test_two_lists()
{
    World w;
    w.lists("club", list_of());
    w.lists("home", list_of(7));   // a chunk that club never gave
    at("club").lost_at = 2'000'001;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    const auto  begun = all_of(relay, &why);
    CHECK(why == install::Source::FROM_ITS_START && s_body.starts_with(begun));
    CHECK(relay.again(0, SIZE));
    // Home does not match its own list: den, by the first one's.
    CHECK(s_body.starts_with(all_of(relay, &why)) && why == install::Source::FROM_ITS_START);
    CHECK(relay.again(0, SIZE) && all_of(relay) == s_body);
    // Cut another way: both may be right, the first one goes on
    World other;
    other.lists("club", list_of());
    other.lists("home", list_of(SIZE_MAX, 256 << 10));
    at("club").lost_at = 2'000'001;
    auto        more = other.supplies();
    RelaySource both(SIZE, [&](const RelaySource::Failure* f) { return more.next(f); });
    CHECK(all_of(both) == s_body);
}

// A list that two servers do not match: it is the list that is wrong, and the file is read whole without it.
void test_list_in_doubt()
{
    World w;
    w.lists("club", list_of(3));
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    std::string got = all_of(relay, &why);
    // The chunks before the wrong one, but those another connection still had on their way
    CHECK(got.size() <= 3 * CHUNK && s_body.starts_with(got) && why == install::Source::FROM_ITS_START);
    CHECK(relay.again(0, SIZE) && all_of(relay) == s_body);
    const auto served = supplies.served(relay);
    CHECK(std::ranges::find(served, "home", &download::Served::server_id)->wrong == false);
    CHECK(at("den").asked == 0);
}

// What a server's mirror gave is that server's, and told apart; the mirror hears of nobody.
void test_mirror()
{
    World w;
    w.lists("club", list_of());
    at("club").mirror = "mirror-of-club.example.net";
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    const auto served = supplies.served(relay);
    CHECK(served.size() == 1 && served[0].server_id == "club" && served[0].bytes == SIZE && served[0].mirrors == SIZE);
    CHECK(s_mirrored > 0 && s_told_mirror == 0 && w.moves.empty());
    no_leak();
}

constexpr const char *NORTH = "north.example.net", *SOUTH = "south.example.net";

// Read from `w`'s servers, what is told of it checked by the caller; every byte must be right.
std::vector<download::Served> read_all(World& w)
{
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    CHECK(all_of(relay) == s_body);
    CHECK(s_told_mirror == 0);
    no_leak();
    return supplies.served(relay);
}

// The server is silent: from the start, then in the middle. Its mirrors go before the other servers.
void test_away()
{
    for (const bool cut : { false, true }) {
        World w;
        w.lists("club", list_of());
        w.permit({ NORTH, SOUTH });
        if (cut) {
            at("club").lost_at = 2'000'001;
            at("club").dies = true;
        }
        else at("club").silent = true;
        const auto served = read_all(w);
        CHECK(served.size() == 1 && served[0].server_id == "club" && served[0].bytes == SIZE);
        CHECK(cut ? served[0].mirrors > 0 && served[0].mirrors < SIZE : served[0].mirrors == SIZE);
        CHECK(w.moves.empty() && w.told == "-club" && at("home").asked == 0);
        CHECK(lantern_app::lately_away(at("club").uid));
        // The next one does not wait for its silence at length: no handshake is tried
        if (cut) continue;
        const int before = at("club").asked;
        w.told.clear();
        (void)read_all(w);
        CHECK(at("club").asked - before <= 2 && w.told == "-club");
    }
}

// Its line, then its silence: the place it gave holds nobody back.
void test_away_in_line()
{
    World w;
    w.lists("club", list_of());
    w.permit({ NORTH, SOUTH });
    w.others.set({});
    w.in_turn = true;
    at("club").full = true;
    {
        auto        supplies = w.supplies();
        RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
        std::string why;
        const auto got = all_of(relay, &why);
        CHECK(got.empty() && download::cause_of(why) == download::Cause::Queued);
    }
    const lantern_kit::Server club = *lantern_kit::find_server(w.servers, "club");
    CHECK(!gone(club, place("club").url) && !lantern_app::lately_away(club.uid));
    at("club").silent = true;
    CHECK(gone(club, place("club").url) && lantern_app::lately_away(club.uid));
    const auto served = read_all(w);
    CHECK(served.size() == 1 && served[0].mirrors == SIZE && w.told == "-club");
}

// One that has not the file, one that refuses, one that lies: the next one, then the other servers. None ends the permit.
void test_away_mirrors()
{
    for (const int status : { 404, 403, 401, 0, -1 }) {
        World w;
        w.lists("club", list_of());
        w.permit({ NORTH, SOUTH });
        at("club").silent = true;
        if (status < 0) s_holders[NORTH].lies = true;
        else s_holders[NORTH].status = status;
        CHECK(read_all(w).size() == 1 && w.moves.empty() && s_holders[SOUTH].asked > 0);
        CHECK(lantern_app::known_permit("club") != nullptr);
    }
    World w;
    w.lists("club", list_of());
    w.permit({ NORTH });
    at("club").silent = true;
    s_holders[NORTH].status = 404;
    const auto served = read_all(w);
    CHECK(served.size() == 1 && served[0].server_id == "home" && w.moves.size() == 1 && w.moves[0].from_id == "club");
    CHECK(download::cause_of(w.moves[0].why) == download::Cause::Away);
    // Nobody at all: said so
    World alone;
    alone.lists("club", list_of());
    alone.others.set({});
    alone.permit({ NORTH });
    at("club").silent = true;
    s_holders[NORTH].status = 404;
    auto        supplies = alone.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    CHECK(all_of(relay, &why).empty() && download::cause_of(why) == download::Cause::Away);
}

// Where nothing is asked of a mirror: the server had its say, or the permit is of no use.
void test_not_without()
{
    for (const int which : { 0, 1, 2, 3, 4 }) {
        World w;
        w.lists("club", list_of());
        w.permit({ NORTH }, which == 0 ? -1 : 24, which == 1 ? "another file" : "");
        at("club").silent = true;
        if (which == 2) w.without = false;
        if (which == 3) s_with_key = false;   // an access from before the keys
        if (which == 4) {
            at("club").silent = false;
            at("club").status = 403;
        }
        const auto served = read_all(w);
        CHECK(served.size() == 1 && served[0].server_id == "home" && s_holders[NORTH].asked == 0 && w.told.empty());
    }
}

// The server answers again: it is read as ever, at the same byte.
void test_back()
{
    World w;
    w.lists("club", list_of());
    w.permit({ NORTH });
    at("club").lost_at = 1'000'001;
    at("club").dies = true;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) {
        if (f && f->why == lantern_app::SERVER_BACK) {
            CHECK(f->id == "club");
            w.told += "!";
        }
        return supplies.next(f);
    });
    CHECK(all_of(relay) == s_body && w.told == "-club");
    // Said by the client, which asks it once a minute: here, by hand
    Supplies again = w.supplies();
    w.told.clear();
    auto first = again.next(nullptr);
    CHECK(first && w.told == "-club");
    at("club").lost_at = UINT64_MAX;
    at("club").silent = false;
    const install::RelaySource::Failure back{ "club", lantern_app::SERVER_BACK };
    const auto                          then = again.next(&back);
    CHECK(then && then->id == "club" && w.told == "-club+club" && !lantern_app::lately_away(at("club").uid));
    uint8_t byte = 0;
    CHECK(then && then->source->read(4'000'000, &byte, 1) && byte == (uint8_t)s_body[4'000'000]);
}

// No list of its chunks: a small file is had whole, checked, and nothing is given of one that is not right.
void test_away_whole()
{
    World w;
    w.permit({ NORTH });
    at("club").silent = true;
    CHECK(read_all(w).at(0).mirrors == SIZE);
    World other;
    other.permit({ NORTH });
    at("club").silent = true;
    s_holders[NORTH].lies = true;
    CHECK(read_all(other).at(0).server_id == "home");
}

// A file fetched whole: the same, back to the server as soon as it answers.
void test_away_file()
{
    World      w;
    const auto permit = std::make_shared<const lantern::KeptPermit>();
    const auto server = w.servers[0];
    std::string asked;
    int         there = 0;
    const auto  fetch = [&](const lantern_app::Permit& p) -> Fetched {
        asked += p ? "m" : "s";
        if (p) return { .why = lantern_app::SERVER_BACK };
        return ++there < 3 ? Fetched{ .why = "transport: connection reset" } : Fetched{ .ok = true };
    };
    CHECK(fetch_or_without(server, permit, fetch).ok && asked == "smsms");
    asked.clear();
    there = 0;
    CHECK(!fetch_or_without(server, nullptr, fetch).ok && asked == "s");
    // Silent a moment ago, and nobody else has the file: the server is asked all the same
    lantern_app::note_away(server.uid, true);
    asked.clear();
    CHECK(fetch_or_without(server, permit, [&](const lantern_app::Permit& p) -> Fetched {
        asked += p ? "m" : "s";
        return p ? Fetched{ .why = lantern_app::NOBODY } : Fetched{ .ok = true };
    }).ok && asked == "ms" && !lantern_app::lately_away(server.uid));
    // A refusal is the server's answer
    asked.clear();
    CHECK(!fetch_or_without(server, permit, [&](const lantern_app::Permit& p) -> Fetched {
        asked += p ? "m" : "s";
        return { .why = "refused: no (HTTP 403)" };
    }).ok && asked == "s");
}

// A console nearby is asked only once this console's user said so, and only for a server that lets its consoles give.
void test_nearby_let()
{
    const auto now = (std::int64_t)std::time(nullptr);
    auto       kept = std::make_shared<lantern::KeptPermit>();
    kept->uid = "club-uid";
    kept->claims.exp = now + 3600;
    int        asked = 0;
    const auto find = [&](const std::string& uid) {
        asked++;
        lantern_app::PeerAddress near;
        near.uid = uid;
        near.host = "192.168.1.20";
        return std::vector<lantern_app::PeerAddress>{ near };
    };
    // Off at first: no mirror, so nothing opens, and nobody is looked for
    lantern_app::let_nearby(false, find);
    kept->peers = true;
    CHECK(!lantern_app::nearby_let() && !lantern_app::opens_some(kept, now));
    CHECK(lantern_app::nearby_for(kept).empty() && asked == 0);
    // On: the consoles of that server's network
    lantern_app::let_nearby(true);
    CHECK(lantern_app::opens_some(kept, now));
    const auto near = lantern_app::nearby_for(kept);
    CHECK(near.size() == 1 && near[0].uid == "club-uid" && asked == 1);
    // Not past its date, and not for a server that does not let its consoles give
    CHECK(!lantern_app::opens_some(kept, now + 7200));
    kept->peers = false;
    CHECK(!lantern_app::opens_some(kept, now) && lantern_app::nearby_for(kept).empty() && asked == 1);
    CHECK(lantern_app::nearby_for(nullptr).empty());
    lantern_app::let_nearby(false);
    kept->peers = true;
    CHECK(!lantern_app::opens_some(kept, now) && lantern_app::nearby_for(kept).empty() && asked == 1);
    // Two consoles linked by radio: the one at the other end is asked, though nothing nearby is let, and only there.
    lantern_app::set_link([](const std::string& uid) {
        lantern_app::PeerAddress other;
        other.uid = uid;
        other.host = "169.254.77.2";
        return std::vector<lantern_app::PeerAddress>{ other };
    });
    CHECK(lantern_app::linked() && !lantern_app::nearby_let() && lantern_app::opens_some(kept, now));
    const auto other = lantern_app::nearby_for(kept);
    CHECK(other.size() == 1 && other[0].host == "169.254.77.2" && asked == 1);
    // A server that does not let its consoles give is not overruled by a link
    kept->peers = false;
    CHECK(!lantern_app::opens_some(kept, now) && lantern_app::nearby_for(kept).empty());
    kept->peers = true;
    lantern_app::set_link({});
    CHECK(!lantern_app::linked() && !lantern_app::opens_some(kept, now));
}

// The whole of a package on the card by the mirrors, taken up where it stood.
void test_away_package()
{
    World w;
    w.lists("club", list_of());
    w.permit({ NORTH });
    at("club").silent = true;
    lantern_kit::Platform       platform;
    lantern_app::PackageRequest request{ place("club").url, SIZE, hex_of(lantern::Sha256::of(s_body)), {} };
    request.chunks = World::listed("club").chunks;
    request.without = lantern_app::known_permit("club");
    std::string why;
    CHECK(paths::atomic_write("a.part", s_body.substr(0, 1'000'000), &why));
    const auto got = lantern_app::fetch_package(platform, w.servers[0], request, "a.part", &w.stop, nullptr);
    std::string on_card;
    CHECK(got.ok && got.from_mirrors >= SIZE - 1'000'000 && got.from_mirrors < SIZE && paths::read_file("a.part", on_card) && on_card == s_body);
    // It answers: nothing is taken from it on the sly
    at("club").silent = false;
    std::remove("a.part");
    CHECK(lantern_app::fetch_package(platform, w.servers[0], request, "a.part", &w.stop, nullptr).why == lantern_app::SERVER_BACK);
}

// Both give the file, each by its own access: nearly half of it each, all of it checked, and the job's server is the same.
void test_together()
{
    World w;
    w.together = true;
    w.lists("club", list_of(SIZE_MAX, 128 << 10));
    at("club").rate = at("home").rate = 4e6;
    const auto served = read_all(w);
    CHECK(served.size() == 2 && served[0].server_id == "club" && served[1].server_id == "home");
    CHECK(served[0].bytes + served[1].bytes == SIZE && served[1].bytes > SIZE / 5 && !served[0].wrong && !served[1].wrong);
    CHECK(w.moves.empty() && w.besides.size() == 1 && w.besides[0].on && w.besides[0].name == "The home");
    CHECK(at("den").asked == 0);
}

// Not beside another one: set apart, in maintenance, with others in its line, with another list of the chunks.
void test_not_together()
{
    for (const int which : { 0, 1, 2, 3, 4 }) {
        World w;
        w.together = true;
        w.lists("club", list_of(SIZE_MAX, 128 << 10));
        w.others.set({ place("home") });
        at("club").rate = at("home").rate = 8e6;
        if (which == 0) w.servers[1].elsewhere = false;
        if (which == 1) w.servers[0].elsewhere = false;
        if (which == 2) at("home").full = true;
        if (which == 3) at("home").index = list_of(1, 128 << 10), w.others.set({ World::listed("home") });
        if (which == 4) at("home").silent = true;
        w.save();
        const auto served = read_all(w);
        CHECK(served.size() == 1 && served[0].bytes == SIZE && w.besides.empty() && at("home").files == 0);
        if (which == 0 || which == 1 || which == 3) CHECK(at("home").asked == 0);
    }
    // No list of its chunks: one server at a time
    World w;
    w.together = true;
    at("club").rate = 8e6;
    CHECK(read_all(w).size() == 1 && at("home").asked == 0);
}

// The one beside asks to come back later, or lies: it is asked nothing more, and the read goes on as if it was never there.
void test_beside_fails()
{
    for (const bool lies : { false, true }) {
        World w;
        w.together = true;
        w.lists("club", list_of(SIZE_MAX, 128 << 10));
        w.others.set({ place("home") });
        at("club").rate = at("home").rate = 4e6;
        if (lies) at("home").flips = SIZE - 1'000'000;
        else at("home").busy_after = 5;
        const auto served = read_all(w);
        CHECK(w.moves.empty() && served[0].server_id == "club" && !served[0].wrong);
        const auto it = std::ranges::find_if(w.besides, [](const Beside& b) { return !b.why.empty(); });
        if (!lies) CHECK(it != w.besides.end() && !it->wrong && at("home").files <= 5 + 3);
        else if (it != w.besides.end()) CHECK(it->wrong && served.size() == 2 && served[1].wrong);
    }
}

// One that brings nothing more is given back, and left alone for the next files too.
void test_no_faster()
{
    World w;
    w.together = true;
    w.lists("club", list_of(SIZE_MAX, 128 << 10));
    w.others.set({ place("home") });
    at("club").rate = 6e6;
    at("home").rate = 3e5;
    (void)read_all(w);
    CHECK(w.besides.size() == 1 && !w.besides[0].on && w.besides[0].why.empty());
    const int asked = at("home").asked;
    (void)read_all(w);
    CHECK(at("home").asked == asked && w.besides.size() == 1);
}

// A content that the first two servers give alike goes on from the first: the one beside it is still another.
void test_together_after_doubt()
{
    World w;
    w.together = true;
    w.lists("club", list_of(SIZE_MAX, 128 << 10));
    w.others.set({ place("home") });
    at("club").rate = at("home").rate = 4e6;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    const auto  some = [&]() { return relay.stream(0, 1000, [](const uint8_t*, size_t) { return true; }).has_value(); };
    CHECK(some() && relay.again(0, 1000, false) && some());
    relay.compared(true);
    CHECK(all_of(relay) == s_body);
    CHECK(w.besides.size() == 1 && w.besides[0].id == "home");
    no_leak();
}

// A list that nobody matches: the ones that gave a chunk beside its server are not at fault, and the file is read whole.
bool doubt_together()
{
    World w;
    w.together = true;
    w.lists("club", list_of(15, 128 << 10));
    at("club").rate = at("home").rate = at("den").rate = 3e6;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) { return supplies.next(f); });
    std::string why;
    std::string got = all_of(relay, &why);
    for (int k = 0; k < 2 && why == install::Source::FROM_ITS_START && relay.again(0, SIZE); k++) got = all_of(relay, &why);
    CHECK(why.empty() && got == s_body);
    const auto served = supplies.served(relay);
    CHECK(std::ranges::none_of(served, [](const download::Served& s) { return s.wrong && s.server_id != "club"; }));
    return std::ranges::any_of(w.besides, &Beside::wrong);
}

// Which of the two is asked for the wrong chunk depends on the moment.
void test_doubt_together()
{
    bool beside = false;
    for (int k = 0; k < 8 && !beside; k++) beside = doubt_together();
    CHECK(beside);
}

void test_stopped()
{
    World w;
    at("club").lost_at = 1'000'000;
    auto        supplies = w.supplies();
    RelaySource relay(SIZE, [&](const RelaySource::Failure* f) {
        if (f) w.stop = true;
        return supplies.next(f);
    });
    std::string why;
    (void)all_of(relay, &why);
    CHECK(why == "cancelled" && at("home").asked == 0);
}

void test_whole_file()
{
    const std::string cut = "transport: connection reset", bad = "integrity: the SHA-256 differs";
    // Cut, then taken up elsewhere
    {
        World                    w;
        Chooser                  c(place("club"), &w.others);
        std::vector<std::string> asked;
        int                      dropped = 0;
        const Fetched            got = fetch_from_any(c, [&](const download::Place& p) {
            asked.push_back(p.server_id);
            return p.server_id == "club" ? Fetched{ .why = cut } : Fetched{ .ok = true };
        }, [&]() { dropped++; }, false, [&](const Move& m) { w.moves.push_back(m); });
        CHECK(got.ok && asked == (std::vector<std::string>{ "club", "home" }) && dropped == 0 && w.moves.size() == 1);
    }
    // What two gave does not match: all of it from one, nobody accused; it is that one then
    {
        World                    w;
        Chooser                  c(place("club"), &w.others);
        std::vector<std::string> asked;
        int                      dropped = 0;
        const Fetched            got = fetch_from_any(c, [&](const download::Place& p) {
            asked.push_back(p.server_id);
            return Fetched{ .ok = p.server_id == "den", .why = p.server_id == "club" ? cut : bad };
        }, [&]() { dropped++; }, false, [&](const Move& m) { w.moves.push_back(m); });
        CHECK(got.ok && asked == (std::vector<std::string>{ "club", "home", "home", "den" }));
        CHECK(dropped >= 2 && w.moves.size() == 2 && !w.moves[0].wrong && w.moves[1].wrong);
    }
    // Checked chunk by chunk: what the file holds is kept, and the next one goes on with it
    {
        World         w;
        Chooser       c(place("club"), &w.others);
        int           dropped = 0, asked = 0;
        const Fetched got = fetch_from_any(c, [&](const download::Place& p) {
            asked++;
            return p.server_id == "club" ? Fetched{ .why = install::Source::WRONG_BYTES } : Fetched{ .ok = true };
        }, [&]() { dropped++; }, true, [&](const Move& m) { w.moves.push_back(m); });
        CHECK(got.ok && dropped == 0 && asked == 2 && w.moves.size() == 1 && w.moves[0].wrong);
    }
    // Stopped
    {
        World   w;
        Chooser c(place("club"), &w.others);
        CHECK(fetch_from_any(c, [&](const download::Place&) { return Fetched{ .stopped = true }; }, []() {}, false, nullptr).stopped);
    }
    // Nobody
    {
        World         w;
        Chooser       c(place("club"), &w.others);
        const Fetched got = fetch_from_any(c, [&](const download::Place&) { return Fetched{ .why = cut }; }, []() {}, false, nullptr);
        CHECK(!got.ok && got.why == cut);
    }
}
}   // namespace

int main()
{
    test_goes_on();
    test_one_list();
    test_two_lists();
    test_list_in_doubt();
    test_mirror();
    test_away();
    test_away_in_line();
    test_away_mirrors();
    test_not_without();
    test_back();
    test_away_whole();
    test_away_file();
    test_away_package();
    test_first_does_not_open();
    test_refused_then_the_third();
    test_nobody();
    test_not_asked();
    test_together();
    test_not_together();
    test_beside_fails();
    test_no_faster();
    test_doubt_together();
    test_together_after_doubt();
    test_stopped();
    test_whole_file();
    test_nearby_let();
    return CHECK_DONE("download sources: on from another server at the same byte, each with its own token, those set apart not asked passed");
}
