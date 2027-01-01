// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <chrono>
#include <functional>
#include <mutex>

#include "lantern_app/peers.hpp"
#include "lantern_kit/system.hpp"
#include "util/services.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;


namespace
{
std::function<std::vector<PeerAddress>()> s_sim;
}   // namespace

void set_sim_peers(std::function<std::vector<PeerAddress>()> peers) { s_sim = std::move(peers); }

std::vector<PeerAddress> peers_at(const std::string& server_uid, const std::string& host)
{
    if (s_sim) return s_sim();
    auto socket = BroadcastSocket::open();
    if (!socket) {
        klog::warn("peer", "lookup on the link: no UDP socket");
        return {};
    }
    auto found = find_peers(*socket, server_uid, host);
    klog::debug("peer", "lookup on the link: {} peers found", found.size());
    return found;
}

std::vector<PeerAddress> peers_of(const std::string& server_uid)
{
    // "Mirrors and consoles nearby" turned off for this server (SPEC.md § 5.12): nobody is looked for.
    if (!services::on(server_uid, services::Extra::MIRRORS)) return {};
    if (s_sim) return s_sim();
    static std::mutex                              lock;
    static std::string                             last_uid;
    static std::vector<PeerAddress>                last;
    static std::chrono::steady_clock::time_point   asked;
    static bool                                    ever = false;

    const std::lock_guard<std::mutex> guard(lock);
    const auto now = std::chrono::steady_clock::now();
    if (ever && last_uid == server_uid && now - asked < std::chrono::seconds(60)) {
        klog::verbose("peer", "lookup: cached answer, {} peers", last.size());
        return last;
    }
    auto socket = BroadcastSocket::open();
    if (!socket) {
        klog::warn("peer", "lookup: no UDP socket, no peers");
        return {};
    }
    last     = find_peers(*socket, server_uid, directed_broadcast().value_or(""));
    last_uid = server_uid;
    asked    = now;
    ever     = true;
    klog::debug("peer", "lookup: {} peers found", last.size());
    return last;
}

}   // namespace lantern_app
