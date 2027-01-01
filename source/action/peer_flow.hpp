// peer_flow — this console serving its files to the other consoles of its
// network (SPEC.md 19.4), once its user turns it on (config share_files, off
// by default). It keeps the peers book (config/boreale/pulka/peers.json): the
// grant key of each server the console paired with, and the homebrew files
// it holds whole; while the setting is on, it runs lantern_app::PeerServer
// over them, and while it is off nothing listens. The other way round, it
// asks the user which consoles this one may take a file from (SPEC.md 19.6),
// and keeps in the same book those they pinned. Neither way goes through while
// the console's parental controls refuse it (util/free_comm): the server then
// answers nobody, and starts answering again by itself once they allow it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "lantern_app/peer_book.hpp"
#include "lantern_app/peer_session.hpp"

namespace peer_flow
{

// At start-up, and when the setting changes: the server runs exactly while
// config share_files is on.
void apply();
void shutdown();
// A server's permit was read again, or taken back: the games given (action/give_flow) follow what it lets now.
void permit_changed();
// A link between two consoles came up or dropped: what is shared is served on it, or no longer.
void set_link(bool up);

// The grant key (64 hex digits) a paired server's handshake gave.
void note_server(const std::string& server_uid, const std::string& key_hex);

// A file written to the SD card whole, whose size and SHA-256 were checked
// against the server's document; `sd_path` starts at the SD root with '/'.
void hold(const std::string& sha256_hex, uint64_t size, const std::string& sd_path);
// How many files this console holds whole for the others (what it gives
// while sharing is on).
size_t held_count();

// How many other consoles answer on this network for the first paired
// server (asked in the background, at most once a minute); `done` runs on the
// UI thread, 0 when there is no server or no answer.
void count_nearby(std::function<void(size_t)> done);

// Whether this console serves now: the setting is on and nothing stopped it.
bool sharing();
// The fingerprint of this console's certificate as the other consoles show it
// ("3F9A 1C07 B2E4 55D0"), "" while it does not serve over HTTPS.
std::string identity();
std::string fingerprint(const lantern::Digest& spki);   // the same for another's

// ---- whom this console takes files from

// The pins of the book, for a lantern_app::PeerSession.
lantern_app::PeerPins& pins();
// The question on the screen; waits for the answer, so never on the UI
// thread. B, the first button, and the app quitting are all a refusal.
lantern::PeerChoice ask(const lantern_app::PeerQuestion& question);
// This console's own uid as a peer, "" until sharing was first turned on.
std::string uid();
// The consoles pinned, by their uid.
std::map<std::string, lantern_app::PinnedPeer> pinned();
bool                                           forget(const std::string& uid);

// Files that are gone or changed.
void release(const std::vector<std::string>& sd_paths);

}   // namespace peer_flow
