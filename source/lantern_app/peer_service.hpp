// A console that shares its files with the other consoles of its network
// (SPEC.md 19.4 and 19.5), off until its user turns it on.
//
// PeerResponder is the logic, with no networking: a discovery datagram that
// asks for peers gets the reply of 19.5, and a request for a blob goes to the
// SDK's PeerGate (grant, held files only, private addresses only, a rate per
// address), which answers with the headers and the part of the file to send.
// PeerServer is the two sockets that feed it: UDP 47115 and TCP, one
// connection at a time (so `slots` is 1), every read and write with a
// timeout. With a PeerTls the connections are HTTPS and the reply gives the
// fingerprint of its key (19.6); without one they are plain HTTP. Host-tested over loopback (tests/lantern_peers_serve).
//
// With a GivenShelf and an OfflineHolder it also gives the games installed on this console to who shows a permit of
// its server while that server is away (§ 27.4, tests/lantern_given): the same gate checks the permit, the shelf
// checks each chunk before it leaves, and the connection stays open from one chunk to the next.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <lantern/lantern.hpp>

#include "lantern_app/given_games.hpp"
#include "lantern_app/peer_book.hpp"
#include "lantern_app/peer_tls.hpp"

namespace lantern_app
{

inline constexpr uint16_t PEER_PORT = 47116;
inline constexpr const char* PEER_BASE = "/lantern";

// What to send for one request.
struct PeerResponse
{
    std::string head;          // the status line, the headers and the empty line
    std::string body;          // a problem document, or empty
    std::string file;          // when set, the file to stream from the SD card ...
    uint64_t    offset = 0;    // ... [offset, offset + length)
    uint64_t    length = 0;
    bool        given = false; // ... or the same range of a game on the shelf, or of its list of chunks (`index`)
    bool        index = false;
    lantern::Digest sha256{};
    bool        keep_open = false;   // the next request may come on the same connection
    bool        slot = false;  // give it back with release() once sent
};

class PeerResponder
{
  public:
    // `sd_root` is where the held files' paths start; `name` is the one the
    // reply gives (a person sees it); `tls` is the certificate it serves
    // with, null for plain HTTP.
    PeerResponder(const PeerBook& book, std::string sd_root, std::string name, lantern::Clock& clock,
                  std::shared_ptr<PeerTls> tls = nullptr);
    ~PeerResponder();
    PeerResponder(const PeerResponder&)            = delete;
    PeerResponder& operator=(const PeerResponder&) = delete;

    void set_enabled(bool enabled) { this->gate_->set_enabled(enabled); }
    // Whether the console lets it exchange with others now (its parental
    // controls: util/free_comm), asked for each search, connection and part of
    // a file sent: while it does not, nobody gets an answer. None: always.
    void set_allowed(std::function<bool()> allowed) { this->allowed_ = std::move(allowed); }
    bool allowed() const { return !this->allowed_ || this->allowed_(); }
    // The port the reply gives (the server sets it once it listens).
    void set_port(uint16_t port) { this->port_ = port; }
    // Whether the files of the book are given (on, as when made): off for a console that gives its games alone.
    void set_files(bool on);
    // The games it gives on a permit, and who checks the permits: both null, as when made, for none. `holder` must
    // outlive it; call its follow() from another thread.
    void set_given(std::shared_ptr<GivenShelf> shelf, lantern::OfflineHolder* holder);
    // Whether its user opened or joined a link between two consoles (SPEC.md § 19.8): the link's addresses are then
    // answered too. Off unless said; any thread.
    void set_links(bool links) { this->links_ = links; }
    // Whether it gives now beside what the console allows (its battery: action/peer_flow), asked as allowed() is.
    void set_may_give(std::function<bool()> may) { this->may_give_ = std::move(may); }
    // The range of a game the last answer_request() said to send, each chunk checked first.
    bool send_given(const PeerResponse& r, const std::function<bool(const char*, size_t)>& sink);

    // The reply to a discovery datagram that asks for peers, "" otherwise
    // (a request that does not ask, bytes that are not one, a console that is
    // off, a console that holds no server's grant key).
    std::string answer_datagram(std::span<const std::byte> datagram) const;

    // `head` is the request as received up to the empty line; `remote` is the
    // client's address as text; `tls` whether it came over HTTPS.
    PeerResponse answer_request(std::string_view head, std::string_view remote, bool tls = false);
    void         release();

  private:
    class Held;
    std::string                    sd_root_, name_, uid_;
    uint16_t                       port_ = PEER_PORT;
    std::atomic<bool>              links_{false};
    std::vector<std::string>       server_uids_;
    std::vector<lantern::GrantKey> keys_;
    std::shared_ptr<PeerTls>       tls_;
    std::function<bool()>          allowed_, may_give_;
    std::shared_ptr<GivenShelf>    shelf_;
    std::unique_ptr<Held>          held_;
    std::unique_ptr<lantern::PeerGate> gate_;
    friend class PeerServer;
};

// The sockets. start() fails with a reason when a socket cannot be opened.
class PeerServer
{
  public:
    PeerServer(PeerResponder& responder, uint16_t udp_port, uint16_t tcp_port);
    ~PeerServer();
    PeerServer(const PeerServer&)            = delete;
    PeerServer& operator=(const PeerServer&) = delete;

    std::string start();   // "" when running, else why not
    void        stop();
    uint16_t    tcp_port() const { return this->tcp_port_; }
    uint16_t    udp_port() const { return this->udp_port_; }
    size_t      accepted() const { return this->accepted_; }   // connections taken so far

  private:
    void run();
    void serve(int fd, const std::string& remote);

    PeerResponder&    responder_;
    uint16_t          udp_port_, tcp_port_;
    int               udp_ = -1, tcp_ = -1;
    std::atomic<bool>   stop_{false};
    std::atomic<size_t> accepted_{0};
    std::thread         thread_;
};

}   // namespace lantern_app
