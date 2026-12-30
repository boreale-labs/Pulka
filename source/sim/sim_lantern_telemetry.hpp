// sim_lantern_telemetry — what the demo's Lantern server (sim_lantern) asks a
// console to share (§ 5.10, PULKA_SIM_SHARING), and what it was told. The
// document, what was stopped and the console's id on it stay in <data
// folder>/sim_lantern/telemetry.json, where the smoke test reads what left
// Pulka.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <string_view>

namespace sim_lantern::telemetry
{

// PULKA_SIM_SHARING=on: the server asks for everything, whatever Pulka reads of it.
bool offered();
// PULKA_SIM_SHARING=requires: its owner requires the system and the view, and proposes the games installed and the
// statistics; =requires-soon: the same from a day two weeks away. The pairing then goes as
// <data folder>/sim_lantern/pairing says ("waiting", "seen", "refused", "expired"), and is approved without it.
bool requires_some();
// Its handshake's `asks` member, as JSON.
std::string asks();
// Whether it holds this console: what it requires is in no document it was sent (and the day is come).
bool holds();
std::string pairing_said();
// The server does not answer, while <data folder>/sim_lantern/down is there.
bool down();

// The handshake `text` with the offer and its limits.
std::string handshake(const std::string& text);

// PULKA_SIM_RANKINGS=1: the server gives its four rankings, and a shelf with a game of theirs (§ 6.5). Without it, one
// that asks to share says that it ranks games and has no list yet.
bool ranks();
// The handshake `text` with its sections, and what /v1/sections answers.
std::string ranking_handshake(const std::string& text);
std::string sections();

struct Answer
{
    int         status = 404;
    std::string body{};
};
// A request to /v1/telemetry…: `method` "GET", "PUT" or "DELETE", `rest` what
// follows ("/<console>/<homebrew>[/<choice>]", without the query).
Answer handle(std::string_view method, const std::string& rest, const std::string& body);

// The access that shared it is withdrawn: it goes too, and `withdrawn` says so.
void withdraw();

}   // namespace sim_lantern::telemetry
