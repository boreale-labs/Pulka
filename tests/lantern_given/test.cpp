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

#include "giver.hpp"
#include "mbedtls_transport.hpp"
#include "util/paths.hpp"

using namespace given_test;

// The SDK asks a console nearby on a private network only (SPEC.md L-19.5-1), and this machine may have none: the
// other console is said to be at NEARBY, and a connection there goes to this machine (the suite is linked with
// --wrap=connect). Everything else is as on two consoles: the name asked for, the certificate, what is signed.
// Not 0: the socket buffer of the console that takes, so that the other cannot send a game far ahead of it.
static int taker_buffer = 0;
extern "C" int __real_connect(int fd, const sockaddr* address, socklen_t length);
extern "C" int __wrap_connect(int fd, const sockaddr* address, socklen_t length)
{
    if (address && address->sa_family == AF_INET && length >= sizeof(sockaddr_in)) {
        sockaddr_in to = *reinterpret_cast<const sockaddr_in*>(address);
        in_addr     nearby{};
        ::inet_pton(AF_INET, NEARBY, &nearby);
        if (to.sin_addr.s_addr == nearby.s_addr) {
            to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            if (taker_buffer) ::setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &taker_buffer, sizeof taker_buffer);
            return __real_connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof to);
        }
    }
    return __real_connect(fd, address, length);
}

namespace
{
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
    // A game larger than what the two sockets hold (the giver's takes a few MB at most): what is left when it closes
    // has not been sent yet.
    Giver   giver(false, false, true, true, NOW, 8u << 20);
    Taker   taker(giver);
    Collect sink;
    bool    closed = false;
    taker_buffer = 64 * 1024;
    // Closed on the taking thread: from another one, a busy machine may give the whole game first.
    sink.each = [&]() {
        if (!closed && sink.got.size() >= 4 * CHUNK) {
            closed = true;
            giver.server->stop();
        }
    };
    const auto done = taker.take(giver, sink);
    taker_buffer = 0;
    CHECK(closed);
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
    return CHECK_DONE("given games: taken from a console nearby on a permit and installed the same; nothing without one, to the wrong console, or of a game that changed");
}
