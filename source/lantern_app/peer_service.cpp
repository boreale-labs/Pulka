// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/peer_service.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"

namespace lantern_app
{

namespace
{
constexpr size_t MAX_HEAD = 8192;
constexpr int    IO_TIMEOUT_MS = 10'000;
constexpr int    HANDSHAKE_TIMEOUT_MS = 5'000;   // one client at a time: a slow one does not hold the others long
constexpr size_t MAX_SERVERS = 16;   // in a reply (SPEC.md 19.5)
constexpr int    NEXT_REQUEST_MS = 2'000;        // how long a connection kept open waits for its next request
constexpr int    MAX_REQUESTS = 4096;            // on one connection

const char* reason(int status)
{
    switch (status) {
        case 200: return "OK";
        case 206: return "Partial Content";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 416: return "Range Not Satisfiable";
        case 429: return "Too Many Requests";
        default: return "Error";
    }
}

std::string lower(std::string s)
{
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string trim(std::string_view v)
{
    while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.remove_prefix(1);
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t' || v.back() == '\r')) v.remove_suffix(1);
    return std::string(v);
}
}   // namespace

// The files this console holds whole: the book's, still on the SD card at the
// size they were checked at.
class PeerResponder::Held final : public lantern::HeldFiles
{
  public:
    std::shared_ptr<GivenShelf> shelf;   // the games given on a permit, or null
    bool on_permit = false;              // the request looked at shows one: a grant opens the book's files alone
    bool files = true;                   // the book's files are given

    Held(const PeerBook& book, std::string sd_root) : book_(book), root_(std::move(sd_root))
    {
        while (!root_.empty() && root_.back() == '/') root_.pop_back();
    }

    std::optional<uint64_t> size_of(const lantern::Digest& sha256) override
    {
        const auto hex = lantern::to_hex(sha256);
        const HeldFile* f = files ? book_.find(std::string(hex.data(), hex.size())) : nullptr;
        if (!f) {
            if (shelf && on_permit)
                if (const auto size = shelf->size_of(sha256)) return size;
            klog::verbose("peer", "held: hash not in the book");
            return std::nullopt;
        }
        struct stat st {};
        if (::stat(path_of(*f).c_str(), &st) != 0 || !S_ISREG(st.st_mode) || (uint64_t)st.st_size != f->size) {
            klog::debug("peer", "held: {} is gone or changed size (book says {} bytes)", f->path, f->size);
            return std::nullopt;
        }
        return f->size;
    }

    std::optional<uint64_t> index_size_of(const lantern::Digest& sha256) override
    {
        return shelf && on_permit ? shelf->index_size_of(sha256) : std::nullopt;
    }

    std::string path_of(const HeldFile& f) const { return root_ + f.path; }
    std::string path_for(const lantern::Digest& sha256) const
    {
        const auto hex = lantern::to_hex(sha256);
        const HeldFile* f = book_.find(std::string(hex.data(), hex.size()));
        return f ? path_of(*f) : std::string();
    }

