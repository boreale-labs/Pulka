// A console gives a game it installed to another, over loopback, while their server is away (SPEC.md § 27.4):
// lantern_app/given_games.cpp and peer_service.cpp on one side, with the installer of Pulka and a console in memory;
// the SDK's client on the other, which takes the game by the permit its server gave it and installs it. The game
// installed there is the same, from an NSP and from a game card image, over a connection kept open. And what must not
// happen does not: nothing on a grant, nothing to another account's console unless its user said so, nothing while
// the console may not give (its battery, its user), nothing of a game whose contents changed (its map is then
// erased), nothing from a console without its server's card, and a clean stop when the giver leaves mid-way.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <cstdio>
#include <string>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include "../install/fake_console.hpp"
#include "../install/packages.hpp"
#include "check.h"
#include "install/given.hpp"
#include "lantern_app/given_games.hpp"
#include "lantern_app/peer_book.hpp"
#include "lantern_app/peer_service.hpp"
#include "lantern_app/peers.hpp"
#include "mbedtls_transport.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

using namespace lantern_app;
using namespace test_install;

// The SDK asks a console nearby on a private network only (SPEC.md L-19.5-1), and this machine may have none: the
// other console is said to be at NEARBY, and a connection there goes to this machine (the suite is linked with
// --wrap=connect). Everything else is as on two consoles: the name asked for, the certificate, what is signed.
constexpr const char* NEARBY = "192.168.77.20";
extern "C" int __real_connect(int fd, const sockaddr* address, socklen_t length);
extern "C" int __wrap_connect(int fd, const sockaddr* address, socklen_t length)
{
    if (address && address->sa_family == AF_INET && length >= sizeof(sockaddr_in)) {
        sockaddr_in to = *reinterpret_cast<const sockaddr_in*>(address);
        in_addr     nearby{};
        ::inet_pton(AF_INET, NEARBY, &nearby);
        if (to.sin_addr.s_addr == nearby.s_addr) {
            to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            return __real_connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof to);
        }
    }
    return __real_connect(fd, address, length);
}

namespace
{
constexpr const char* SERVER_UID = "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14";
constexpr int64_t     NOW = 1'800'000'000;
constexpr uint64_t    CHUNK = 65536;

struct FixedClock final : lantern::Clock
{
    int64_t unix_seconds() override { return NOW; }
};

struct Random final : lantern::RandomSource
{
    lantern::Result<void> fill(std::span<std::uint8_t> out) override
    {
        FILE*        f = std::fopen("/dev/urandom", "rb");
        const size_t n = f ? std::fread(out.data(), 1, out.size(), f) : 0;
        if (f) std::fclose(f);
        if (n == out.size()) return {};
        return lantern::fail(lantern::Category::storage, "no random bytes");
    }
};

std::string hex(std::span<const uint8_t> bytes)
{
    std::string s;
    char        b[3];
    for (const uint8_t v : bytes) {
        std::snprintf(b, sizeof b, "%02x", v);
        s += b;
    }
    return s;
}

lantern::Ed25519Seed seed_of(uint8_t n)
{
    lantern::Ed25519Seed s{};
    s.fill(n);
    return s;
}

// An invented game with a program of 1 MiB: `card` as a game card's image.
Title game(bool card)
{
    Title t = application(false);
    t.program = content_nca(0, 1u << 20, "an invented game", card ? 1 : 0);
    t.control = content_nca(2, 200000, "its control", card ? 1 : 0);
    t.program_info = info_of(t.program, ContentType::Program, 0x11);
    t.control_info = info_of(t.control, ContentType::Control, 0x22);
    t.cnmt = packaged_cnmt(MetaType::Application, 0x0100000000010000ull, 0, {t.program_info, t.control_info});
    put_le32(t.cnmt.data() + 0x20 + 8, 0x0c000000);
    t.meta_nca = cnmt_nca(t.cnmt);
    t.files[0] = {content_id_hex(t.meta_id) + ".cnmt.nca", t.meta_nca};
    t.files[1] = {content_id_hex(t.program_info.id) + ".nca", t.program};
    t.files[2] = {content_id_hex(t.control_info.id) + ".nca", t.control};
    return t;
}

bool install_to(FakeConsole& console, const Bytes& package)
{
    console.space = 1u << 30;
    MemorySource src(package, 0x4000);
    const auto   pkg = package_open(src);
    if (!pkg) return false;
    Installer inst(src, *pkg, console, test_keys(), {SignaturePolicy::Off, false}, {});
    return inst.prepare() && inst.run();
}

// What the giver's server says was withdrawn: nothing, signed now. `away`: it does not answer.
struct Home final : lantern::OfflineHome
{
    bool        away = false;
    std::string kept;
    lantern::WithdrawnAnswer ask_withdrawn() override
    {
        lantern::WithdrawnAnswer a;
        if (this->away) return a;
        lantern::Withdrawn nothing;
        nothing.iat = NOW - 60;
        const auto text = lantern::sign_withdrawn(seed_of(4), SERVER_UID, nothing);
        a.status = 200;
        a.body.assign(text->data(), text->size());
        a.date = NOW;
        return a;
    }
    void keep(std::string_view k) override { this->kept = std::string(k); }
};

// The console that gives: a game installed, its map kept, the peers' service over HTTPS with its server's card.
struct Giver
{
    TempDir                             tmp{"lantern_given"};
    FakeConsole                         console;
    Bytes                               package;
    lantern::Digest                     sha256{};
    std::string                         index;
    FixedClock                          clock;
    Random                              random;
    PeerBook                            book;
    std::shared_ptr<PeerTls>            tls;
    Home                                home;
    std::shared_ptr<GivenShelf>         shelf;
    std::unique_ptr<lantern::OfflineHolder> holder;
    std::unique_ptr<PeerResponder>      responder;
    std::unique_ptr<PeerServer>         server;
    std::atomic<bool>                   may{true};

