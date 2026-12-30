// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/delta.hpp"
#include "lantern_app/why.hpp"

#include "lantern_app/file_sink.hpp"
#include "util/klog.hpp"

#include <cstdio>
#include <sys/stat.h>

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
}   // namespace

bool read_seed(const std::string& path, uint64_t left, std::vector<std::byte>* out)
{
    const uint64_t size = size_of(path);
    if (size == 0 || size > left) {
        klog::verbose("download", "seed skipped: {} bytes (room left {})", size, left);
        return false;
    }
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        klog::warn("download", "seed skipped: cannot open the file ({} bytes)", size);
        return false;
    }
    out->resize((size_t)size);
    const bool ok = std::fread(out->data(), 1, out->size(), f) == out->size();
    std::fclose(f);
    klog::verbose("download", "seed read: {} bytes, ok={}", size, ok);
    return ok;
}

// The whole file from a peer that holds it, if one does: each is asked with
// this file's grant and nothing else of the server's (SPEC.md 19.1), once the
// user lets it be used (peer_session). A peer that does not hold it, is
// refused, fails, or gives what does not check, is passed by, and the sink
// emptied for the next.
bool fetch_from_peers(lantern::Client& client, const PackageRequest& request, const lantern::DownloadTarget& target,
                FileSink& sink, lantern::DownloadState& state, const std::atomic<bool>* stop, std::string* from)
{
    if (!request.trust) {
        klog::debug("download", "peers: nobody to say whom to trust, going to the server itself");
        return false;
    }
    klog::debug("download", "peers: asking the server for a grant, {} candidates", request.peers.size());
    const auto grant = client.grant(target.sha256);
    if (!grant || !*grant) {
        klog::warn("download", "peers: no grant from the server, going to the server itself");
        return false;
    }
    size_t index = 0;
    for (const PeerAddress& p : request.peers) {
        index++;
        if (stop && stop->load()) return false;
        if (!request.trust->offers(client, p, **grant)) {
            klog::debug("download", "peers: #{} does not hold the file or is not to be used", index);
            continue;
        }
        state.reset();
        if (client.download_from_peer(p.endpoint(), **grant, target, state, sink, request.trust->trust())) {
            if (from) *from = p.name.empty() ? p.host : p.name;
            klog::info("download", "peers: file received from peer #{} of {}", index, request.peers.size());
            return true;
        }
        klog::warn("download", "peers: transfer from #{} failed, trying the next", index);
        (void)sink.restart();
    }
    klog::debug("download", "peers: none could give the file");
    state.reset();
    return false;
}

DeltaResult fetch_delta(lantern::Client& client, const PackageRequest& request, const std::string& chunks_url,
                        uint64_t chunks_size, const std::string& chunks_sha256,
                        const std::vector<std::vector<std::byte>>& held, const std::string& path,
                        const std::atomic<bool>* stop, const std::function<void(uint64_t)>& progress)
{
    DeltaResult out;
    const auto  digest = lantern::digest_from_hex(request.sha256);
    const auto  index_digest = lantern::digest_from_hex(chunks_sha256);
    if (!digest || !index_digest) {
        klog::debug("download", "delta: no usable digest, whole file");
        out.whole = true;
        return out;
    }
    std::vector<lantern::Seed> seeds;
    for (const auto& h : held) seeds.emplace_back(h.data(), h.size());
    const lantern::DownloadTarget target{request.url, request.size, *digest};
    lantern::AppChunks            ref;
    ref.url    = chunks_url;
    ref.size   = chunks_size;
    ref.sha256 = *index_digest;
    const auto index = client.chunk_index(ref, target);
    if (!index || !*index) {   // an index that cannot be used: the file whole (L-22.3-4)
        klog::warn("download", "delta: chunk index unusable ({}), whole file", index ? "newer format" : describe(index.error()));
        out.whole = true;
        return out;
    }

    FILE* f = open_private(path, false);
    if (!f) {
        out.why = "the file could not be written";
        klog::warn("download", "delta: {}", out.why);
        return out;
    }
    FileSink sink(f, stop, progress, 0);

    // The peers that hold the file are asked first for the ranges (SPEC.md
    // 22.3); each takes this file's grant, nothing of the server's. Which of
    // them may be used is settled before the transfer, so that no connection
    // waits for the user in the middle of it; one that does not say who it is
    // (no uid) is left for the whole files.
    lantern::DeltaOptions options;
    std::vector<lantern::DeltaPeer> asked;
    std::optional<lantern::Grant>   grant;
    if (!request.peers.empty() && request.trust) {
        if (auto got = client.grant(*digest); got && *got) grant = std::move(**got);
        if (grant)
            for (const PeerAddress& p : request.peers) {
                if (stop && stop->load()) break;
                if (p.uid.empty() || !request.trust->offers(client, p, *grant)) continue;
                lantern::DeltaPeer d;
                d.endpoint = p.endpoint();
                d.grant    = &*grant;
                asked.push_back(d);
            }
        options.peers = asked;
        options.peer_trust = &request.trust->trust();
        klog::debug("download", "delta: {} peers asked first, grant {}", asked.size(), grant ? "held" : "refused");
    }
    const auto done = client.download_with_index(target, **index, seeds, sink, options);
    std::fclose(f);
    if (done) {
        out.ok = size_of(path) == request.size;
        if (!out.ok) out.why = "the file is not the size the server announced";
        out.from_seeds  = done->from_seeds;
        out.from_ranges = done->from_ranges;
        out.whole       = done->whole_file;
        klog::info("download", "delta: done ok={}, {} bytes from seeds, {} from ranges, whole={}", out.ok, out.from_seeds,
                   out.from_ranges, out.whole);
        return out;
    }
    if (stop && stop->load()) {
        out.stopped = true;
        klog::info("download", "delta: stopped");
        return out;
    }
    out.why = why_of(done.error());
    klog::warn("download", "delta: failed: {}", out.why);
    std::remove(path.c_str());
    return out;
}

}   // namespace lantern_app
