// lantern_app/without_server — a file read while its server is away (SPEC.md § 27.6): by the permit it signed for this
// console, kept with its catalogue (lantern_app/kept_catalogue), its mirrors give what the catalogue lists. The Lantern
// client does the asking: the server first, its mirrors when it does not answer, the server again each minute. A mirror
// is trusted for nothing: each chunk is checked by the list the catalogue names.
//
// Consoles nearby that installed the game may give it too, two at most, when the server lets its consoles do so and
// this console's user turned that on (let_nearby, off until then): only one that shows a card the server signed for
// the very certificate of its connection is sent the permit, and it is trusted for nothing either.
//
// This is for as long as the server is away and no longer: such a reading takes no place in its line (§ 25), so that who
// reads stops with SERVER_BACK once it answers, and opens the file there as ever. In maintenance the server has said what
// it wants of its consoles, and none of this is used.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <lantern/lantern.hpp>

#include "lantern_app/peers.hpp"

namespace lantern_app
{

using Permit = std::shared_ptr<const lantern::KeptPermit>;

// What ends a reading without the server: it answers again.
extern const char* const SERVER_BACK;
// What is said of a file that nobody has while it is away.
extern const char* const NOBODY;

// `permit` opens the file `sha256` (64 hex digits) at `now` (Unix seconds), and says who may be asked for it.
bool opens(const Permit& permit, const std::string& sha256, std::int64_t now);
// The same for any file: worth showing the server's games while it is away.
bool opens_some(const Permit& permit, std::int64_t now);

// The server `uid` did not answer, or did: what is read next need not wait for its silence again, for a minute. Any thread.
constexpr std::chrono::seconds AWAY_FOR{60};
void note_away(const std::string& uid, bool away);
bool lately_away(const std::string& uid);

// Whether this console's user lets it take a game from a console nearby (config take_nearby), and how those of a
// server's network are found: lantern_app::peers_of on the console, none in a test. Off, with nobody, until set. Any thread.
using Nearby = std::function<std::vector<PeerAddress>(const std::string& server_uid)>;
void let_nearby(bool on, Nearby find = {});
bool nearby_let();
// The consoles that may be asked for a file of `permit`'s server: none unless let, and unless that server lets its
// consoles give. Asks the network, once a minute at most: off the UI thread.
std::vector<PeerAddress> nearby_for(const Permit& permit);

// A link between two consoles is up (action/direct_flow, SPEC.md § 19.8): while it is, the console at its other end
// is the one asked, found by `find` — the user joined it by a press, so it is asked whether or not take_nearby is on.
// Nothing again once the link drops. Any thread.
void set_link(Nearby find);
bool linked();
// Whether a server away is done without: as the user set it (config without_server), or while a link is up, which the
// user made by a press to read from the console at its other end.
bool without_wanted(bool setting);

// One file read so, with the permit it goes by.
struct AwayFile
{
    AwayFile(lantern::SourceMemory& memory, const lantern::DownloadTarget& target, Permit p, std::int64_t now, std::vector<PeerAddress> near = {},
             bool link = false)
        : permit(std::move(p)), nearby(std::move(near)), endpoints(endpoints_of(nearby)), file(memory, target, permit.get(), endpoints, now, {}, link)
    {
    }
    const Permit                             permit;      // outlives the file, as these two do
    const std::vector<PeerAddress>           nearby;
    const std::vector<lantern::PeerEndpoint> endpoints;   // views of `nearby`
    lantern::NearbyFile                      file;

  private:
    static std::vector<lantern::PeerEndpoint> endpoints_of(const std::vector<PeerAddress>& all)
    {
        std::vector<lantern::PeerEndpoint> out;
        for (const PeerAddress& a : all) out.push_back(a.endpoint());
        return out;
    }
};

}   // namespace lantern_app