    GivenGames games() const { return GivenGames(this->tmp.path() + "/given"); }

    // `everyone`: its user gives to every console of the server, not to those of its own account alone.
    explicit Giver(bool card, bool everyone = false, bool with_card = true, bool https = true)
    {
        this->package = card ? xci(game(true)) : nsp(game(false));
        this->sha256 = lantern::Sha256::of(std::string_view((const char*)this->package.data(), this->package.size()));
        // Installed as Pulka does, and its map made of what passed.
        this->console.space = 1u << 30;
        MemorySource        memory(this->package, 0x4000);
        install::HeadsSource src(memory);
        const auto          pkg = package_open(src);
        REQUIRE(pkg.has_value());
        Installer inst(src, *pkg, this->console, test_keys(), {SignaturePolicy::Off, false}, {});
        REQUIRE(inst.prepare() && inst.run());
        auto given = install::note_given(src.size(), [&](uint64_t at, uint8_t* to, size_t n) { return src.recall(at, to, n); }, *pkg, this->console);
        REQUIRE(given.has_value());
        lantern::FixedIndexer indexer(CHUNK);
        indexer.update(std::as_bytes(std::span(this->package)));
        const auto made = indexer.finish();
        REQUIRE(made.has_value());
        const auto text = lantern::write_chunk_index(*made);
        this->index.assign(text.data(), text.size());
        const auto h = lantern::to_hex(this->sha256);
        REQUIRE(this->games().keep({std::string(h.data(), h.size()), false, *given, this->index}));

        const uint8_t random16[16] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6};
        this->book.set_uid(uuid_from(random16));
        this->book.set_server(SERVER_UID, hex(lantern::ed25519_public_key(seed_of(4))));
        if (https) this->tls = PeerTls::open(PeerTls::new_key(this->random), this->random);
        REQUIRE(!https || this->tls != nullptr);

        this->shelf = std::make_shared<GivenShelf>(this->games(), [this](bool) {
            return std::shared_ptr<install::Console>(std::shared_ptr<void>(), &this->console);
        });
        lantern::OfflineHolderOptions options;
        options.server = lantern::GrantKey{SERVER_UID, lantern::ed25519_public_key(seed_of(4))};
        if (this->tls) options.spki = this->tls->spki();
        options.account = "account1";
        options.everyone = everyone;
        this->holder = std::make_unique<lantern::OfflineHolder>(options, this->home, this->clock);
        if (with_card && this->tls) {
            lantern::CardClaims claims;
            claims.iat = NOW - 10;
            claims.exp = NOW + 86400;
            this->book.uid().copy(claims.peer.data(), claims.peer.size());
            claims.spki = this->tls->spki();
            const auto signed_card = lantern::sign_card(seed_of(4), SERVER_UID, claims);
            REQUIRE(signed_card.has_value());
            this->holder->set_card(*signed_card);
        }
        REQUIRE(this->holder->follow());

