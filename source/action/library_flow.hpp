// library_flow — what the Catalogue tab does with its servers, on the
// network in the background: a server's catalogue fetched (library/client)
// and gathered by game (library/titles), kept for this run so the tab shows
// it again at once; a LAN server's own certificate shown to be trusted
// (its key's fingerprint, to compare with the server's: pin on first use)
// and the fetch made again once it is; the servers of this network found
// (library/http_transport's discovery) to add one; and a game's items
// added to the downloads (action/download_flow), which send the
// credentials and the pin only to the server they are for.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "download/queue.hpp"
#include "download/roster.hpp"
#include "lantern_app/fetch.hpp"
#include "lantern_kit/servers.hpp"
#include "library/titles.hpp"
#include "library/together.hpp"
#include "ui/ui.hpp"

namespace library_flow
{

struct Loaded
{
    lantern_kit::Server              server;   // as it was fetched with
    lantern_app::Fetched         fetch;
    std::vector<library::Title>  titles;
    bool                         kept = false;   // as last read, from the SD card: the server is in maintenance, or `away`
    bool                         away = false;   // it does not answer: its mirrors may give these by the permit kept (without_server)
    std::string                  away_why;       // why it could not be read then, as `done` of load() is told
    // together()'s, of several servers: these, and for each item which one has it, for each title the first that does.
    // `server` and the rest of `fetch` are nobody's then: what is asked of a server goes through these.
    // apart()'s: the same, each title being of `first` alone.
    std::vector<std::shared_ptr<const Loaded>> servers;
    std::vector<library::Origin>               from;
    std::vector<size_t>                        first;
    bool                                       apart = false;
};

// The permit by which the server's games can be had while it does not answer: the setting on, good for now, with a mirror that
// takes it. As known already, null before its catalogue or a download read it.
std::shared_ptr<const lantern::KeptPermit> without_server(const lantern_kit::Server& server);
// Whether it opens the job's file.
bool without_server(const download::Job& job);
// `server`'s catalogue is the kept one, and its maintenance is over or it did not answer: to be read again.
bool stale(const lantern_kit::Server& server);
// The catalogue last fetched for `server_id` in this run; nullptr when none.
std::shared_ptr<const Loaded> loaded(const std::string& server_id);
// The catalogues read in this run as one (library/together): each game once,
// with every server's packages of it. The only one read as it is; nullptr when
// none is. The same pointer until a catalogue is read or forgotten.
std::shared_ptr<const Loaded> together();
// The same, each server's games on their own, one server after the other
// (library/apart); nullptr when none is read. Kept as long as someone holds it.
std::shared_ptr<const Loaded> apart();
// A game of a catalogue in its server's own: apart()'s to where it comes from, any other as it is.
std::pair<std::shared_ptr<const Loaded>, size_t> own_place(const std::shared_ptr<const Loaded>& data, size_t index);
// The first server that has the game `index` of `data`: its name, its services.
const Loaded& server_of(const Loaded& data, size_t index);
// Every one that has it, the servers' order; its own alone when they are apart.
std::vector<std::shared_ptr<const Loaded>> servers_of(const std::shared_ptr<const Loaded>& data, size_t index);
// Forgets it (the server changed or went).
void forget(const std::string& server_id);
// Why it could not be read a moment ago (FAILED_S), as load()'s `done` was told; "" else. For who can wait to ask it again.
constexpr int FAILED_S = 60;
std::string failed(const std::string& server_id);

// Fetches `server`'s catalogue; `done` on the UI thread with it, or nullptr
// and why not. A LAN certificate not trusted yet asks first: trusted, the
// pin is saved with the server and the fetch made again; refused, `done`
// gets nullptr and "" (nothing to show). A few servers at a time
// (library/reads), so that one that does not answer keeps no other waiting; a
// server already being read is not asked twice, each `done` is given its answer.
// A server that wants a sign-in asks for it as part of the fetch, which goes
// on until it is answered: no other server's question comes meanwhile.
// `Ask::Once`, for a read the screen can do without: the sign-in already
// declined for this server in this run is not asked again.
enum class Ask { Always, Once };
void load(const lantern_kit::Server& server, const std::function<void(std::shared_ptr<const Loaded>, std::string)>& done,
          Ask ask = Ask::Always);
bool loading();
bool reading(const std::string& server_id);   // this one is, or its turn comes
// Why a server's answer did not come (Done, lantern_app's `why`), in the player's words: the client's own are in the journal.
std::string reason_text(const std::string& why);

// The servers that answer on this network, in a list to add one from
// (activity/server_activity, its address filled); `saved` as the editor's.
void discover(const std::function<void(const std::string& id)>& saved);
// The editor, for a new server or `server`.
void add(const std::function<void(const std::string& id)>& saved);
void edit(const lantern_kit::Server& server, const std::function<void(const std::string& id)>& saved);

// What the console has installed (install::installed_versions), read with
// each catalogue and again after an install; empty until then.
using Installed = std::map<uint64_t, uint32_t>;
std::shared_ptr<const Installed> installed();

// What Pulka placed under /Games/ for a launcher (a `nup`, placed.json): title id -> version.
Installed placed();
// Deletes a placed game's files and forgets it (a launcher's saves are never touched); "" or why not.
std::string remove_placed(uint64_t title_id);

// What the console has installed, read again (an install ended); `after`
// then, on the UI thread.
void reread_installed(const std::function<void()>& after);

// These items of `l`'s catalogue (indexes in fetch.catalog.items) added to
// the downloads (action/download_flow); how many were (one already
// waiting or running, from any server, is not added twice). Each from the
// best server read in this run that has the same package, in the same format:
// one on this network first, then the one its downloads ran fastest from
// (note_speed), else the one `l` has it from.
// `repair`: the packages are installed though the console lists them (their damaged files were deleted).
// A package made for a newer system than this console's is not added at once:
// the user is asked first, or told it cannot run when the package says so
// itself. The question is this file's, one for all the calls of a moment.
struct Queued
{
    size_t added = 0;
    size_t asked = 0;   // waiting for the user, or refused: said on the screen already
    size_t other_console = 0;   // Switch 2 Editions left out: this console is not a Switch 2
};
Queued install(const Loaded& l, const std::vector<size_t>& items, bool repair = false);
// The very file of `job` (its SHA-256 and its size) on the other servers read in this run, that are not in maintenance
// and may take over from the job's (Connections, "Also download elsewhere"), the best first: a download goes on from
// one of them at the same byte (action/download_sources).
std::vector<download::Place> places(const download::Job& job);
// Another package of the job's version, of the same kind, on such a server or on the job's own: for when no server gives
// its file. None that the job was already done with (Job::packages), nor of a server `avoided` says no to.
struct OtherPackage
{
    download::Place place;
    std::string     sha256;
    uint64_t        size = 0;
};
std::optional<OtherPackage> other_package(const download::Job& job, const std::function<bool(const std::string&)>& avoided);
// What a download from `server_id` runs at (bytes a second), kept for
// install() to choose its server: an average of what it was told.
void note_speed(const std::string& server_id, double bytes_per_second);

// What a game of a catalogue (`index` in data->titles) offers, for its
// page (activity/game_activity), by the page's tabs: everything the console
// does not have of it at once (the base game, its newest update when newer
// than the one installed, its add-ons) and the base game; its updates,
// newest first, and its newest at once when the console has an older one;
// its add-ons, and the missing ones at once. Each line: its size, or that
// the console has it; A on one adds it to the downloads. `more`: lines of
// the caller's (the Library's: delete the game). `facts`: its title id,
// its size, the version installed.
struct GameLines
{
    std::vector<ui::Choice> main;      // everything missing, then the base game
    std::vector<ui::Choice> updates;   // the newest at once (when to get), then each
    std::vector<ui::Choice> dlcs;      // the missing ones at once (two or more), then each
    std::vector<ui::Choice> more;
    std::string             facts;
    size_t                  update_count = 0, dlc_count = 0, dlcs_installed = 0;
    uint64_t                base_size = 0, updates_size = 0, dlcs_size = 0;
    uint32_t                installed_version = 0, latest_version = 0;   // 0: none
    bool                    installed = false;   // the base game is on the console
    bool                    edition_elsewhere = false;   // a server has it as a Switch 2 Edition only, and this console is not a Switch 2
    uint32_t                first_seen = 0;      // the day (YYYYMMDD) its server first listed it; 0: unknown
    // What its server's sheet adds (Lantern title sheet, bridge metadata): a wide picture and a short text for the page,
    // the newest version as the game names it ("1.0.3"), what the base game takes once installed (0: not said).
    std::string             banner_url, summary, latest_version_name;
    uint64_t                installed_size = 0;
};
GameLines game_lines(const std::shared_ptr<const Loaded>& data, size_t index, const std::vector<ui::Choice>& more = {});

// What the console does not have of a game (indexes in fetch.catalog.items): its base game, its
// newest update when newer than the one installed, its add-ons; what these weigh; and these added
// to the downloads, a toast saying how many.
std::vector<size_t> missing_of(const Loaded& data, size_t index);
uint64_t            size_of(const Loaded& data, const std::vector<size_t>& items);
void                take(const Loaded& data, const std::vector<size_t>& items, bool said = false);   // `said`: the screen shows it, no message

// "734 MB", "4,2 GB" (the language's decimal mark): a package's size.
std::string size_text(uint64_t bytes);
// "26 games", "1 game".
std::string games_count(size_t games);
// What a server's catalogue read has (`games` of them), and how it was reached: "26 games · on this network".
std::string games_text(const Loaded& l, size_t games);
// "Update 1.2.0", the version as the game shows it; "Update v131072" when the server did not say it.
std::string update_text(const library::Item& item);
// "Base game" or "Switch 2 Edition": what the item `i` of `t` (its base game or its edition) is called.
std::string game_text(const library::Title& t, size_t i);

// "214,200" or "214 200": a count (of reviews, of ratings) grouped by thousands, the other way round of the language's
// decimal mark.
std::string count_text(uint64_t n);

// Where a game is to be had: each server whose catalogue was read in this
// run and has it, in servers.json's order, with what it has of it ("Base
// game · 2 updates, the newest v65536 · 1 add-on").
struct Source
{
    std::string server_id;
    std::string server;   // its name
    std::string what;
    std::string brief;    // the same in a few words: "Game · 1.2.0 · 1 add-on"
    std::string file;     // its base game's file, by its SHA-256 and size, "" when not known
    bool        base = false;
    size_t      updates = 0, dlcs = 0;
    uint32_t    newest = 0;   // its newest update's version, 0: none
};
std::vector<Source> sources(uint64_t title_id);
// The same for the game `index` of a catalogue, from what it was made of (every server, apart too): nothing is read again.
std::vector<Source> sources_of(const std::shared_ptr<const Loaded>& data, size_t index);
// Whether these are several and all have the very same file of the base game, none with more beside it.
bool same_file(const std::vector<Source>& sources);

}   // namespace library_flow
