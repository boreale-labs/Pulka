// Two consoles linked by radio, no server around them (SPEC.md § 19.8): the taker joins over the simulated radio
// (util/direct_link), finds the giver at the link's address, opens the game by the permit its server signed, installs it
// as a download does (download_sources, the installer) and checks every content. The giver closes mid-way: the install
// stops where it stands, and goes on from there once linked again. The giver runs the real sharing service over HTTPS;
// only the addresses of the link are brought back to this machine (the suite is linked with --wrap=connect,sendto,recvfrom).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <chrono>
#include <cstdlib>
#include <thread>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "../lantern_given/giver.hpp"
#include "action/download_sources.hpp"
#include "download/recovery.hpp"
#include "install/relay_source.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_app/without_server.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "mbedtls_transport.hpp"
#include "util/direct_link.hpp"

using namespace given_test;

// What util/direct_link asks of the console, off one.
extern "C" bool platform_random(void* buf, size_t size)
{
    FILE*        f = std::fopen("/dev/urandom", "rb");
    const size_t n = f ? std::fread(buf, 1, size, f) : 0;
    if (f) std::fclose(f);
    return n == size;
}
extern "C" bool platform_set_auto_sleep_disabled(bool) { return true; }

// The addresses the simulated radio gives the two consoles, and the port peers are looked for on.
constexpr const char* GIVER_ON_LINK = "169.254.77.1";
constexpr uint16_t    LOOKED_FOR_ON = 47115;
static uint16_t       s_giver_udp = 0;

static bool is(const sockaddr* a, const char* host)
{
    in_addr wanted{};
    ::inet_pton(AF_INET, host, &wanted);
    return a && a->sa_family == AF_INET && reinterpret_cast<const sockaddr_in*>(a)->sin_addr.s_addr == wanted.s_addr;
}
static sockaddr_in here(const sockaddr* a, uint16_t port)
{
    sockaddr_in to = *reinterpret_cast<const sockaddr_in*>(a);
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (port) to.sin_port = htons(port);
    return to;
}
extern "C" int __real_connect(int, const sockaddr*, socklen_t);
extern "C" int __wrap_connect(int fd, const sockaddr* address, socklen_t length)
{
    if (!is(address, GIVER_ON_LINK)) return __real_connect(fd, address, length);
    const sockaddr_in to = here(address, 0);
    return __real_connect(fd, reinterpret_cast<const sockaddr*>(&to), sizeof to);
}
extern "C" ssize_t __real_sendto(int, const void*, size_t, int, const sockaddr*, socklen_t);
extern "C" ssize_t __wrap_sendto(int fd, const void* data, size_t n, int flags, const sockaddr* address, socklen_t length)
{
    if (!is(address, GIVER_ON_LINK)) return __real_sendto(fd, data, n, flags, address, length);
    const sockaddr_in to = here(address, ntohs(reinterpret_cast<const sockaddr_in*>(address)->sin_port) == LOOKED_FOR_ON ? s_giver_udp : 0);
    return __real_sendto(fd, data, n, flags, reinterpret_cast<const sockaddr*>(&to), sizeof to);
}
extern "C" ssize_t __real_recvfrom(int, void*, size_t, int, sockaddr*, socklen_t*);
extern "C" ssize_t __wrap_recvfrom(int fd, void* data, size_t n, int flags, sockaddr* from, socklen_t* length)
{
    const ssize_t got = __real_recvfrom(fd, data, n, flags, from, length);
    if (got >= 0 && from && from->sa_family == AF_INET) {
        auto* a = reinterpret_cast<sockaddr_in*>(from);
        if (ntohs(a->sin_port) == s_giver_udp) ::inet_pton(AF_INET, GIVER_ON_LINK, &a->sin_addr);
    }
    return got;
}

namespace
{
constexpr uint32_t PROGRAM = 8u << 20;

struct Store final : lantern::CredentialStore
{
    lantern::Result<std::optional<lantern::Credentials>> load(std::string_view, lantern::Allocator allocator) override
    {
        lantern::Credentials c(allocator);
        c.token = "lt_noor-0123456789";
        lantern::KeySeed seed{};
        seed.fill(7);
        c.key = seed;
        return std::optional<lantern::Credentials>(std::move(c));
    }
    lantern::Result<void> store(std::string_view, const lantern::Credentials&) override { return {}; }
    lantern::Result<void> erase(std::string_view) override { return {}; }
};

std::unique_ptr<lantern::Transport> transport_over(lantern::RandomSource& random, lantern::ServerTrust& trust)
{
    auto made = lantern::mbedtls::MbedTlsTransport::create({&random, &trust, {}, std::chrono::milliseconds(3000)});
    REQUIRE(made.has_value());
    return std::make_unique<lantern::mbedtls::MbedTlsTransport>(std::move(*made));
}
}   // namespace