  private:
    PeerBook book_;   // a copy: the book on disk changes under another thread
    std::string root_;
};

PeerResponder::PeerResponder(const PeerBook& book, std::string sd_root, std::string name, lantern::Clock& clock,
                             std::shared_ptr<PeerTls> tls)
    : sd_root_(std::move(sd_root)), name_(std::move(name)), uid_(book.uid()), tls_(std::move(tls))
{
    for (const auto& [uid, key_hex] : book.servers()) {
        lantern::PublicKey key{};
        bool ok = key_hex.size() == 64;
        for (size_t i = 0; ok && i < 32; i++) {
            unsigned v = 0;
            ok = std::sscanf(key_hex.c_str() + 2 * i, "%2x", &v) == 1;
            key[i] = (uint8_t)v;
        }
        if (ok) this->server_uids_.push_back(uid);
        if (ok) this->keys_.push_back(lantern::GrantKey{{}, key});
    }
    // The views point into server_uids_, which no longer grows.
    for (size_t i = 0; i < this->keys_.size(); i++) this->keys_[i].uid = this->server_uids_[i];
    klog::debug("peer", "responder: {} servers keyed of {} in the book", this->keys_.size(), book.servers().size());
    this->held_ = std::make_unique<Held>(book, this->sd_root_);
    lantern::PeerLimits limits;
    limits.slots = 1;
    limits.base  = PEER_BASE;
    this->gate_  = std::make_unique<lantern::PeerGate>(std::span<const lantern::GrantKey>(this->keys_), *this->held_, clock, limits);
    this->gate_->set_enabled(false);
    klog::debug("peer", "responder: ready, sharing off, base {}, https {}", PEER_BASE, this->tls_ != nullptr);
}

PeerResponder::~PeerResponder() = default;

void PeerResponder::set_files(bool on) { this->held_->files = on; }

void PeerResponder::set_given(std::shared_ptr<GivenShelf> shelf, lantern::OfflineHolder* holder)
{
    this->shelf_ = shelf;
    this->held_->shelf = std::move(shelf);
    this->gate_->set_offline(holder);
    klog::debug("peer", "responder: games given on a permit: {}", holder && this->shelf_ ? "yes" : "no");
}

bool PeerResponder::send_given(const PeerResponse& r, const std::function<bool(const char*, size_t)>& sink)
{
    return this->shelf_ && this->shelf_->read(r.sha256, r.index, r.offset, r.length, sink);
}

std::string PeerResponder::answer_datagram(std::span<const std::byte> datagram) const
{
    if (!this->gate_->enabled() || this->server_uids_.empty() || this->uid_.empty()) {
        klog::verbose("peer", "datagram ignored: sharing off or no server keyed");
        return {};
    }
    if (datagram.size() > lantern::max_discovery_datagram) {
        klog::verbose("peer", "datagram ignored: {} bytes, too long", datagram.size());
        return {};
    }
    const auto doc = nlohmann::json::parse(std::string_view((const char*)datagram.data(), datagram.size()), nullptr, false);
    if (!doc.is_object() || doc.value("lantern", std::string()) != "discover" || doc.value("peers", false) != true) {
        klog::verbose("peer", "datagram ignored: not a peer discovery ({} bytes)", datagram.size());
        return {};
    }
    if (!this->allowed()) {
        klog::debug("peer", "discovery not answered: refused by the parental controls");
        return {};
    }
    std::vector<std::string_view> servers(this->server_uids_.begin(), this->server_uids_.end());
    if (servers.size() > MAX_SERVERS) servers.resize(MAX_SERVERS);
    lantern::PeerAnnouncement me;
    me.uid     = this->uid_;
    me.name    = this->name_;
    me.port    = this->port_;
    me.base    = PEER_BASE;
    me.tls     = this->tls_ != nullptr;
    me.slots   = 1;
    me.servers = servers;
    if (this->tls_) me.spki = this->tls_->spki();
    const auto reply = lantern::peer_reply_text(me);
    if (!reply) {
        klog::warn("peer", "discovery not answered: {}", std::string_view(reply.error().detail()));
        return {};
    }
    std::string text(reply->data(), reply->size());
    klog::debug("peer", "discovery answered: {} bytes, {} servers, https {}", text.size(), servers.size(), me.tls);
    return text;
}

PeerResponse PeerResponder::answer_request(std::string_view head, std::string_view remote, bool tls)
{
    this->gate_->set_links(this->links_);
    PeerResponse out;
    klog::verbose("peer", "request: {} bytes of head", head.size());
    // The request line, then the three headers a peer reads.
    const size_t eol = head.find("\r\n");
    const std::string_view line = head.substr(0, eol);
    const size_t sp1 = line.find(' ');
    const size_t sp2 = sp1 == std::string_view::npos ? sp1 : line.find(' ', sp1 + 1);
    std::string method, target, grant, range, if_range, host, permit, proof, holder, signature_input, signature;
    if (sp1 != std::string_view::npos && sp2 != std::string_view::npos) {
        method = std::string(line.substr(0, sp1));
        target = std::string(line.substr(sp1 + 1, sp2 - sp1 - 1));
    }
    size_t pos = eol == std::string_view::npos ? head.size() : eol + 2;
    while (pos < head.size()) {
        const size_t next = head.find("\r\n", pos);
        const std::string_view h = head.substr(pos, next == std::string_view::npos ? std::string_view::npos : next - pos);
        const size_t colon = h.find(':');
        if (colon != std::string_view::npos) {
            const std::string name = lower(trim(h.substr(0, colon)));
            if (name == "lantern-grant") grant = trim(h.substr(colon + 1));
            else if (name == "range") range = trim(h.substr(colon + 1));
            else if (name == "if-range") if_range = trim(h.substr(colon + 1));
            else if (name == "host") host = trim(h.substr(colon + 1));
            else if (name == "lantern-permit") permit = trim(h.substr(colon + 1));
            else if (name == "lantern-proof") proof = trim(h.substr(colon + 1));
            else if (name == "lantern-holder") holder = trim(h.substr(colon + 1));
            else if (name == "signature-input") signature_input = trim(h.substr(colon + 1));
            else if (name == "signature") signature = trim(h.substr(colon + 1));
        }
        if (next == std::string_view::npos) break;
        pos = next + 2;
    }

    lantern::PeerRequest request;
    request.method         = method;
    request.target         = target;
    request.grant          = grant;
    request.range          = range;
    request.if_range       = if_range;
    request.remote_address = remote;
    // A permit is looked at only while this console gives its games now: without one of these the gate sees a
    // request with no grant, and answers as to anybody.
    const bool on_permit = !permit.empty() && this->shelf_ && (!this->may_give_ || this->may_give_());
    if (on_permit) {
        request.host            = host;
        request.permit          = permit;
        request.proof           = proof;
        request.holder          = holder;
        request.signature_input = signature_input;
        request.signature       = signature;
    } else if (!permit.empty()) {
        klog::debug("peer", "request on a permit not looked at: this console gives no game now");
    }
    request.tls = tls;
    this->held_->on_permit = on_permit;
    lantern::PeerAnswer answer = this->gate_->handle(request);
    this->held_->on_permit = false;

    out.head = "HTTP/1.1 " + std::to_string(answer.status) + " " + reason(answer.status) + "\r\n";
    for (const lantern::Header& h : answer.headers()) out.head += std::string(h.name) + ": " + std::string(h.value) + "\r\n";
    // Who reads a game on a permit asks chunk after chunk: its connection is kept (a handshake for each costs a
    // quarter of the time). Everything else is one request, as ever.
    out.keep_open = on_permit && answer.status < 400;
    out.head += out.keep_open ? "Connection: keep-alive\r\n\r\n" : "Connection: close\r\n\r\n";
    out.body = !answer.document.empty() ? std::string(answer.document.data(), answer.document.size()) : std::string(answer.body);
    out.slot = answer.slot;
    if (answer.serve) {
        out.file   = this->held_->path_for(answer.sha256);
        out.given  = out.file.empty();   // not a file of the book: a game on the shelf, or its list
        out.index  = answer.index;
        out.sha256 = answer.sha256;
        out.offset = answer.offset;
        out.length = answer.length;
    }
    klog::debug("peer", "request {} answered {} (serve={}, slot={}, offset {}, {} bytes)", method, answer.status,
                answer.serve, answer.slot, answer.serve ? (uint64_t)answer.offset : 0u,
                answer.serve ? (uint64_t)answer.length : 0u);
    return out;
}

void PeerResponder::release() { this->gate_->release(); }

// ---- sockets ----------------------------------------------------------------

namespace
{
bool wait_fd(int fd, short events, int ms)
{
    pollfd p{fd, events, 0};
    return ::poll(&p, 1, ms) > 0 && (p.revents & events);
}

bool send_all(int fd, const char* data, size_t n)
{
    while (n > 0) {
        if (!wait_fd(fd, POLLOUT, IO_TIMEOUT_MS)) return false;
        const ssize_t w = ::send(fd, data, n, MSG_NOSIGNAL);
        if (w <= 0) {
            if (w < 0 && (errno == EINTR || errno == EAGAIN)) continue;
            return false;
        }
        data += w;
        n -= (size_t)w;
    }
    return true;
}

// A client's connection without TLS, as PeerTls::Link gives it.
class PlainLink final : public PeerTls::Link
{
  public:
    explicit PlainLink(int fd) : fd_(fd) {}
    size_t read(char* out, size_t size, int timeout_ms) override
    {
        if (!wait_fd(this->fd_, POLLIN, timeout_ms)) return 0;
        const ssize_t n = ::recv(this->fd_, out, size, 0);
        return n > 0 ? (size_t)n : 0;
    }
    bool write(const char* data, size_t size, int) override { return send_all(this->fd_, data, size); }

