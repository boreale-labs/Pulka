// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/package.hpp"
#include "lantern_app/why.hpp"

#include "lantern_app/delta.hpp"
#include "lantern_app/file_sink.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_app/line_watch.hpp"
#include "lantern_app/nup_place.hpp"
#include "lantern_app/range_source.hpp"
#include "lantern_kit/line.hpp"
#include "lantern_kit/maintenance.hpp"
#include "util/clear_link.hpp"
#include "util/klog.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
uint64_t size_of(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 ? (uint64_t)st.st_size : 0;
}

// The SHA-256 state after the first `have` bytes of the file.
bool hash_prefix(const std::string& path, uint64_t have, lantern::Sha256::State* out)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        klog::warn("download", "resume: cannot open the partial file to hash its prefix");
        return false;
    }
    lantern::Sha256 sha;
    std::array<std::byte, 64 * 1024> buf;
    uint64_t left = have;
    while (left > 0) {
        const size_t n = std::fread(buf.data(), 1, (size_t)std::min<uint64_t>(left, buf.size()), f);
        if (n == 0) {
            std::fclose(f);
            klog::warn("download", "resume: partial file ended {} bytes short while hashing", left);
            return false;
        }
        sha.update(std::span<const std::byte>(buf.data(), n));
        left -= n;
    }
    std::fclose(f);
    *out = sha.state();
    return true;
}

std::string origin_of(const std::string& url)
{
    const size_t scheme = url.find("://");
    if (scheme == std::string::npos) return "";
    const size_t slash = url.find('/', scheme + 3);
    return url.substr(0, slash);
}

std::string without_slash(std::string u)
{
    while (!u.empty() && u.back() == '/') u.pop_back();
    return u;
}
}   // namespace

namespace
{
bool on_server(const lantern_kit::Server& server, const std::string& url, std::string* why)
{
    // The token goes to the server's own addresses only.
    const std::string origin = origin_of(url);
    if (lantern_kit::stays_away(server.uid)) {
        *why = lantern_kit::away_for_service(server.uid) ? library::SERVICE_OFF : library::TERMS_REFUSED;
        klog::debug("download", "package link: not opened, the server is left alone");
        return false;
    }
    const bool        ours = origin == without_slash(origin_of(server.lan_url)) || origin == without_slash(origin_of(server.wan_url));
    if (!origin.empty() && ours && !server.uid.empty()) return true;
    *why = "this package is not on a server this console is paired with";
    klog::warn("download", "package link refused: origin={} ours={} uid={}", !origin.empty(), ours, !server.uid.empty());
    return false;
}

void trust_server(lantern::ServerTrust& trust, lantern::CredentialStore& store, const lantern_kit::Server& server)
{
    trust.require_ca();
    if (const auto kept = store.load(server.uid, {}); kept && *kept && (*kept)->spki) trust.pin(*(*kept)->spki);
}

std::unique_ptr<lantern::Client> made(lantern::Transport& transport, const lantern::ClientConfig& config, std::string* why)
{
    auto client = lantern::Client::create(transport, config);
    if (client) return std::make_unique<lantern::Client>(std::move(*client));
    *why = why_of(client.error());
    klog::warn("download", "package link: client not created: {}", *why);
    return nullptr;
}

// A client over `transport` for a server that is away: with this console's access and key, no handshake asked.
std::unique_ptr<lantern::Client> away_client(Platform& platform, lantern::Transport& transport, lantern::ServerTrust* trust,
                                             const lantern_kit::Server& server, const std::string& url, std::string* why, lantern::PaceWatch* pace)
{
    Env&                  env = platform.env();
    const std::string     origin = origin_of(url);
    lantern::ClientConfig config;
    config.origin       = origin;
    config.plain_http   = clear_link::allowed(origin);
    config.user_agent   = env.user_agent;
    config.platform     = env.platform;
    config.random       = &env.random;
    config.clock        = &env.clock;
    config.trust        = trust;
    config.pace         = pace;
    config.longest_wait = std::chrono::seconds(0);
    const auto access = platform.store().load(server.uid, {});
    if (!access || !*access || !(*access)->key) {
        *why = "this console has no key of its own for the server";
        klog::warn("download", "without the server: {}", *why);
        return nullptr;
    }
    auto client = made(transport, config, why);
    if (!client) return nullptr;
    if (const auto set = client->set_credentials((*access)->token, lantern::DeviceKey::from_seed(*(*access)->key)); !set) {
        *why = why_of(set.error());
        klog::warn("download", "without the server: this console's access is not usable: {}", *why);
        return nullptr;
    }
    return client;
}

// A client over `transport`, its server recognised. `trust`: the transport's,
// for signing in to pin the key again; null when others use it meanwhile.
std::unique_ptr<lantern::Client> greet(Env& env, lantern::Transport& transport, lantern::ServerTrust* trust,
                                       const lantern_kit::Server& server, const std::string& url, std::string* why,
                                       lantern::PaceWatch* pace = nullptr, bool in_turn = false, bool waits = true)
{
    const std::string     origin = origin_of(url);   // outlives config, which only views it
    lantern::ClientConfig config;
    config.origin     = origin;
    config.plain_http = clear_link::allowed(origin);   // the person accepted that server, or no client is made
    config.user_agent = env.user_agent;
    config.platform   = env.platform;
    config.random     = &env.random;
    config.clock      = &env.clock;
    config.trust      = trust;
    config.pace       = pace;
    if (!waits) config.longest_wait = std::chrono::seconds(0);
    config.maintenance = lantern_kit::maintenance::shared(server.uid);   // one for all that talks to this server
    config.line       = in_turn ? lantern_kit::line::shared(server.uid) : nullptr;
    auto link         = made(transport, config, why);
    if (!link) return nullptr;
    const auto shake = link->handshake();
    if (!shake || !*shake) {
        *why = shake ? "the server speaks a newer version of Lantern than this one reads" : why_of(shake.error());
        klog::warn("download", "package link: handshake: {}", *why);
        return nullptr;
    }
    if (std::string((*shake)->uid) != server.uid) {
        *why = "this is another server than the one that was paired";
        klog::warn("download", "package link: {}", *why);
        return nullptr;
    }
    return link;
}

std::unique_ptr<lantern::Client> open_over(Platform& platform, lantern::Transport& transport, const lantern_kit::Server& server,
                                           const std::string& url, std::string* why, lantern::PaceWatch* pace = nullptr, bool in_turn = false,
                                           bool waits = true)
{
    if (!on_server(server, url, why)) return nullptr;
    klog::debug("download", "package link: opening a client to the server's own address{}",
                clear_link::is_plain(url) ? ", without encryption" : "");
    Env& env = platform.env();
    trust_server(env.trust, platform.store(), server);
    auto link = greet(env, transport, &env.trust, server, url, why, pace, in_turn, waits);
    if (!link) return nullptr;
    if (sign_in(*link, platform.store(), why) != Status::Ok) {
        klog::warn("download", "package link: sign-in: {}", *why);
        return nullptr;
    }
    klog::verbose("download", "package link: signed in");
    return link;
}
}   // namespace

