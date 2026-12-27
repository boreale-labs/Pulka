// sim_mirrors — the demo server's mirrors (PULKA_SIM_MIRRORS, SPEC.md § 19.7) and the lists of its packages' chunks
// (§ 22.1), by which each chunk is checked whoever sends it. `on`: two mirrors, the one the server puts first and
// another; `wrong`: the first sends bytes that are not the file's; `some`: they hold every file but the first asked for. This console also has a permit for them all (§ 27), with
// which they give a file while the server is away: PULKA_SIM_AWAY=now, once its catalogue was read, =brief, for BACK_S
// then, =start, from the start (its catalogue kept by a run before).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <lantern/lantern.hpp>

namespace sim_lantern::mirrors
{

bool there();
// Whether the packages' chunks are listed: by it, and by both servers when they give one at once (sim_lantern_second).
bool lists();
// `apps` (the server's /apps), each package with where its list of chunks is; its files are under `dir`.
std::string apps(const std::string& apps, const std::string& dir);
// What it answers to `path`: a list of chunks. "" when there is none there.
std::string list(const std::string& path);
// The package with this SHA-256: its file, "" for none.
std::string file(const std::string& sha256);
// The addresses of `sha256` on each mirror, the one to ask first first.
std::vector<std::string> sources(const std::string& sha256);
// Whether `url` is on one of them, and whether that one sends other bytes.
bool asked(const std::string& url);
bool wrong(const std::string& url);

// Whether the server is away now; its catalogue was read.
bool away();
void read();
// § 27: the handshake with what it says of the permits, what it answers under /api/lantern/v1/offline ("" for nothing
// there), signed with `seed` for the console's key; that key.
std::string      handshake(const std::string& text);
std::string      offline(const std::string& path, const lantern::Ed25519Seed& seed, const char* uid);
lantern::KeySeed console_key();

}   // namespace sim_lantern::mirrors