  private:
    int fd_;
};

int listen_on(uint16_t port, int type, uint16_t* bound)
{
    const int fd = ::socket(AF_INET, type, 0);
    if (fd < 0) return -1;
    const int one = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#ifdef SO_REUSEPORT
    if (type == SOCK_DGRAM) ::setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, &one, sizeof one);
#endif
    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port        = htons(port);
    if (::bind(fd, (sockaddr*)&addr, sizeof addr) != 0 || (type == SOCK_STREAM && ::listen(fd, 4) != 0)) {
        ::close(fd);
        return -1;
    }
    socklen_t len = sizeof addr;
    if (bound && ::getsockname(fd, (sockaddr*)&addr, &len) == 0) *bound = ntohs(addr.sin_port);
    return fd;
}
}   // namespace

PeerServer::PeerServer(PeerResponder& responder, uint16_t udp_port, uint16_t tcp_port)
    : responder_(responder), udp_port_(udp_port), tcp_port_(tcp_port)
{
}

PeerServer::~PeerServer() { this->stop(); }

std::string PeerServer::start()
{
    if (this->thread_.joinable()) return {};
    this->udp_ = listen_on(this->udp_port_, SOCK_DGRAM, &this->udp_port_);
    if (this->udp_ < 0) {
        klog::warn("peer", "server: udp listen failed (errno {})", errno);
        return "could not listen for peers' questions";
    }
    this->tcp_ = listen_on(this->tcp_port_, SOCK_STREAM, &this->tcp_port_);
    if (this->tcp_ < 0) {
        ::close(this->udp_);
        this->udp_ = -1;
        klog::warn("peer", "server: tcp listen failed (errno {})", errno);
        return "could not listen for peers' downloads";
    }
    this->responder_.set_port(this->tcp_port_);
    this->stop_ = false;
    this->thread_ = std::thread([this] { this->run(); });
    klog::info("peer", "server: listening, udp {} tcp {}", this->udp_port_, this->tcp_port_);
    return {};
}

void PeerServer::stop()
{
    this->stop_ = true;
    if (this->thread_.joinable()) {
        this->thread_.join();
        klog::info("peer", "server: stopped");
    }
    if (this->udp_ >= 0) ::close(this->udp_);
    if (this->tcp_ >= 0) ::close(this->tcp_);
    this->udp_ = this->tcp_ = -1;
}

void PeerServer::run()
{
    while (!this->stop_) {
        pollfd fds[2] = {{this->udp_, POLLIN, 0}, {this->tcp_, POLLIN, 0}};
        if (::poll(fds, 2, 200) <= 0) continue;
        if (fds[0].revents & POLLIN) {
            std::byte    buffer[lantern::max_discovery_datagram + 1];
            sockaddr_in  from{};
            socklen_t    len = sizeof from;
            const ssize_t n = ::recvfrom(this->udp_, buffer, sizeof buffer, 0, (sockaddr*)&from, &len);
            if (n > 0 && (size_t)n <= lantern::max_discovery_datagram) {
                const std::string reply = this->responder_.answer_datagram(std::span<const std::byte>(buffer, (size_t)n));
                if (!reply.empty()) {
                    const ssize_t sent = ::sendto(this->udp_, reply.data(), reply.size(), 0, (sockaddr*)&from, len);
                    klog::verbose("peer", "udp reply sent: {}", (long long)sent);
                }
            }
        }
        if (fds[1].revents & POLLIN) {
            sockaddr_in from{};
            socklen_t   len = sizeof from;
            const int   fd = ::accept(this->tcp_, (sockaddr*)&from, &len);
            if (fd < 0) {
                klog::debug("peer", "accept failed (errno {})", errno);
                continue;
            }
            char text[INET_ADDRSTRLEN] = {};
            ::inet_ntop(AF_INET, &from.sin_addr, text, sizeof text);
            this->accepted_++;
            this->serve(fd, text);
            ::close(fd);
        }
    }
}

void PeerServer::serve(int fd, const std::string& remote)
{
    if (!this->responder_.allowed()) {
        klog::info("peer", "serve: connection closed, refused by the parental controls");
        return;
    }
    std::unique_ptr<PeerTls::Link> link;
    if (this->responder_.tls_) link = this->responder_.tls_->accept(fd, HANDSHAKE_TIMEOUT_MS);
    else link = std::make_unique<PlainLink>(fd);
    if (!link) return;
    std::string head;
    char        buffer[1024];
    for (int served = 0; served < MAX_REQUESTS && !this->stop_; served++) {
        // The first request has ten seconds to come; the next of a connection kept open, two: one client at a time.
        while (head.find("\r\n\r\n") == std::string::npos) {
            if (head.size() > MAX_HEAD) {
                klog::debug("peer", "serve: head too long ({} bytes read)", head.size());
                return;
            }
            const size_t n = link->read(buffer, sizeof buffer, served == 0 || !head.empty() ? IO_TIMEOUT_MS : NEXT_REQUEST_MS);
            if (n == 0) {
                if (served == 0) klog::verbose("peer", "serve: peer closed or silent before the head was complete ({} bytes read)", head.size());
                return;
            }
            head.append(buffer, n);
        }
        const size_t end = head.find("\r\n\r\n") + 4;
        PeerResponse r = this->responder_.answer_request(std::string_view(head).substr(0, end), remote, this->responder_.tls_ != nullptr);
        const bool   is_head = head.compare(0, 5, "HEAD ") == 0;
        head.erase(0, end);   // a request has no body here: what follows is the next one
        bool ok = link->write(r.head.data(), r.head.size(), IO_TIMEOUT_MS);
        if (ok && !r.body.empty() && !is_head) ok = link->write(r.body.data(), r.body.size(), IO_TIMEOUT_MS);
        if (ok && r.given) {
            ok = this->responder_.send_given(r, [&](const char* data, size_t n) {
                if (this->stop_ || !this->responder_.allowed()) return false;
                return link->write(data, n, IO_TIMEOUT_MS);
            });
            if (!ok) klog::info("peer", "serve: a game's chunk was not given whole (cut, stopped, or not what its server listed)");
        } else if (ok && !r.file.empty()) {
            FILE* f = std::fopen(r.file.c_str(), "rb");
            if (f && std::fseek(f, (long)r.offset, SEEK_SET) == 0) {
                uint64_t left = r.length;
                while (ok && left > 0) {
                    if (!this->responder_.allowed()) {
                        klog::info("peer", "serve: transfer stopped by the parental controls");
                        ok = false;
                        break;
                    }
                    const size_t want = (size_t)std::min<uint64_t>(left, sizeof buffer * 16);
                    static thread_local std::vector<char> chunk(sizeof buffer * 16);
                    const size_t got = std::fread(chunk.data(), 1, want, f);
                    if (got == 0) break;
                    ok = link->write(chunk.data(), got, IO_TIMEOUT_MS);
                    left -= got;
                }
                ok = ok && left == 0;   // a file cut short is not the length that was announced
            } else {
                ok = false;
            }
            if (f) std::fclose(f);
        }
        if (!ok) klog::debug("peer", "serve: transfer to the peer was cut short");
        else klog::verbose("peer", "serve: done ({} bytes)", r.file.empty() && !r.given ? 0u : (uint64_t)r.length);
        if (r.slot) this->responder_.release();
        if (!ok || !r.keep_open) return;
    }
}

}   // namespace lantern_app
