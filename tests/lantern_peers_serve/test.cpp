// source/lantern_app/peer_book.cpp and peer_service.cpp over loopback: the
// book (round trip, unknown keys kept, a newer schema left alone), a peer
// that answers a discovery datagram that asks for peers, serves a held file
// to a valid grant (whole, by range, HEAD), and refuses the rest: a grant
// for another file or server, a file it does not hold, a console that is off.
// The same over HTTPS, read by the SDK's client as another console does:
// its certificate, its fingerprint kept from one start to the next, a client
// that never speaks, and the pins of the book.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "lantern_app/peer_book.hpp"
#include "lantern_app/peer_service.hpp"
#include "lantern_app/peer_session.hpp"
#include "mbedtls_transport.hpp"
#include "util/paths.hpp"

using namespace lantern_app;

namespace
{
constexpr const char* SERVER_UID = "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14";
constexpr int64_t     NOW = 1'800'000'000;

class FixedClock final : public lantern::Clock
{
  public:
    int64_t unix_seconds() override { return NOW; }
};

std::string hex(const lantern::Digest& d)
{
    const auto h = lantern::to_hex(d);
    return std::string(h.data(), h.size());
}

std::string hex_key(const lantern::PublicKey& k)
{
    std::string s;
    char b[3];
    for (uint8_t v : k) {
        std::snprintf(b, sizeof b, "%02x", v);
        s += b;
    }
    return s;
}

// One request to the TCP port, the whole answer back.
std::string ask(uint16_t port, const std::string& request)
{
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    ::inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (::connect(fd, (sockaddr*)&a, sizeof a) != 0) return "connect failed";
    ::send(fd, request.data(), request.size(), 0);
    std::string out;
    char buffer[4096];
    ssize_t n;
    while ((n = ::recv(fd, buffer, sizeof buffer, 0)) > 0) out.append(buffer, (size_t)n);
    ::close(fd);
    return out;
}

// A file made for the owner alone (these are in a folder only the test reads).
void put(const std::string& path, const std::string& bytes, bool append)
{
    const int fd = ::open(path.c_str(), O_CREAT | O_WRONLY | (append ? O_APPEND : O_TRUNC), 0600);
    if (fd < 0) return;
    const ssize_t n = ::write(fd, bytes.data(), bytes.size());
    (void)n;
    ::close(fd);
}

struct Random final : lantern::RandomSource
{
    lantern::Result<void> fill(std::span<std::uint8_t> out) override
    {
        FILE* f = std::fopen("/dev/urandom", "rb");
        const size_t n = f ? std::fread(out.data(), 1, out.size(), f) : 0;
        if (f) std::fclose(f);
        if (n == out.size()) return {};
        return lantern::fail(lantern::Category::storage, "no random bytes");
    }
};

// The book as peer_flow keeps the pins in it.
struct BookPins final : PeerPins
{
    PeerBook book;
    std::optional<lantern::PeerPin> find(const std::string& uid) override
    {
        const auto it = book.pins().find(uid);
        return it == book.pins().end() ? std::nullopt : std::optional<lantern::PeerPin>(it->second.pin);
    }
    bool keep(const std::string& uid, const lantern::PeerPin& pin, const std::string& name) override
    {
        return book.pin(uid, {pin, name, NOW});
    }
    void forget(const std::string& uid) override { book.unpin(uid); }
};

struct Bytes final : lantern::DownloadSink
{
    std::string got;
    lantern::Result<void> write(std::span<const std::byte> b) override
    {
        got.append(reinterpret_cast<const char*>(b.data()), b.size());
        return {};
    }
    lantern::Result<void> restart() override
    {
        got.clear();
        return {};
    }
};

// The pins in the file: what this version cannot read of them stays, what the
// user forgets goes.
void test_pins(const std::string& file)
{
    const std::string a = "11111111-1111-4111-8111-111111111111", b = "22222222-2222-4222-8222-222222222222",
                      later = "33333333-3333-4333-8333-333333333333";
    const lantern::Digest key = lantern::Sha256::of(std::string_view("key"));
    PeerBook book;
    CHECK(book.pin(a, {{lantern::PeerPinMode::tls, key}, "Lea's Switch", NOW}));
    CHECK(book.pin(b, {{lantern::PeerPinMode::plain, {}}, "Noor's Switch", NOW}));
    CHECK(!book.pin("", {}) && !book.pin("not a uid", {}));   // no uid, no pin (SPEC.md L-19.5-6)
    book.set_tls_key("v1:sealed");
    CHECK(book.save(file));

    std::string text;
    paths::read_file(file, text);
    const std::string mark = "\"pins\": {";
    const size_t at = text.find(mark);
    CHECK(at != std::string::npos);
    text.insert(at + mark.size(), "\"" + later + "\":{\"mode\":\"quantum\",\"key\":\"x\"},");
    const std::string named = "\"name\": \"Lea's Switch\"";
    text.insert(text.find(named), "\"colour\":\"blue\",");
    put(file, text, false);

    PeerBook again;
    CHECK(again.load(file));
    CHECK(again.tls_key() == "v1:sealed" && again.pins().size() == 2);
    CHECK(again.pins().at(a).pin.spki == key && again.pins().at(a).name == "Lea's Switch" && again.pins().at(a).since == NOW);
    CHECK(again.pins().at(b).pin.mode == lantern::PeerPinMode::plain && !again.pins().at(b).pin.spki);
    CHECK(again.unpin(b) && !again.unpin(b));
    CHECK(again.save(file));
    paths::read_file(file, text);
    CHECK(text.find("quantum") != std::string::npos && text.find("blue") != std::string::npos && text.find(b) == std::string::npos);

    // A fingerprint cut short is no pin: the peer is asked about again.
    put(file, "{\"schema\":1,\"pins\":{\"" + a + "\":{\"mode\":\"tls\",\"spki\":\"abcd\"}}}", false);
    PeerBook cut;
    CHECK(cut.load(file) && cut.pins().empty());

    for (size_t i = cut.pins().size(); i < PeerBook::MAX_PINS; i++) {
        char uid[40];
        std::snprintf(uid, sizeof uid, "44444444-4444-4444-8444-%012zu", i);
        CHECK(cut.pin(uid, {}));
    }
    CHECK(!cut.pin(b, {}));   // full: refused, no other pin is lost
    std::remove(file.c_str());
}

// Another console takes the file over HTTPS, with the SDK's client.
void test_https(const PeerBook& book, const std::string& root, const std::string& content, const lantern::Digest& digest,
                const lantern::Ed25519Seed& seed, lantern::Clock& clock)
{
    Random random;
    CHECK(PeerTls::available());
    CHECK(!PeerTls::open("", random) && !PeerTls::open("zz", random) && !PeerTls::open("abcd", random));
    const std::string key = PeerTls::new_key(random);
    const auto tls = PeerTls::open(key, random), same = PeerTls::open(key, random), other = PeerTls::open(PeerTls::new_key(random), random);
    CHECK(tls && same && other);
    CHECK(tls->spki() == same->spki());     // the next start shows the same fingerprint
    CHECK(!(tls->spki() == other->spki()));

    PeerResponder responder(book, root, "Noor's Switch", clock, tls);
    PeerServer server(responder, 0, 0);
    responder.set_enabled(true);
    CHECK(server.start().empty());

    // The reply gives the fingerprint.
    const std::string_view asks = lantern::discovery_request(true);
    const std::string text = responder.answer_datagram(std::as_bytes(std::span(asks.data(), asks.size())));
    const auto reply = lantern::read_peer_datagram(std::as_bytes(std::span(text.data(), text.size())));
    CHECK(reply && *reply && (*reply)->tls && (*reply)->spki == tls->spki());

    // A client that connects and leaves without a word, and one that speaks plain HTTP.
    CHECK(ask(server.tcp_port(), "GET / HTTP/1.1\r\n\r\n").find("HTTP/1.1 200") == std::string::npos);

    lantern::ServerTrust server_trust;
    auto transport = lantern::mbedtls::MbedTlsTransport::create({&random, &server_trust, {}, std::chrono::milliseconds(5000)});
    CHECK(transport.has_value());
    lantern::ClientConfig config;
    config.origin = "https://shelf.example.org";
    config.user_agent = "Pulka/test";
    config.platform = "switch";
    config.random = &random;
    config.clock = &clock;
    config.trust = &server_trust;
    auto client = lantern::Client::create(*transport, config);
    CHECK(client.has_value());

    PeerAddress peer;
    peer.uid  = book.uid();
    peer.name = "Noor's Switch";
    peer.host = "127.0.0.1";
    peer.base = PEER_BASE;
    peer.port = server.tcp_port();
    peer.tls  = true;
    peer.spki = tls->spki();
    const auto signed_grant = lantern::make_grant(seed, SERVER_UID, digest, content.size(), NOW + 300);
    lantern::Grant grant;
    grant.sha256 = digest;
    grant.size   = content.size();
    grant.grant.assign(signed_grant->begin(), signed_grant->end());

    BookPins pins;
    lantern::PeerChoice answer = lantern::PeerChoice::refuse;
    std::vector<PeerQuestion> asked;
    const auto user = [&](const PeerQuestion& q) {
        asked.push_back(q);
        return answer;
    };
    {
        PeerSession session(pins, user);
        CHECK(!session.offers(*client, peer, grant));
        CHECK(asked.size() == 1 && asked[0].shown == tls->spki());   // what the other console's Preferences show
    }
    answer = lantern::PeerChoice::pin;
    {
        PeerSession session(pins, user);
        CHECK(session.offers(*client, peer, grant));
        CHECK(pins.book.pins().at(peer.uid).pin.spki == tls->spki());
        Bytes sink;
        lantern::DownloadState state;
        const lantern::DownloadTarget target{"https://shelf.example.org/a.nro", content.size(), digest};
        CHECK(client->download_from_peer(peer.endpoint(), grant, target, state, sink, session.trust()).has_value());
        CHECK(sink.got == content);
    }
    server.stop();

    // The same console with another key: the pin does not match.
    PeerResponder changed(book, root, "Noor's Switch", clock, other);
    PeerServer second(changed, 0, 0);
    changed.set_enabled(true);
    CHECK(second.start().empty());
    peer.port = second.tcp_port();
    peer.spki = other->spki();
    answer = lantern::PeerChoice::refuse;
    asked.clear();
    PeerSession session(pins, user);
    CHECK(!session.offers(*client, peer, grant));
    CHECK(asked.size() == 1 && asked[0].state == lantern::PeerState::changed && asked[0].pinned == tls->spki() &&
          asked[0].shown == other->spki());
    second.stop();
}

std::string body_of(const std::string& answer)
{
    const size_t i = answer.find("\r\n\r\n");
    return i == std::string::npos ? std::string() : answer.substr(i + 4);
}

std::string get(const std::string& method, const std::string& hex_sha, const std::string& grant, const std::string& extra = "")
{
    return method + " /lantern/v1/blobs/sha256/" + hex_sha + " HTTP/1.1\r\nHost: x\r\nLantern-Grant: " + grant + "\r\n" + extra + "\r\n";
}
}   // namespace