        this->responder = std::make_unique<PeerResponder>(this->book, this->tmp.path(), "Lea's Switch", this->clock, this->tls);
        this->responder->set_enabled(true);
        this->responder->set_given(this->shelf, this->holder.get());
        this->responder->set_may_give([this]() { return this->may.load(); });
        this->server = std::make_unique<PeerServer>(*this->responder, 0, 0);
        REQUIRE(this->server->start().empty());
    }

    PeerAddress address() const
    {
        PeerAddress a;
        a.uid = this->book.uid();
        a.name = "Lea's Switch";
        a.host = NEARBY;
        a.base = PEER_BASE;
        a.port = this->server->tcp_port();
        a.tls = this->tls != nullptr;
        if (this->tls) a.spki = this->tls->spki();
        return a;
    }
};

struct Collect final : lantern::DownloadSink
{
    Bytes                 got;
    std::function<void()> each;
    lantern::Result<void> write(std::span<const std::byte> b) override
    {
        const auto* p = reinterpret_cast<const uint8_t*>(b.data());
        got.insert(got.end(), p, p + b.size());
        if (each) each();
        return {};
    }
    lantern::Result<void> restart() override
    {
        got.clear();
        return {};
    }
};

// The console that takes: paired with the same server, which does not answer; its permit kept.
struct Taker
{
    FixedClock           clock;
    Random               random;
    lantern::ServerTrust trust;
    std::optional<lantern::mbedtls::MbedTlsTransport> transport;
    std::optional<lantern::Client>                    client;
    lantern::DeviceKey   device = lantern::DeviceKey::from_seed(seed_of(7));
    lantern::KeptPermit  kept;
    lantern::SourceMemory memory;

    // `account`: the one its permit names; `hours`: how long it is good for.
    explicit Taker(const Giver& giver, const char* account = "account1", int hours = 24)
    {
        auto made = lantern::mbedtls::MbedTlsTransport::create({&this->random, &this->trust, {}, std::chrono::milliseconds(5000)});
        REQUIRE(made.has_value());
        this->transport.emplace(std::move(*made));
        lantern::ClientConfig config;
        config.origin = "https://127.0.0.1:9";   // nobody listens there: the server is away
        config.user_agent = "Pulka/test";
        config.platform = "switch";
        config.random = &this->random;
        config.clock = &this->clock;
        config.trust = &this->trust;
        auto c = lantern::Client::create(*this->transport, config);
        REQUIRE(c.has_value());
        this->client.emplace(std::move(*c));
        REQUIRE(this->client->set_credentials("lt_noor-0123456789", this->device).has_value());

        this->kept.uid = SERVER_UID;
        this->kept.key = lantern::ed25519_public_key(seed_of(4));
        this->kept.files.push_back(giver.sha256);
        lantern::PermitClaims claims;
        const std::string_view name(account);
        name.copy(claims.account_text.data(), name.size());
        claims.account_size = name.size();
        claims.count = 1;
        claims.iat = NOW - 3600;
        claims.exp = NOW + hours * 3600;
        claims.key = this->device.public_key();
        claims.root = lantern::files_root(this->kept.files);
        this->kept.permit = *lantern::sign_permit(seed_of(4), SERVER_UID, claims);
        this->kept.claims = claims;
        this->kept.asked = NOW - 3600;
        this->kept.peers = true;
    }

