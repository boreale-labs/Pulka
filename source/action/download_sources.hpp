// download_sources — the servers a download reads, one at a time (install::RelaySource): its own first, then another one
// that has the very same file when it fails (download/roster). Each one is read with its own access, over its own
// connections: nothing of one server is ever told to another. Who else has the file is worked out on the UI thread from
// the catalogues read (library_flow::places) and may change while the download runs; that a server may take over from
// another (Connections, "Also download elsewhere") and is not in maintenance is looked at again at each change.
//
// A file whose chunks a server lists is checked by them, whoever sends it, and one list serves for all of them
// (lantern_app/file_chunks). A server's mirrors are not places: they give its files, by its grant, and the Lantern client
// sees to them inside the reading of that server (lantern_app/range_source).
//
// A server that does not answer, and is not in maintenance, is not left at once: its own mirrors give the file by the
// permit it signed in advance (lantern_app/without_server), the setting allowing it; then the others have their turn. It
// is still that server's reading, taken up as ever at the same byte once it answers.
//
// While one is read by a list of its chunks, another one that has the file may be read beside it, two at the most, when the
// whole comes faster so (install/two_sources). It is one of the same places, by its own access too: no mirror of its own, no
// place taken in its line, and what it asks to wait for ends its part. One that brought nothing more is left alone for an hour.
//
// What comes later plugs in here: a console nearby is one more Place, tried in its turn.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <chrono>
#include <expected>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "download/roster.hpp"
#include "install/relay_source.hpp"
#include "install/two_sources.hpp"
#include "lantern_app/file_chunks.hpp"
#include "lantern_app/package.hpp"
#include "lantern_app/range_source.hpp"

namespace download_sources
{

// Who else has the file: set on the UI thread, read on any.
class Others
{
  public:
    void                         set(std::vector<download::Place> places);
    std::vector<download::Place> get() const;

  private:
    mutable std::mutex           lock;
    std::vector<download::Place> all;
};

// The download goes on from another server: from which one, and why it was left. On the thread that reads.
struct Move
{
    download::Place to;
    std::string     from_id, from, why;   // `from`: its name
    bool            wrong = false;        // what it gave did not match
};

// Another server gives a part of the file too, beside the one read (`on`), or no more: `why` for a failure, "" when it was
// no faster by it.
struct Beside
{
    std::string id, name, why;
    bool        on = false, wrong = false;   // `wrong`: what it gave did not match
};

struct Options
{
    lantern_app::PackageRequest request;   // its address and its chunks are each server's own (Place)
    download::Place             own;
    const Others*               others = nullptr;
    const std::atomic<bool>*    stop = nullptr;
    int                         connections = 1;
    uint64_t                    piece = lantern_app::RangeSource::PIECE;
    lantern_app::Waits          waits;     // `stay` asked only when nobody else has the file
    std::function<void(const Move&)> moved;
    bool                        without = false;   // a server away: from its mirrors (config, without_server)
    // Told as the reading goes on without the server of that id (true), and as it is from the server again; on the thread that reads.
    std::function<void(const std::string& server_id, bool)> away = nullptr;
    std::function<void(const Beside&)> beside = nullptr;   // on any thread
    // When another server is worth trying, for the tests and the simulator; what it calls is set here.
    install::TwoSources::Options two = {};
};

// The permit to read `sha256` by while `server` is away; null when it cannot be, or `wanted` is false. May read the SD card.
lantern_app::Permit permit_for(const lantern_kit::Server& server, const std::string& sha256, bool wanted);
// Whether a failure for `why` may be a server that is away: the Lantern client then asks it once more before it asks a mirror.
bool may_be_away(const std::string& why);
// Whether `server`, in whose line this console waits, does not answer any more: a refusal and a maintenance are answers. What
// is read next then need not wait for its silence. `url`: a file of its own, for its address. Off the UI thread.
bool gone(const lantern_kit::Server& server, const std::string& url);

// Which server comes next, for one run of a job; every place that fetches for it asks the same one.
class Chooser
{
  public:
    Chooser(download::Place own, const Others* others);
    // The place to read from after `failed` (its why, whether it was wrong), the first one without; why not when none is left.
    std::expected<download::Place, std::string> next(const install::RelaySource::Failure* failed);
    // Whether another one than that read now could be asked. Any thread.
    bool        other() const;
    std::string name_of(const std::string& server_id) const;
    // Where `server_id` has the file, asked or not.
    std::optional<download::Place> place_of(const std::string& server_id) const;
    // Those that may be read beside `first`, in their order; and one of them that failed. Any thread.
    std::vector<download::Place>   beside(const std::string& first) const;
    void                           failed_beside(const std::string& server_id, const std::string& why, bool wrong);
    void                           forgive(const std::string& server_id);   // the list was wrong, not that one

