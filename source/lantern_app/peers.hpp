// Peers on the local network (SPEC.md § 19.5): paired consoles that hold a
// file of the server already. A reply is a hint: what a peer serves is
// checked by its hash like anything else.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <lantern/discovery.hpp>
#include <lantern/peers.hpp>

namespace lantern_app
{

constexpr size_t PEERS_MAX = 8;

struct PeerAddress
{
    std::string uid;    // the peer's own, "" when it gives none: it can then not be pinned (SPEC.md L-19.5-6)
    std::string name;   // a label it chose, no proof of anything
    std::string host;   // the reply's source address
    std::string base;   // "/lantern"
    uint16_t    port = 0;
    bool        tls = false;
    std::optional<lantern::Digest> spki;   // the fingerprint its reply announces (HTTPS only)

    // As the SDK takes it; the views are this object's.
    lantern::PeerEndpoint endpoint() const { return { this->host, this->port, this->base, this->tls, this->uid, this->spki }; }
};

// The peers whose `servers` hold `server_uid`, as the socket hears them:
// at most PEERS_MAX, each once. A peer that is on this console's own
// network only is the SDK's rule, not ours to relax. It asks 255.255.255.255
// first; when nothing answers and `directed` is given (the network's own
// broadcast address: some consoles drop the general one), it asks that too.
std::vector<PeerAddress> find_peers(lantern::UdpSocket& socket, const std::string& server_uid, std::string_view directed = {});

// The peers of `server_uid` on this console's network, asked for at most
// once a minute (SPEC.md L-19.5-2): between two asks the last answer stands.
// Empty when the socket cannot be opened. Safe to call from a thread.
std::vector<PeerAddress> peers_of(const std::string& server_uid);

// The peer of `server_uid` at `host`, the other console of a direct link (SPEC.md § 19.8): asked at once, at that
// address, with no cache. Empty when it does not answer. Safe to call from a thread.
std::vector<PeerAddress> peers_at(const std::string& server_uid, const std::string& host);

// The simulator's demo (sim/sim_lantern): its peers in place of the network's.
void set_sim_peers(std::function<std::vector<PeerAddress>()> peers);

}   // namespace lantern_app