    // The game whole from the console nearby, or why not.
    lantern::Result<void> take(const Giver& giver, Collect& sink, size_t* asked = nullptr)
    {
        const PeerAddress                   address = giver.address();
        const std::vector<lantern::PeerEndpoint> peers{address.endpoint()};
        lantern::DownloadTarget target;
        target.url = "/api/lantern/v1/files/f_game";
        target.size = giver.package.size();
        target.sha256 = giver.sha256;
        lantern::NearbyFile file(this->memory, target, &this->kept, peers, this->client->server_time());
        if (asked) *asked = file.left();
        lantern::AppChunks chunks;
        chunks.url = "/api/lantern/v1/files/f_game/chunks";
        chunks.size = giver.index.size();
        chunks.sha256 = lantern::Sha256::of(giver.index);
        this->client->find_index(file, &chunks);
        lantern::DownloadState state;
        return this->client->download_without_server(file, state, sink);
    }
};

// One request in clear to the TCP port, the whole answer back.
std::string ask(uint16_t port, const std::string& request)
{
    const int   fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    ::inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (::connect(fd, (sockaddr*)&a, sizeof a) != 0) return "connect failed";
    ::send(fd, request.data(), request.size(), 0);
    std::string out;
    char        buffer[4096];
    ssize_t     n;
    while ((n = ::recv(fd, buffer, sizeof buffer, 0)) > 0) out.append(buffer, (size_t)n);
    ::close(fd);
    return out;
}

void test_given_and_installed()
{
    for (const bool card : {false, true}) {
        Giver   giver(card);
        Taker   taker(giver);
        Collect sink;
        size_t  asked = 0;
        const auto done = taker.take(giver, sink, &asked);
        if (!CHECK(asked == 1)) std::printf("asked %zu\n", asked);
        if (!CHECK(done.has_value())) {
            std::printf("take: %.*s\n", (int)done.error().detail().size(), done.error().detail().data());
            continue;
        }
        CHECK(sink.got == giver.package);
        // Installed there, it is the game the first console has.
        FakeConsole second;
        CHECK(install_to(second, sink.got));
        CHECK(second.contents == giver.console.contents);
        // The card, the list of chunks and every chunk came over fewer connections than requests.
        const size_t chunks = (giver.package.size() + CHUNK - 1) / CHUNK;
        CHECK(giver.server->accepted() > 0 && giver.server->accepted() < chunks / 2);
        CHECK(giver.shelf->count() == 1);
    }
}

void test_only_on_a_permit()
{
    // In clear on this device, as the tests may (L-27.4-9): a grant its server signed for the very file opens nothing
    // of a game, and without one nor a permit nothing either.
    Giver             giver(false, false, true, false);
    const auto        h = lantern::to_hex(giver.sha256);
    const std::string path = std::string(PEER_BASE) + "/v1/blobs/sha256/" + std::string(h.data(), h.size());
    const auto        grant = lantern::make_grant(seed_of(4), SERVER_UID, giver.sha256, giver.package.size(), NOW + 300);
    const std::string with_grant = ask(giver.server->tcp_port(), "GET " + path + " HTTP/1.1\r\nHost: x\r\nLantern-Grant: " + std::string(grant->data(), grant->size()) + "\r\n\r\n");
    CHECK(with_grant.starts_with("HTTP/1.1 404"));
    CHECK(ask(giver.server->tcp_port(), "GET " + path + " HTTP/1.1\r\nHost: x\r\n\r\n").starts_with("HTTP/1.1 403"));
    // A permit that is not one: refused as any other, and the connection closed.
    const std::string bad = ask(giver.server->tcp_port(), "GET " + path + " HTTP/1.1\r\nHost: x\r\nLantern-Permit: nothing\r\n\r\n");
    CHECK(bad.starts_with("HTTP/1.1 403") && bad.find("Connection: close") != std::string::npos);
    CHECK(bad.size() < 2048);   // no byte of the game
}