std::unique_ptr<lantern::Client> open_client(Platform& platform, const lantern_kit::Server& server, const std::string& url,
                                             std::string* why, lantern::PaceWatch* pace, bool in_turn)
{
    return open_over(platform, platform.env().transport, server, url, why, pace, in_turn);
}

bool sends_now(Platform& platform, const lantern_kit::Server& server, const std::string& url)
{
    std::string why;
    const auto  client = open_client(platform, server, url, &why);
    if (!client) return false;
    if (client->offers(lantern::Family::queue) == 0) return true;   // it never has anybody wait
    lantern_kit::line::Place at;
    if (lantern_kit::line::look(*client, &at) != lantern_kit::line::Asked::OK) return false;
    return at.stand == waiting_line::Stand::FREE || at.stand == waiting_line::Stand::TURN;
}

bool mirrors_have(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request)
{
    std::string why;
    const auto  client = open_client(platform, server, request.url, &why);
    if (!client) return false;
    const auto found = find_chunks(*client, server, request);
    return found.file && found.file->left() > 0;
}

std::unique_ptr<RangeLink> open_link(Platform& platform, const lantern_kit::Server& server, const std::string& url, bool another,
                                     std::string* why, bool in_turn, const std::atomic<bool>* stop, std::chrono::milliseconds patience)
{
    auto link = std::make_unique<RangeLink>();
    link->watch = std::make_unique<LineWatch>(stop);
    LineWatch* told = in_turn ? link->watch.get() : nullptr;   // without one the client waits for nothing
    if (!another) {
        link->tap    = std::make_unique<RangeTap>(platform.env().transport);
        link->tap->patient(patience);
        link->client = open_over(platform, *link->tap, server, url, why, told, in_turn, false);
        return link->client ? std::move(link) : nullptr;
    }
    if (!on_server(server, url, why)) return nullptr;
    auto lane = platform.lane();
    if (!lane.ok) {
        *why = "no transport for another connection";
        return nullptr;
    }
    // The platform's trust, when it is shared, stands as the first link set it:
    // changed now, it would close the connections kept.
    link->trust     = std::move(lane.trust);
    link->transport = std::move(lane.transport);
    if (link->trust) trust_server(*link->trust, platform.store(), server);
    link->tap    = std::make_unique<RangeTap>(link->transport ? *link->transport : platform.env().transport);
    link->tap->patient(patience);
    link->client = greet(platform.env(), *link->tap, nullptr, server, url, why, told, in_turn, false);
    if (!link->client) return nullptr;
    // The first link signed in and was let in: the same access, not asked about again.
    const auto signed_in = link->client->sign_in(platform.store());
    if (!signed_in || !*signed_in) {
        *why = signed_in ? "this console is not signed in to the server" : why_of(signed_in.error());
        klog::warn("download", "package link: sign-in: {}", *why);
        return nullptr;
    }
    return link;
}