namespace lantern_kit
{
Platform::Platform()
{
    sim_store_ = std::make_unique<Store>();
    transport_ = transport_over(random_, trust_);
    env_ = std::make_unique<Env>(Env{ *transport_, trust_, random_, clock_, "Pulka/test", "switch", "" });
}
Platform::Lane Platform::lane()
{
    Lane lane;
    lane.trust = std::make_unique<lantern::ServerTrust>();
    lane.transport = transport_over(random_, *lane.trust);
    lane.ok = true;
    return lane;
}
void Platform::close_idle() {}
}   // namespace lantern_kit

namespace
{
std::string address_of(uint32_t ip)
{
    char text[16];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 0xFF, (ip >> 8) & 0xFF, ip & 0xFF);
    return text;
}

// The radio's link, as the screen makes it: joined on a press, then the console at its other end is the one asked.
void link_up()
{
    direct_link::set_allowed(true);
    REQUIRE(direct_link::join() == direct_link::End::None);
    direct_link::Status status;
    for (int n = 0; n < 200; n++) {
        direct_link::step();
        status = direct_link::status();
        if (status.phase == direct_link::Phase::Linked) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    REQUIRE(status.phase == direct_link::Phase::Linked);
    CHECK(address_of(status.other) == GIVER_ON_LINK);
    lantern_app::set_link([host = address_of(status.other)](const std::string& uid) { return lantern_app::peers_at(uid, host); });
}

void link_down()
{
    lantern_app::set_link({});
    direct_link::close();
    for (int n = 0; n < 200 && direct_link::busy(); n++) {
        direct_link::step();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    CHECK(!direct_link::busy());
}

// One run of the download of `giver`'s game on the taking console, as download_job makes it: from its server (`club`,
// which nobody answers), without it, installed, paused where it stands when the transfer is cut.
struct Run
{
    install::Done done = std::unexpected(std::string("not run"));
    bool          paused = false;
    uint64_t      bytes = 0;   // read from the other console
};
Run run(const Giver& giver, const lantern_kit::Server& club, FakeConsole& console, std::optional<Journal>& journal,
        const std::function<void(uint64_t done, uint64_t total)>& each = {})
{
    const std::string     url = club.lan_url + "files/game.nsp";
    const auto            sha = lantern::to_hex(giver.sha256);
    const std::string     sha256(sha.data(), sha.size());
    download_sources::Options o;
    o.request = { url, giver.package.size(), sha256, {} };
    o.own = { club.id, club.name, url,
              library::ChunkList{ club.lan_url + "chunks/game", giver.index.size(), std::string(lantern::to_hex(lantern::Sha256::of(giver.index)).data(), 64) } };
    o.connections = 2;   // more than one, as on a console: the giver takes one upload at a time and has the other wait
    o.piece = CHUNK;
    o.waits.stay = []() { return false; };
    // The setting "continue with its mirrors" off: the link alone is why the server is done without.
    o.without = lantern_app::without_wanted(false);
    download_sources::Supplies supplies(std::move(o));
    install::RelaySource       relay(giver.package.size(), [&supplies](const install::RelaySource::Failure* failed) { return supplies.next(failed); });

    Run               out;
    std::atomic<bool> pause{ false };
    InstallCallbacks  cb;
    cb.pause = &pause;
    cb.journal = [&](const Journal& j) { journal = j; };
    cb.progress = [&](uint64_t done, uint64_t total, const std::string&) {
        if (each) each(done, total);
    };
    // download_job's CutSource: a transfer cut pauses the install, its journal kept.
    struct Cut final : install::Source
    {
        install::Source&   in;
        std::atomic<bool>& pause;
        Cut(install::Source& s, std::atomic<bool>& p) : in(s), pause(p) {}
        uint64_t      size() const override { return in.size(); }
        install::Done watch(install::Done d)
        {
            if (!d && download::no_answer(download::cause_of(d.error()))) pause = true;
            return d;
        }
        install::Done read(uint64_t at, uint8_t* to, size_t n) override { return watch(in.read(at, to, n)); }
        install::Done stream(uint64_t at, uint64_t n, const std::function<bool(const uint8_t*, size_t)>& sink) override
        {
            return watch(in.stream(at, n, sink));
        }
        bool again(uint64_t at, uint64_t n, bool blame) override { return in.again(at, n, blame); }
        void compared(bool same) override { in.compared(same); }
    } cut(relay, pause);

    const auto pkg = package_open(cut);
    if (!pkg) {
        out.done = std::unexpected(pkg.error());
        return out;
    }
    Installer installer(cut, *pkg, console, test_keys(), { SignaturePolicy::Off, false }, cb);
    if (journal) installer.resume_from(*journal);
    if (const auto ready = installer.prepare(); !ready) {
        out.done = std::unexpected(ready.error());
        return out;
    }
    out.done = installer.run();
    out.paused = installer.paused();
    out.bytes = supplies.stats().bytes;
    return out;
}

void test_taken_cut_and_resumed()
{
    const auto now = (std::int64_t)std::time(nullptr);
    Giver      giver(false, false, true, true, now, PROGRAM);
    // The link's addresses, which only a link lets it answer.
    giver.responder->set_links(true);
    giver.clock.runs = true;
    s_giver_udp = giver.server->udp_port();

    // The taking console: paired with the same server, which does not answer any more; its permit kept.
    TempDir             tmp{ "direct_link_transfer", TempDir::Enter };
    lantern_kit::Server club;
    club.id = "club";
    club.name = "The club";
    club.lan_url = "https://127.0.0.1:9/";   // nobody listens there
    club.uid = SERVER_UID;
    std::string why;
    REQUIRE(lantern_kit::save_servers({ club }, &why));
    lantern_app::Fetched kept_with;
    kept_with.uid = SERVER_UID;
    auto kept = std::make_shared<lantern::KeptPermit>();
    kept->uid = SERVER_UID;
    kept->key = lantern::ed25519_public_key(seed_of(4));
    kept->files.push_back(giver.sha256);
    lantern::PermitClaims claims;
    std::string_view("account1").copy(claims.account_text.data(), 8);
    claims.account_size = 8;
    claims.count = 1;
    claims.iat = now - 3600;
    claims.exp = now + 3600;
    claims.key = lantern::DeviceKey::from_seed(seed_of(7)).public_key();
    claims.root = lantern::files_root(kept->files);
    kept->permit = *lantern::sign_permit(seed_of(4), SERVER_UID, claims);
    kept->claims = claims;
    kept->asked = now - 3600;
    kept->peers = true;
    kept_with.permit = kept;
    REQUIRE(lantern_app::keep_catalogue("club", kept_with).empty());

    FakeConsole            console;
    console.space = 1u << 30;
    std::optional<Journal> journal;

    // Not linked, and the setting off: nothing is read from anybody.
    CHECK(!run(giver, club, console, journal).done.has_value() && giver.server->accepted() == 0);

    // Linked: the giver closes Pulka half-way.
    link_up();
    std::thread closer;
    uint64_t    stood = 0;
    const Run   first = run(giver, club, console, journal, [&](uint64_t done, uint64_t total) {
        if (done < total / 2 || closer.joinable()) return;
        stood = done;
        closer = std::thread([&]() { giver.server->stop(); });
    });
    if (closer.joinable()) closer.join();
    link_down();
    if (!CHECK(stood > 0)) std::printf("first run: %s\n", first.done ? "ok" : first.done.error().c_str());
    CHECK(!first.done.has_value());
    if (!CHECK(first.paused)) std::printf("first run failed for good: %s\n", first.done ? "ok" : first.done.error().c_str());
    CHECK(journal.has_value());

    // Opened again, linked again: it goes on from where it stood.
    giver.restart();
    s_giver_udp = giver.server->udp_port();
    link_up();
    const Run second = run(giver, club, console, journal);
    link_down();
    if (!CHECK(second.done.has_value())) std::printf("second run: %s\n", second.done.error().c_str());
    // Installed, every content checked, the same as on the console that gave it.
    CHECK(console.contents == giver.console.contents);
    if (!CHECK(second.bytes < giver.package.size() * 3 / 4)) std::printf("read again: %llu of %zu\n", (unsigned long long)second.bytes, giver.package.size());
    direct_link::shutdown();
}
}   // namespace

int main()
{
    test_taken_cut_and_resumed();
    return CHECK_DONE("direct link: a game taken whole from a console linked by radio, cut half-way and resumed, installed the same");
}