  private:
    std::vector<download::Place> open_to(const std::string& from) const;   // those that may be asked after it

    const download::Place own;
    const Others* const   others;
    mutable std::mutex    lock;
    download::Roster      roster;
    std::string           now;   // the server read
};

// The bytes of a package from its servers, for a RelaySource. Must outlive it.
class Supplies
{
  public:
    explicit Supplies(Options options);
    std::expected<install::Supply, std::string> next(const install::RelaySource::Failure* failed);
    // How the reading went, all servers together. Any thread.
    lantern_app::RangeStats       stats() const;
    // What each one gave, as the relay counted it.
    std::vector<download::Served> served(const install::RelaySource& relay) const;
    // The list of the file's chunks, when a server gave one that every byte read matched.
    std::optional<lantern::ChunkIndex> chunks() { return index.had(); }

  private:
    class ServerSource;
    // Whether to leave a server's line for `place`: only when it sends the file now.
    bool                             sends_now(const download::Place& place) const;
    std::expected<install::Supply, std::string> open(const download::Place& place);
    // From the server itself; and from its mirrors, `answers` said when it turns out to answer.
    std::expected<install::Supply, std::string> open_there(const lantern_kit::Server& server, const download::Place& place);
    std::expected<install::Supply, std::string> open_away(const lantern_kit::Server& server, const download::Place& place, const lantern_app::Permit& permit);
    // `first` with another server beside it when that is faster.
    install::Supply                  with_another(const download::Place& place, std::unique_ptr<install::LaneSource> first, bool mixes);
    std::vector<download::Place>     to_try(const std::string& first) const;
    std::optional<install::TwoSources::Second> open_beside(const std::string& first);
    bool                             in_doubt(const std::string& id);
    void                             told_beside(const std::string& first, const std::string& id, install::TwoSources::Said how, const std::string& why);
    lantern_app::PackageRequest      request_for(const download::Place& place);
    // After a failure of the source read: the same server's other way, when there is one. Else `failed` says why not.
    std::optional<install::Supply>   same_server(install::RelaySource::Failure& failed);
    void                             now_away(const std::string& server_id, bool away);

    const Options                   options;
    Chooser                         chooser;
    lantern_app::SharedIndex        index;     // the file's, whoever it is read from
    std::string                     without;   // the server read without it now, "" for none; the thread that reads
    mutable std::mutex              lock;
    std::set<std::string>           tried;     // beside another one, for this file
    std::set<std::string>           lied;      // of those, the ones that sent other bytes
    std::vector<std::pair<std::string, lantern_app::RangeStats>> before;   // of the servers left, by their id
    std::vector<std::pair<std::string, const lantern_app::RangeSource*>> reading;   // two while their bytes are compared
};

// `fetch` from the job's server, then from the others that have the file, until one brings it whole: for what is written
// to a file taken up where it stands and checked as one. `drop`: the file is deleted, before one server is asked for all
// of it when what several gave does not match. "" or why not.
struct Fetched
{
    bool        ok = false, stopped = false;
    std::string why = {};
};
// One server's part of it: from the server, and by `permit` (null: none) from its mirrors for as long as it does not answer.
Fetched fetch_or_without(const lantern_kit::Server& server, const lantern_app::Permit& permit, const std::function<Fetched(const lantern_app::Permit&)>& fetch,
                         const std::function<void(const std::string& server_id, bool)>& away = nullptr);
Fetched fetch_from_any(Chooser& chooser, const std::function<Fetched(const download::Place&)>& fetch, const std::function<void()>& drop,
                       bool begun, const std::function<void(const Move&)>& moved);

}   // namespace download_sources