void test_whom_it_gives_to()
{
    // Another account's console: not while its user gives to their own consoles alone.
    {
        Giver   giver(false);
        Taker   other(giver, "account2");
        Collect sink;
        CHECK(!other.take(giver, sink).has_value() && sink.got.empty());
    }
    // To every console of the server once its user said so.
    {
        Giver   giver(false, true);
        Taker   other(giver, "account2");
        Collect sink;
        CHECK(other.take(giver, sink).has_value() && sink.got == giver.package);
    }
    // Not while the console may not give (its battery is low): the same answer as to anybody.
    {
        Giver giver(false);
        giver.may = false;
        Taker   taker(giver);
        Collect sink;
        CHECK(!taker.take(giver, sink).has_value() && sink.got.empty());
        giver.may = true;
        CHECK(taker.take(giver, sink).has_value() && sink.got == giver.package);
    }
    // A console without its server's card is asked nothing.
    {
        Giver   giver(false, false, false);
        Taker   taker(giver);
        Collect sink;
        CHECK(!taker.take(giver, sink).has_value() && sink.got.empty());
        CHECK(giver.shelf->count() == 1);
    }
    // A permit past its end opens nothing: nobody is asked.
    {
        Giver   giver(false);
        Taker   late(giver, "account1", -1);
        Collect sink;
        size_t  asked = 9;
        CHECK(!late.take(giver, sink, &asked).has_value() && sink.got.empty());
        CHECK(giver.server->accepted() == 0);
    }
}

void test_changed_since()
{
    // A byte of a content changed on the card since the install: the chunk read again is not the one its server
    // listed, so nothing of it leaves, and the game is taken off the shelf for good.
    Giver giver(false);
    const ContentId program = game(false).program_info.id;
    giver.console.contents.at(program)[700000] ^= 1;
    Taker   taker(giver);
    Collect sink;
    CHECK(!taker.take(giver, sink).has_value());
    CHECK(sink.got.size() < giver.package.size());
    CHECK(giver.games().all().empty() && giver.shelf->count() == 0);
    // And what did come is the true game's.
    CHECK(std::equal(sink.got.begin(), sink.got.end(), giver.package.begin()));

    // A content deleted since: the game is not on the shelf at all.
    Giver gone(false);
    gone.console.contents.erase(program);
    Taker   second(gone);
    Collect none;
    CHECK(!second.take(gone, none).has_value() && none.got.empty());
    CHECK(gone.games().all().empty());
}

void test_giver_leaves()
{
    // The giver closes Pulka mid-way: the other console stops cleanly, with nothing wrong in what it has.
    Giver   giver(false);
    Taker   taker(giver);
    Collect sink;
    std::thread closer;
    sink.each = [&]() {
        if (sink.got.size() >= 4 * CHUNK && !closer.joinable()) closer = std::thread([&]() { giver.server->stop(); });
    };
    const auto done = taker.take(giver, sink);
    if (closer.joinable()) closer.join();
    CHECK(!done.has_value());
    CHECK(sink.got.size() < giver.package.size());
    CHECK(std::equal(sink.got.begin(), sink.got.end(), giver.package.begin()));
}

void test_kept_and_forgotten()
{
    TempDir    tmp("lantern_given_folder");
    GivenGames games(tmp.path() + "/given");
    Giver      giver(false);
    const auto h = lantern::to_hex(giver.sha256);
    const std::string sha(h.data(), h.size());
    const auto        had = giver.games().find(sha);
    REQUIRE(had.has_value());
    CHECK(games.all().empty() && !games.find(sha));
    CHECK(games.keep(*had));
    const auto back = games.find(sha);
    CHECK(back && back->given == had->given && back->index == had->index && !back->internal);
    CHECK(games.all() == std::vector<std::string>{sha});
    // Not a SHA-256, or a map with a hole: not kept.
    GivenGame bad = *had;
    bad.sha256 = "../x";
    CHECK(!games.keep(bad));
    bad = *had;
    bad.given.pieces.pop_back();
    CHECK(!games.keep(bad));
    // A newer schema is neither read nor written over.
    const std::string path = tmp.path() + "/given/" + sha + ".json";
    std::string       text;
    REQUIRE(paths::read_file(path, text));
    text.replace(text.rfind("\"schema\":1"), 10, "\"schema\":7");   // the file's own, not its map's
    REQUIRE(paths::atomic_write(path, text));
    CHECK(!games.find(sha) && !games.keep(*had));
    std::string after;
    CHECK(paths::read_file(path, after) && after == text);
    games.forget(sha);
    CHECK(games.all().empty());
}

}   // namespace

int main()
{
    test_given_and_installed();
    test_only_on_a_permit();
    test_whom_it_gives_to();
    test_changed_since();
    test_giver_leaves();
    test_kept_and_forgotten();
    CHECK_DONE("given games: taken from a console nearby on a permit and installed the same; nothing without one, to the wrong console, or of a game that changed");
}