namespace
{
std::unique_ptr<lantern::Client> open_away_client(Platform& platform, const lantern_kit::Server& server, const std::string& url, std::string* why,
                                                  lantern::PaceWatch* pace)
{
    if (!on_server(server, url, why)) return nullptr;
    trust_server(platform.env().trust, platform.store(), server);
    return away_client(platform, platform.env().transport, &platform.env().trust, server, url, why, pace);
}
}   // namespace

std::unique_ptr<RangeLink> open_away_link(Platform& platform, const lantern_kit::Server& server, const std::string& url, bool another,
                                          std::string* why, const std::atomic<bool>* stop)
{
    if (!on_server(server, url, why)) return nullptr;
    klog::debug("download", "without the server: opening a client{}", another ? " more" : "");
    auto link = std::make_unique<RangeLink>();
    link->watch = std::make_unique<LineWatch>(stop);
    if (another) {
        auto lane = platform.lane();
        if (!lane.ok) {
            *why = "no transport for another connection";
            return nullptr;
        }
        link->trust     = std::move(lane.trust);
        link->transport = std::move(lane.transport);
        if (link->trust) trust_server(*link->trust, platform.store(), server);
    }
    else trust_server(platform.env().trust, platform.store(), server);
    link->tap    = std::make_unique<RangeTap>(link->transport ? *link->transport : platform.env().transport);
    // It is told of waits: a console nearby that says "later" (one upload at a time, so many requests a second) is waited
    // for, where a client told of nothing leaves it at once (SPEC.md § 25, § 19.5).
    link->client = away_client(platform, *link->tap, another ? nullptr : &platform.env().trust, server, url, why, link->watch.get());
    return link->client ? std::move(link) : nullptr;
}

void permit_ends(const lantern_kit::Server& server, const lantern::Error& error)
{
    if (!lantern::offline_erases(error) || !known_permit(server.id)) return;
    klog::warn("download", "the server took this console's access back (HTTP {}): its permit is erased", error.status());
    drop_permit(server.id);
}

std::unique_ptr<RangeSource> open_away_ranges(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                                              std::unique_ptr<RangeLink> first, int connections, uint64_t piece, const std::atomic<bool>* stop,
                                              std::unique_ptr<AwayFile> file)
{
    RangeSource::Options options;
    options.connections = connections;
    options.open = [&platform, server, url = request.url, stop](std::string* why) { return open_away_link(platform, server, url, true, why, stop); };
    options.cut = [&platform]() { platform.close_idle(); };
    options.stop = stop;
    options.piece = piece;
    options.away = std::move(file);
    options.refused = [server](const lantern::Error& e) { permit_ends(server, e); };
    klog::debug("download", "range source ready without the server, for {}", klog::url_label(request.url));
    return std::make_unique<RangeSource>(std::move(first), request, std::move(options));
}

std::unique_ptr<RangeLink> open_link_beside(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request, std::string* why,
                                            const std::atomic<bool>* stop)
{
    auto link = open_link(platform, server, request.url, false, why, false, stop, request.patience);
    if (!link || link->client->offers(lantern::Family::queue) == 0) return link;
    lantern_kit::line::Place at;
    if (lantern_kit::line::look(*link->client, &at) == lantern_kit::line::Asked::OK && at.stand == waiting_line::Stand::FREE) return link;
    *why = IN_LINE;
    return nullptr;
}

