// A package fetched whole into a file on the SD card by the Lantern client
// (SPEC.md § 6.6), for the downloads fetched ahead: signed requests, the
// file's size and SHA-256 checked as it is written, resumed from what a file
// already holds.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "lantern_app/file_chunks.hpp"
#include "lantern_app/peer_session.hpp"
#include "lantern_app/peers.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"

namespace lantern_app
{

struct PackageRequest
{
    std::string url;      // https://, an address of the server
    uint64_t    size = 0;
    std::string sha256;   // 64 hex digits
    // Peers that may hold the file (SPEC.md 19.5): asked first, each for
    // the whole file or the chunks it holds, then the server. What a peer
    // gives is checked as anything else is; a peer that fails is passed by.
    std::vector<PeerAddress> peers;
    // Which of them may be used, as the user says (SPEC.md 19.6): without it
    // no peer is asked. It lives for the one package.
    PeerSession* trust = nullptr;
    // Whether the caller waits for its turn when the server has too many downloads at once (SPEC.md § 25): the server
    // is told so, and what reads the package then ends with IN_LINE, the console's place kept (lantern_kit/line).
    // Without it a full server sends the bytes slowly.
    bool in_turn = false;
    // The server's list of the file's chunks: each is then checked before it is kept, and the server's mirrors are asked
    // first. Nothing: read as it comes, checked whole.
    std::optional<library::ChunkList> chunks = std::nullopt;
    // What is known of them, kept from one server to the next that has the file. Null: this server's alone.
    SharedIndex* index = nullptr;
    // The server is away: the file is read from its mirrors by this permit, and nothing of it from the server, whose answer
    // ends the reading (SERVER_BACK). Null: from the server.
    Permit without = nullptr;
    // A server that sends nothing for this long is given up; 0: the transport's own time.
    std::chrono::milliseconds patience{0};
    bool beside = false;   // read beside another server (install/two_sources), whose word on its pace is the one kept
};

struct PackageResult
{
    bool        ok = false;
    bool        stopped = false;   // `stop` was set: the file keeps what was written
    std::string why;
    std::string from_peer;   // the peer that gave the whole file, if one did (its name, else its address)
    uint64_t    from_mirrors = 0;   // the bytes the server's mirrors gave
};

// A client of `server` for a package at `url`: made, handshaken, signed in;
// null with `why` when the url is not the server's, it is not the one that
// was paired, or the client could not be made. `pace`, which must outlive it:
// a download then waits for a server that asks to come back later. `in_turn`:
// PackageRequest's, for which it takes a LineWatch.
std::unique_ptr<lantern::Client> open_client(lantern_kit::Platform& platform, const lantern_kit::Server& server, const std::string& url,
                                             std::string* why, lantern::PaceWatch* pace = nullptr, bool in_turn = false);

// Whether `server` would send the file at `url` now rather than have this console wait: asked of it, no place taken.
bool sends_now(lantern_kit::Platform& platform, const lantern_kit::Server& server, const std::string& url);

// Whether mirrors of `server` hold the file of `request` and it has a list of its chunks to check them by (SPEC.md § 19.7):
// a grant and the list are asked, which wait in no line.
bool mirrors_have(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request);

// The same for a package read by ranges (range_source.hpp). The first link
// goes over the platform's transport and sets its trust; `another`: one more
// beside it, from any thread, one at a time. `in_turn`: PackageRequest's; `stop` ends its waits. A server that asks to come
// back later is not waited for by the client: who reads sees to it. `patience`: PackageRequest's.
struct RangeLink;
std::unique_ptr<RangeLink> open_link(lantern_kit::Platform& platform, const lantern_kit::Server& server, const std::string& url,
                                     bool another, std::string* why, bool in_turn = false, const std::atomic<bool>* stop = nullptr,
                                     std::chrono::milliseconds patience = {});
// The first link of a server read beside another one, null with why not: only when it sends files now, nobody waiting in its
// line, where this console takes no place.
std::unique_ptr<RangeLink> open_link_beside(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                                            std::string* why, const std::atomic<bool>* stop);

// The same for a file read by `request.without` while the server is away: no handshake, nor a place in its line.
std::unique_ptr<RangeLink> open_away_link(lantern_kit::Platform& platform, const lantern_kit::Server& server, const std::string& url,
                                          bool another, std::string* why, const std::atomic<bool>* stop = nullptr);
// The server took this console's permit back, or said so of its access: what is kept of it goes (SPEC.md L-27.6-2).
void permit_ends(const lantern_kit::Server& server, const lantern::Error& error);

// What is told of the waits, and asked, on any thread (RangeSource::Options).
struct Waits
{
    std::function<void(std::chrono::seconds)> later = nullptr;
    std::function<bool()>                     stay = nullptr;
    std::function<void(bool)>                 held = nullptr;
    std::function<bool()>                     other = nullptr;
    std::chrono::seconds                      longest{600};
};

// `request` read over `first` and, when it takes more, other links of the same
// kind, `connections` at most, `piece` bytes a request (piece_for); given up at once when `stop` is set. By the chunks of
// `file`, when there is one. Must not outlive `platform`.
class RangeSource;
std::unique_ptr<RangeSource> open_ranges(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                                         std::unique_ptr<RangeLink> first, int connections, uint64_t piece, const std::atomic<bool>* stop,
                                         Waits waits = {}, std::unique_ptr<lantern::FileSources> file = nullptr);
// The same read by `request.without`, from `file` (find_away), which has a list of its chunks.
std::unique_ptr<RangeSource> open_away_ranges(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                                              std::unique_ptr<RangeLink> first, int connections, uint64_t piece, const std::atomic<bool>* stop,
                                              std::unique_ptr<AwayFile> file);
SharedIndex::FoundAway find_away(lantern::Client& client, const lantern_kit::Server& server, const PackageRequest& request);
// The chunks of `request` on `server`, asked over `client` (PackageRequest::index, else for this server alone).
SharedIndex::Found find_chunks(lantern::Client& client, const lantern_kit::Server& server, const PackageRequest& request);

// Fetches `request` from `server` into `path` (created, or taken up where it
// stands: its bytes are hashed again first). `progress(bytes)` is told as the
// file grows; `stop` ends the transfer. On success the file is exactly the
// package; on a size or SHA-256 that does not match it is emptied. With the
// file's chunks, each is checked before it is written: when one does not match
// (install::Source::WRONG_BYTES) what the file holds is right, and kept.
PackageResult fetch_package(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                            const std::string& path, const std::atomic<bool>* stop,
                            const std::function<void(uint64_t)>& progress);

// The package of `request`, put together from the chunks of `seed_files`
// that are already on the console and the ranges of the rest (SPEC.md
// 22.3), checked as `fetch_package` does. `chunks_url` is the package's
// chunk index, `chunks_size` and `chunks_sha256` its own. Without a usable
// seed or index, it reads the package whole, as `fetch_package` does. Seeds
// are held in memory: files over MAX_SEED_BYTES together are left out.
struct DeltaResult;

DeltaResult fetch_package_delta(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                                const std::string& chunks_url, uint64_t chunks_size, const std::string& chunks_sha256,
                                const std::vector<std::string>& seed_files, const std::string& path,
                                const std::atomic<bool>* stop, const std::function<void(uint64_t)>& progress);

}   // namespace lantern_app
