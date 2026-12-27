// The console that gives, for the suites where another takes from it (tests/lantern_given, tests/direct_link_transfer):
// an invented game installed, its map kept, the peers' service over HTTPS with its server's card.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>

#include "../install/fake_console.hpp"
#include "../install/packages.hpp"
#include "check.h"
#include "install/given.hpp"
#include "lantern_app/given_games.hpp"
#include "lantern_app/peer_book.hpp"
#include "lantern_app/peer_service.hpp"
#include "lantern_app/peers.hpp"
#include "temp_dir.hpp"

namespace given_test
{
using namespace lantern_app;
using namespace test_install;

// Where the other console is said to be (SPEC.md L-19.5-1: a private network); each suite brings it back to this machine.
constexpr const char* NEARBY = "192.168.77.20";

constexpr const char* SERVER_UID = "6f1c2a8e-4b7d-4e2a-9c31-8d5e2f0a7b14";
constexpr int64_t     NOW = 1'800'000'000;
constexpr uint64_t    CHUNK = 65536;

struct FixedClock final : lantern::Clock
{
    int64_t now = NOW;
    // `runs`: the time goes on from `now`, for what counts by the second (the requests a console takes).
    bool runs = false;
    std::chrono::steady_clock::time_point began = std::chrono::steady_clock::now();
    int64_t unix_seconds() override
    {
        return this->now + (this->runs ? std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - this->began).count() : 0);
    }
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
Title game(bool card, uint32_t program = 1u << 20)
{
    Title t = application(false);
    t.program = content_nca(0, program, "an invented game", card ? 1 : 0);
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
    int64_t     now = NOW;
    bool        away = false;
    std::string kept;
    lantern::WithdrawnAnswer ask_withdrawn() override
    {
        lantern::WithdrawnAnswer a;
        if (this->away) return a;
        lantern::Withdrawn nothing;
        nothing.iat = this->now - 60;
        const auto text = lantern::sign_withdrawn(seed_of(4), SERVER_UID, nothing);
        a.status = 200;
        a.body.assign(text->data(), text->size());
        a.date = this->now;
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
    explicit Giver(bool card, bool everyone = false, bool with_card = true, bool https = true, int64_t now = NOW, uint32_t program = 1u << 20)
    {
        this->clock.now = this->home.now = now;
        this->package = card ? xci(game(true, program)) : nsp(game(false, program));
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
            claims.iat = now - 10;
            claims.exp = now + 86400;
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

    // The app opened again: the sharing service, on ports of its own.
    void restart()
    {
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

}   // namespace given_test