std::unique_ptr<RangeSource> open_ranges(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                                         std::unique_ptr<RangeLink> first, int connections, uint64_t piece, const std::atomic<bool>* stop,
                                         Waits waits, std::unique_ptr<lantern::FileSources> file)
{
    RangeSource::Options options;
    options.connections = connections;
    options.open = [&platform, server, url = request.url, in_turn = request.in_turn, patience = request.patience, stop](std::string* why) {
        return open_link(platform, server, url, true, why, in_turn, stop, patience);
    };
    options.cut = [&platform]() { platform.close_idle(); };
    options.stop = stop;
    options.piece = piece;
    options.later = std::move(waits.later);
    options.stay = std::move(waits.stay);
    options.held = std::move(waits.held);
    options.other = std::move(waits.other);
    options.longest_wait = waits.longest;
    options.file = std::move(file);
    options.refused = [server](const lantern::Error& e) { permit_ends(server, e); };
    klog::debug("download", "range source ready for {}, up to {} connection(s), {} bytes a request", klog::url_label(request.url), connections, piece);
    return std::make_unique<RangeSource>(std::move(first), request, std::move(options));
}

SharedIndex::Found find_chunks(lantern::Client& client, const lantern_kit::Server& server, const PackageRequest& request)
{
    const auto digest = lantern::digest_from_hex(request.sha256);
    if (!digest) return {};
    SharedIndex  alone;
    SharedIndex& index = request.index ? *request.index : alone;
    return index.find(client, server.uid, { request.url, request.size, *digest }, request.chunks);
}

SharedIndex::FoundAway find_away(lantern::Client& client, const lantern_kit::Server& server, const PackageRequest& request)
{
    const auto digest = lantern::digest_from_hex(request.sha256);
    if (!digest) return {};
    SharedIndex  alone;
    SharedIndex& index = request.index ? *request.index : alone;
    return index.find_away(client, server.uid, { request.url, request.size, *digest }, request.chunks, request.without);
}

namespace
{
// How much of `have` bytes ends on a border of the file's chunks.
uint64_t whole_chunks(const lantern::ChunkIndex& index, uint64_t have)
{
    return have >= index.size ? index.size : have / index.chunker_size * index.chunker_size;
}

// The index the last try went by is not believed any more: one more, without it.
bool try_without(const PackageRequest& request, const lantern_kit::Server& server, const PackageResult& got)
{
    return !got.ok && got.why == install::Source::WRONG_BYTES && request.index && request.index->wrong(server.uid);
}

PackageResult fetch_once(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                         const std::string& path, const std::atomic<bool>* stop, const std::function<void(uint64_t)>& progress);
}   // namespace

PackageResult fetch_package(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request, const std::string& path,
                            const std::atomic<bool>* stop, const std::function<void(uint64_t)>& progress)
{
    PackageResult got = fetch_once(platform, server, request, path, stop, progress);
    if (try_without(request, server, got)) got = fetch_once(platform, server, request, path, stop, progress);
    return got;
}

