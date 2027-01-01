// What this console needs to serve files to its peers (SPEC.md 19.4),
// kept in config/boreale/pulka/peers.json (schema 1): its own uid, the grant
// key of each server it paired with (the handshake's `peers.key`, read over
// the pinned connection), the files it holds whole, each with the size
// and SHA-256 it checked at install time, the key of its certificate as a
// peer (sealed for this console) and the peers its user pinned (SPEC.md
// 19.6). A file of a newer schema is read
// as empty and never written over; keys this version does not know are kept
// when it writes. Plain C++, host-tested (tests/lantern_peer_book).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <lantern/lantern.hpp>

namespace lantern_app
{

struct HeldFile
{
    std::string sha256;   // 64 lower-case hex digits
    uint64_t    size = 0;
    std::string path;     // from the SD root, "/switch/x/x.nro"
};

// A peer its user chose to trust from now on: what it showed then.
struct PinnedPeer
{
    lantern::PeerPin pin;
    std::string      name;        // the one it gave ("" for none): a label, never what it is known by
    int64_t          since = 0;   // Unix seconds, 0 when unknown
};

class PeerBook
{
  public:
    static constexpr size_t MAX_SERVERS = 32;
    static constexpr size_t MAX_HELD = 512;
    static constexpr size_t MAX_PINS = 64;

    bool load(const std::string& path);
    bool save(const std::string& path) const;

    // This console's own uid as a peer (a random UUID, made on first use).
    const std::string& uid() const { return this->uid_; }
    void               set_uid(const std::string& uid) { this->uid_ = uid; }

    // The grant key (64 hex digits) of the server of `server_uid`.
    void                       set_server(const std::string& server_uid, const std::string& key_hex);
    const std::map<std::string, std::string>& servers() const { return this->servers_; }

    // Holds the file of `sha256` at `path`; a file at the same path is replaced.
    void                  hold(const HeldFile& file);
    void                  release(const std::string& path);
    const std::vector<HeldFile>& held() const { return this->held_; }
    const HeldFile*       find(const std::string& sha256) const;

    // The private key of this console's certificate as a peer, sealed
    // (util/secret_box); "" until sharing is first turned on.
    const std::string& tls_key() const { return this->tls_key_; }
    void               set_tls_key(const std::string& sealed) { this->tls_key_ = sealed; }

    // The peers pinned, by their uid. pin() is false when the book is full or
    // the uid is not one (a peer without a uid is never pinned).
    const std::map<std::string, PinnedPeer>& pins() const { return this->pins_; }
    bool                  pin(const std::string& peer_uid, const PinnedPeer& peer);
    bool                  unpin(const std::string& peer_uid);

    bool newer = false;   // the file on disk is of a later schema: not written

  private:
    std::string                        uid_;
    std::map<std::string, std::string> servers_;
    std::vector<HeldFile>              held_;
    std::string                        tls_key_;
    std::map<std::string, PinnedPeer>  pins_;
    std::string                        pins_read_;   // the file's "pins" (a JSON object): what this version does not know of them is kept
    std::string                        extra_;   // the keys of the file this version does not know (a JSON object)
};

// A random version-4 UUID from `bytes` (16 random bytes).
std::string uuid_from(const uint8_t bytes[16]);

}   // namespace lantern_app