int main()
{
    char tmpl[] = "/tmp/lantern_peers_serve_XXXXXX";
    const std::string root = ::mkdtemp(tmpl);
    ::mkdir((root + "/switch").c_str(), 0755);

    // A file this console holds.
    std::string content(100'000, '\0');
    for (size_t i = 0; i < content.size(); i++) content[i] = (char)(i * 31 + 7);
    const std::string file_path = root + "/switch/a.nro";
    {
        put(file_path, content, false);
    }
    const lantern::Digest digest = lantern::Sha256::of(content);
    const lantern::Ed25519Seed seed{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32};
    const lantern::PublicKey key = lantern::ed25519_public_key(seed);

    // ---- the book
    PeerBook book;
    const uint8_t random16[16] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6};
    book.set_uid(uuid_from(random16));
    book.set_server(SERVER_UID, hex_key(key));
    book.set_server("not-a-key", "zz");   // refused
    book.hold({hex(digest), content.size(), "/switch/a.nro"});
    book.hold({"nothex", 1, "/switch/b.nro"});   // refused
    CHECK(book.servers().size() == 1 && book.held().size() == 1);
    const std::string book_file = root + "/peers.json";
    CHECK(book.save(book_file));
    {
        // A key this version does not know stays when it writes.
        std::string text;
        paths::read_file(book_file, text);
        text.insert(text.rfind('}'), ",\"later\":42");
        put(book_file, text, false);
        PeerBook again;
        CHECK(again.load(book_file));
        CHECK(again.uid() == book.uid() && again.held().size() == 1 && again.servers().count(SERVER_UID) == 1);
        CHECK(again.save(book_file));
        paths::read_file(book_file, text);
        CHECK(text.find("\"later\"") != std::string::npos);
        // A newer schema is read as empty and never written over.
        put(book_file, "{\"schema\":2,\"uid\":\"x\"}", false);
        PeerBook newer;
        CHECK(newer.load(book_file) && newer.newer && newer.uid().empty());
        CHECK(!newer.save(book_file));
    }

    test_pins(root + "/pins.json");

    // ---- the responder over its sockets
    FixedClock clock;
    test_https(book, root, content, digest, seed, clock);
    PeerResponder responder(book, root, "Noor's Switch", clock);
    PeerServer server(responder, 0, 0);
    responder.set_enabled(true);
    CHECK(server.start().empty());
    const uint16_t tcp = server.tcp_port();

    // Discovery: only a datagram that asks for peers is answered.
    {
        const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(server.udp_port());
        ::inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
        timeval tv{1, 0};
        ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        const std::string_view plain = lantern::discovery_request(false);
        ::sendto(fd, plain.data(), plain.size(), 0, (sockaddr*)&a, sizeof a);
        char buffer[2048];
        CHECK(::recv(fd, buffer, sizeof buffer, 0) < 0);   // no answer to a plain request
        const std::string_view asks = lantern::discovery_request(true);
        ::sendto(fd, asks.data(), asks.size(), 0, (sockaddr*)&a, sizeof a);
        const ssize_t n = ::recv(fd, buffer, sizeof buffer, 0);
        CHECK(n > 0);
        if (n > 0) {
            const auto reply = lantern::read_peer_datagram(std::as_bytes(std::span(buffer, (size_t)n)));
            CHECK(reply && *reply);
            if (reply && *reply) {
                CHECK(std::string((*reply)->uid) == book.uid());
                CHECK((*reply)->port == tcp);
                CHECK(lantern::peer_serves(**reply, SERVER_UID));
            }
        }
        ::close(fd);
    }

    const std::string sha = hex(digest);
    const auto grant = lantern::make_grant(seed, SERVER_UID, digest, content.size(), NOW + 300);
    CHECK(grant.has_value());
    const std::string g(grant->begin(), grant->end());

    // The whole file.
    {
        const std::string a = ask(tcp, get("GET", sha, g));
        CHECK(a.rfind("HTTP/1.1 200", 0) == 0);
        CHECK(body_of(a) == content);
        CHECK(a.find("Accept-Ranges: bytes") != std::string::npos);
    }
    // A range.
    {
        const std::string a = ask(tcp, get("GET", sha, g, "Range: bytes=10-19\r\n"));
        CHECK(a.rfind("HTTP/1.1 206", 0) == 0);
        CHECK(body_of(a) == content.substr(10, 10));
    }
    // HEAD: headers, no body.
    {
        const std::string a = ask(tcp, get("HEAD", sha, g));
        CHECK(a.rfind("HTTP/1.1 200", 0) == 0 && body_of(a).empty());
    }
    // A grant that is not for this file, or not valid.
    {
        const lantern::Digest other = lantern::Sha256::of(std::string_view("other"));
        const auto wrong = lantern::make_grant(seed, SERVER_UID, other, 5, NOW + 300);
        const std::string a = ask(tcp, get("GET", sha, std::string(wrong->begin(), wrong->end())));
        CHECK(a.rfind("HTTP/1.1 403", 0) == 0);
        CHECK(a.find("WWW-Authenticate") == std::string::npos);
        CHECK(ask(tcp, get("GET", sha, "garbage")).rfind("HTTP/1.1 403", 0) == 0);
        const auto old = lantern::make_grant(seed, SERVER_UID, digest, content.size(), NOW - 10);
        CHECK(ask(tcp, get("GET", sha, std::string(old->begin(), old->end()))).rfind("HTTP/1.1 403", 0) == 0);
    }
    // A file it does not hold.
    {
        const lantern::Digest other = lantern::Sha256::of(std::string_view("other"));
        const auto ok = lantern::make_grant(seed, SERVER_UID, other, 5, NOW + 300);
        const std::string a = ask(tcp, get("GET", hex(other), std::string(ok->begin(), ok->end())));
        CHECK(a.rfind("HTTP/1.1 404", 0) == 0);
    }
    // The file changed on the card: no longer held whole.
    {
        put(file_path, "x", true);
        PeerResponder again(book, root, "n", clock);
        again.set_enabled(true);
        CHECK(again.answer_request(get("GET", sha, g), "127.0.0.1").head.rfind("HTTP/1.1 404", 0) == 0);
    }
    // The console's parental controls refuse the exchange: no search is
    // answered and a connection gets nothing, until they allow it again.
    {
        put(file_path, content, false);
        std::atomic<bool> allowed{false};
        PeerResponder     held_back(book, root, "n", clock);
        held_back.set_enabled(true);
        held_back.set_allowed([&allowed] { return allowed.load(); });
        const auto asks = std::as_bytes(std::span<const char>(lantern::discovery_request(true)));
        CHECK(held_back.answer_datagram(asks).empty());
        PeerServer other(held_back, 0, 0);
        CHECK(other.start().empty());
        CHECK(ask(other.tcp_port(), get("GET", sha, g)).empty());
        allowed = true;
        CHECK(!held_back.answer_datagram(asks).empty());
        CHECK(body_of(ask(other.tcp_port(), get("GET", sha, g))) == content);
        other.stop();

        // Refused in the middle of a file: it is cut there.
        std::atomic<int> left{3};
        held_back.set_allowed([&left] { return left-- > 0; });
        PeerServer cut(held_back, 0, 0);
        CHECK(cut.start().empty());
        const std::string a = ask(cut.tcp_port(), get("GET", sha, g));
        CHECK(a.rfind("HTTP/1.1 200", 0) == 0);
        CHECK(!body_of(a).empty() && body_of(a).size() < content.size());
    }
    // Off: every request is 403, and no datagram is answered.
    {
        responder.set_enabled(false);
        CHECK(ask(tcp, get("GET", sha, g)).rfind("HTTP/1.1 403", 0) == 0);
        const std::string_view asks = lantern::discovery_request(true);
        CHECK(responder.answer_datagram(std::as_bytes(std::span(asks.data(), asks.size()))).empty());
    }
    server.stop();

    std::remove(file_path.c_str());
    std::remove(book_file.c_str());
    ::rmdir((root + "/switch").c_str());
    ::rmdir(root.c_str());
    return CHECK_DONE("lantern_peers_serve");
}