namespace
{
PackageResult fetch_once(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                            const std::string& path, const std::atomic<bool>* stop,
                            const std::function<void(uint64_t)>& progress)
{
    PackageResult out;
    const auto t0 = std::chrono::steady_clock::now();
    klog::info("download", "package fetch: {} bytes from {}, {} peers offered", request.size,
               klog::url_label(request.url), request.peers.size());
    const auto digest = lantern::digest_from_hex(request.sha256);
    if (!digest || request.size == 0) {
        out.why = "the catalogue gave no checksum for this package: read it again";
        klog::warn("download", "package fetch: {}", out.why);
        return out;
    }
    LineWatch  watch(stop);
    const auto client = request.without ? open_away_client(platform, server, request.url, &out.why, stop ? &watch : nullptr)
                                        : open_client(platform, server, request.url, &out.why, stop ? &watch : nullptr, request.in_turn);
    if (!client) {
        klog::warn("download", "package fetch: no link: {}", out.why);
        return out;
    }

    // Where the file stands: taken up when it is a prefix of this package, to the last whole chunk when they are known.
    SharedIndex::FoundAway away;
    SharedIndex::Found     chunks;
    if (request.without) {
        away = find_away(*client, server, request);
        if (!away.file) {
            out.why = away.answers ? SERVER_BACK : NOBODY;
            return out;
        }
        chunks.mixes = away.mixes;
    }
    else chunks = find_chunks(*client, server, request);
    const lantern::ChunkIndex* index = away.file ? away.file->file.index() : chunks.file ? chunks.file->index() : nullptr;
    lantern::DownloadState state;
    uint64_t               have = size_of(path);
    const uint64_t         kept = !chunks.mixes ? 0 : index ? whole_chunks(*index, have) : have;
    if (kept < have && have <= request.size) {
        klog::debug("download", "package fetch: {} of the {} bytes on disk are kept{}", kept, have, chunks.mixes ? "" : ", another server's");
        if (::truncate(path.c_str(), (off_t)kept) != 0) std::remove(path.c_str());
        have = size_of(path);
    }
    if (have > request.size || (have > 0 && !hash_prefix(path, have, &state.hash))) {
        klog::warn("download", "package fetch: partial file unusable ({} bytes), starting over", have);
        std::remove(path.c_str());
        have = 0;
    }
    if (have == 0) state.reset();
    else state.received = have;
    klog::debug("download", "package fetch: {} of {} bytes already on disk", have, request.size);
    FILE* f = open_private(path, have > 0);
    if (!f) {
        out.why = "the file could not be written";
        klog::warn("download", "package fetch: {}", out.why);
        return out;
    }
    FileSink sink(f, stop, [&](uint64_t n) {
        if (progress) progress(n);
        if (away.file && !away.file->file.away()) watch.give_up();   // the server gave this: it is asked as ever
    }, have);
    const lantern::DownloadTarget target{request.url, request.size, *digest};
    if (have == 0 && !away.file && !request.peers.empty() && fetch_from_peers(*client, request, target, sink, state, stop, &out.from_peer)) {
        std::fclose(f);
        out.ok = size_of(path) == request.size;
        if (!out.ok) out.why = "the file is not the size the server announced";
        klog::info("download", "package fetch: from a peer, ok={} ({} ms)", out.ok,
                   (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        return out;
    }
    if (stop && stop->load()) {
        std::fclose(f);
        out.stopped = true;
        klog::info("download", "package fetch: stopped before the server was asked");
        return out;
    }
    klog::debug("download", "package fetch: from the server (peers {})",
                have == 0 && !request.peers.empty() ? "failed or none usable" : "not tried");
    const auto done = away.file ? client->download_without_server(away.file->file, state, sink, watch.ended())
                      : chunks.file ? client->download_with_sources(*chunks.file, state, sink, watch.ended())
                                  : client->download(target, state, sink, watch.ended());
    std::fclose(f);
    if (chunks.file) out.from_mirrors = chunks.file->read().from_sources;
    if (away.file) out.from_mirrors = away.file->file.read().from_mirrors;
    const long long took =
        (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    if (done) {
        out.ok = size_of(path) == request.size;
        if (!out.ok) out.why = "the file is not the size the server announced";
        klog::info("download", "package fetch: {} the server, ok={} in {} ms, {} bytes by its mirrors", away.file ? "without" : "from", out.ok, took, out.from_mirrors);
        if (!out.ok) klog::warn("download", "package fetch: {}", out.why);
        return out;
    }
    if (stop && stop->load()) {
        out.stopped = true;
        klog::info("download", "package fetch: stopped after {} ms", took);
        return out;
    }
    if (watch.in_line()) {
        klog::info("download", "package fetch: waits for its turn, {} bytes on disk", size_of(path));
        out.why = IN_LINE;
        return out;
    }
    if (away.file && !away.file->file.away()) {
        klog::info("download", "package fetch: the server answers again, {} bytes on disk", size_of(path));
        permit_ends(server, done.error());
        out.why = SERVER_BACK;
        return out;
    }
    if (!away.file) permit_ends(server, done.error());   // a mirror's refusal says nothing of this console's access
    if (index && done.error().category() == lantern::Category::integrity && size_of(path) < request.size) {
        out.why = install::Source::WRONG_BYTES;
        klog::warn("download", "package fetch: a chunk is not what the server listed, {} bytes on disk are kept", size_of(path));
        return out;
    }
    out.why = why_of(done.error());
    klog::warn("download", "package fetch: failed after {} ms: {}", took, out.why);
    if (away.file) out.why = NOBODY;
    if (done.error().category() == lantern::Category::integrity) {
        klog::warn("download", "package fetch: checksum mismatch, partial file removed");
        std::remove(path.c_str());
    }
    return out;
}
}   // namespace

DeltaResult fetch_package_delta(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                                const std::string& chunks_url, uint64_t chunks_size, const std::string& chunks_sha256,
                                const std::vector<std::string>& seed_files, const std::string& path,
                                const std::atomic<bool>* stop, const std::function<void(uint64_t)>& progress)
{
    DeltaResult out;
    klog::debug("download", "delta fetch: {} bytes, {} seed files, index {} bytes", request.size, seed_files.size(),
                chunks_size);
    const auto  whole = [&]() {
        klog::info("download", "delta fetch: falling back to the whole file");
        const PackageResult got = fetch_package(platform, server, request, path, stop, progress);
        static_cast<PackageResult&>(out) = got;
        out.whole = true;
        return out;
    };
    const auto digest = lantern::digest_from_hex(request.sha256);
    const auto index_digest = lantern::digest_from_hex(chunks_sha256);
    if (!digest || request.size == 0 || chunks_url.empty() || !index_digest || chunks_size == 0 || seed_files.empty())
        return whole();

    std::vector<std::vector<std::byte>> held;
    uint64_t                            room = MAX_SEED_BYTES;
    for (const std::string& file : seed_files) {
        std::vector<std::byte> bytes;
        if (!read_seed(file, room, &bytes)) continue;
        room -= bytes.size();
        held.push_back(std::move(bytes));
    }
    if (held.empty()) {
        klog::debug("download", "delta fetch: no seed file readable");
        return whole();
    }
    klog::debug("download", "delta fetch: {} seeds held, {} bytes", held.size(), MAX_SEED_BYTES - room);
    std::vector<lantern::Seed> seeds;
    for (const auto& h : held) seeds.emplace_back(h.data(), h.size());

    std::string why;
    LineWatch   watch(stop);
    const auto  client = open_client(platform, server, request.url, &why, stop ? &watch : nullptr, request.in_turn);
    if (!client) {
        out.why = why;
        klog::warn("download", "delta fetch: no link: {}", why);
        return out;
    }
    out = fetch_delta(*client, request, chunks_url, chunks_size, chunks_sha256, held, path, stop, progress);
    klog::debug("download", "delta fetch: ok={} whole={} stopped={}", out.ok, out.whole, out.stopped);
    if (out.whole && !out.ok && !out.stopped && out.why.empty()) return whole();
    return out;
}

PlaceResult place_package(Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                          const std::vector<PlaceFile>& plan, const std::string& sd_root, int connections, uint64_t piece,
                          const std::atomic<bool>* stop, const std::function<void(uint64_t)>& progress, const std::set<std::string>& ours, bool staged)
{
    // A file to convert that an earlier try fetched whole: its server is not needed.
    if (staged && staged_whole(plan, sd_root, request.sha256, request.size, stop)) {
        klog::info("place", "the file is on the card whole and matches: no server asked");
        if (progress) progress(request.size);
        PlaceResult out;
        out.ok = true;
        out.files = plan;
        return out;
    }
    const auto once = [&]() {
        PlaceResult out;
        if (request.without) {
            auto link = open_away_link(platform, server, request.url, false, &out.why, stop);
            if (!link) return out;
            lantern::Client& client = *link->client;
            const LineWatch* watch  = link->watch.get();
            auto             found  = find_away(client, server, request);
            if (!found.file || !found.file->file.index()) {
                out.why = found.answers ? SERVER_BACK : NOBODY;
                klog::info("place", "not without the server: {}", out.why);
                return out;
            }
            if (!found.mixes) drop_parts(plan, sd_root);
            const auto ranges = open_away_ranges(platform, server, request, std::move(link), connections, piece, stop, std::move(found.file));
            out = place_nup(client, request, plan, sd_root, stop, progress, ranges.get(), watch, ours, staged);
            out.from_mirrors = ranges->stats().from_mirrors;
            return out;
        }
        auto        link = open_link(platform, server, request.url, false, &out.why, request.in_turn, stop);
        if (!link) {
            klog::warn("place", "no link: {}", out.why);
            return out;
        }
        // No peer: what a peer holds is a homebrew's single file (SPEC.md 19.5), not a game.
        lantern::Client& client = *link->client;   // the source keeps the link
        const LineWatch* watch  = link->watch.get();
        auto             chunks = find_chunks(client, server, request);
        if (!chunks.mixes) drop_parts(plan, sd_root);
        const auto ranges = open_ranges(platform, server, request, std::move(link), connections, piece, stop, {}, std::move(chunks.file));
        out = place_nup(client, request, plan, sd_root, stop, progress, ranges.get(), watch, ours, staged);
        out.from_mirrors = ranges->stats().from_mirrors;
        return out;
    };
    PlaceResult got = once();
    if (try_without(request, server, got)) got = once();
    return got;
}

}   // namespace lantern_app
