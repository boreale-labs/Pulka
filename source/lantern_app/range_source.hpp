// A package read where the installer asks, from a Lantern server: each read
// is a signed Range request (Client::read_range), so the install goes on as the
// bytes arrive and nothing is written to the SD card first. What it reads is
// not hashed whole (the installer reads out of order); the package's contents
// are checked by the installer, and the transport by TLS and the signatures.
//
// A content is read over several connections at once (install/split_stream):
// pieces of 2 to 8 MiB (fewer, larger requests cost the server less), handed on
// in order, at most one held per connection. The size follows the pace the
// install really has, whatever holds it back (the Wi-Fi or a wired adapter, the
// server, the decryption, the console's memory or the SD card written to), so
// that what is held is about HOLD_SECONDS of it (paced_piece); piece_for() caps
// it when the memory is short. Nothing on the SD card depends on their size: a read
// starts at any byte, so a job begun with another size goes on where it stood.
// A piece whose request fails for the network or a busy server is asked again
// from the byte it reached, over fewer connections; they come back one at a
// time once pieces pass again. A server that takes one request at a time ends
// up read that way. One that asks to come back later (Retry-After) is waited
// for, ten minutes at most without a byte; one in maintenance until it is over (Options::stay).
// One that has this console wait in its line ends the read there (IN_LINE), the
// place kept: what waits, and for how long, is the queue's to see to.
//
// A file whose chunks are known (Options::file, the index its server lists: SPEC.md § 22.5) is asked for on their
// borders, and none of a chunk is given before its SHA-256 matches. Its server's mirrors (§ 19.7) are then asked first,
// in the order and at the pace the Lantern client decides, the server last; a mirror that lies costs time and nothing
// else, a server that does ends the read (WRONG_BYTES). A server alone is asked for ranges as ever, checked as they
// fill, so that a cut in the middle of a chunk loses nothing. A read or a content that begins inside a chunk has the
// whole of it brought, the last one kept: what is read next is most often in it. Without an index: as it comes.
//
// What the server says slows its bytes (Lantern-Pace, SPEC.md § 6.7) counts the
// time waited for them apart. It is read off the answers by the tap and not by
// ClientConfig::pace: Client::read_range() tells that watch nothing of a refusal.
//
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "install/package.hpp"
#include "install/two_sources.hpp"
#include "lantern_app/line_watch.hpp"
#include "lantern_app/package.hpp"
#include <lantern/sources.hpp>

namespace lantern_app
{

// A transport that tells a range's bytes as they arrive, gives a request up as
// soon as it is told to, and keeps what the server says of its pace:
// Client::read_range() does none of it.
class RangeTap final : public lantern::Transport
{
  public:
    explicit RangeTap(lantern::Transport& t) : inner(t) {}
    lantern::Result<void> send(const lantern::Request& request, lantern::ResponseHandler& handler) override;
    // What the transport says of the addresses it reaches: without it, no client for a server in http://.
    [[nodiscard]] bool checks_addresses() const noexcept override { return inner.checks_addresses(); }

    // For the requests that follow: `arrived(bytes)` for each part of a 206's
    // body once it is in the buffer (false gives up), and what gives up. `line` is then told first, for a client that
    // must know that it is given up, and by nobody's fault.
    void watch(std::function<bool(size_t)> arrived, const std::atomic<bool>* stop, LineWatch* line = nullptr);
    void unwatch() { watch(nullptr, nullptr); }
    // A server that sends nothing for this long is given up; 0: the transport's own time.
    void patient(std::chrono::milliseconds time) { patience = time; }
    // What the last answer said of its bytes' pace; nothing when it did not.
    const std::optional<lantern::Pace>& pace() const { return said; }

  private:
    lantern::Transport&         inner;
    std::function<bool(size_t)> told;
    const std::atomic<bool>*    stopped = nullptr;
    LineWatch*                  over = nullptr;
    std::optional<lantern::Pace> said;
    std::chrono::milliseconds   patience{0};
};

// One connection's client, and what it alone uses. Must not outlive its platform.
struct RangeLink
{
    std::unique_ptr<lantern::ServerTrust> trust;       // a transport of its own's, null when it is the platform's
    std::unique_ptr<lantern::Transport>   transport;   // null when it is the platform's, shared
    std::unique_ptr<RangeTap>             tap;
    std::unique_ptr<LineWatch>            watch;       // null for one that reads neither chunks nor in its turn
    std::unique_ptr<lantern::Client>      client;
};

// The bytes of one request, for `connections` of them at once in a process that
// holds `used` of its `total` bytes (core/platform.h, platform_memory): as many
// as RangeSource::PIECE, down to RangeSource::LEAST_PIECE, so that the pieces
// take a quarter at most of what an install does not need for itself.
uint64_t piece_for(uint64_t used, uint64_t total, int connections);

// The bytes of the next request when the install goes at `pace` bytes a second
// (0: not known yet, the least): HOLD_SECONDS of it over `connections`.
uint64_t paced_piece(double pace, int connections, uint64_t most);

// The pace of what goes through, looked at about once a second: smoothed, for a
// card or a network that comes and goes.
class Pace
{
  public:
    // `bytes` more after `seconds` in all; true when the pace was looked at.
    bool   went(uint64_t bytes, double seconds);
    double get() const { return pace; }

  private:
    uint64_t pending = 0;
    double   since = 0, pace = 0;
};

// How the reading went, for the log.
struct RangeStats
{
    uint64_t bytes = 0;
    double   network_seconds = 0;   // spent waiting for bytes, by the streams and the reads
    double   answer_seconds = 0;    // of those, before the first byte of the request waited for
    // Of network_seconds, those after the server said what slows its bytes, by lantern::PaceWord.
    std::array<double, 3> said_seconds{};
    std::optional<lantern::Pace>          said;      // what it said last, and when
    std::chrono::system_clock::time_point said_at;
    bool     beside = false;        // read beside another one, whose word on its pace is the one kept
    double   held_seconds = 0;      // the pauses before a request made again, in none of the others
    double   write_seconds = 0;     // the streams' time spent in the installer (decrypted, hashed, written)
    int      connections = 1;       // the most opened
    int      fewest = 1;            // the fewest allowed after a failure
    int      retries = 0;           // requests made again
    uint64_t requests = 0;          // in all
    uint64_t largest = 0;           // the most bytes asked at once
    uint64_t from_mirrors = 0;      // of the checked bytes, those the server's mirrors gave, whether it answered or not
    uint64_t checked = 0;           // the server's, hashed here chunk by chunk ...
    double   check_seconds = 0;     // ... and the time it took, all connections together
    // `next` read after this, from another server maybe.
    RangeStats& operator+=(const RangeStats& next);
};

class RangeSource : public install::LaneSource
{
  public:
    static constexpr uint64_t PIECE = 8u << 20;         // one request's bytes, at most
    static constexpr uint64_t LEAST_PIECE = 2u << 20;   // at the start, on a slow console or a slow network, and when the memory is short
    static constexpr std::chrono::seconds LONG_WAIT{30};
    static constexpr double   HOLD_SECONDS = 3;         // of the install's pace, held or asked for at most, past LEAST_PIECE

    struct Options
    {
        int connections = 1;   // 1 to install::MAX_CONNECTIONS
        // Another link to the same server (package.hpp, open_link), null with
        // why not; called on any thread, one call at a time.
        std::function<std::unique_ptr<RangeLink>(std::string* why)> open = nullptr;
        // Told when a request was cut: the connections kept idle may be dead too.
        std::function<void()>     cut = nullptr;
        const std::atomic<bool>*  stop = nullptr;   // gives up at once, "cancelled"
        uint64_t                  piece = PIECE;    // at most (piece_for)
        std::chrono::milliseconds pause{500};       // before the first try again, three times more before each next one
        // Told that the server asks to come back later, as each such wait begins; on any thread.
        std::function<void(std::chrono::seconds)> later = nullptr;
        std::chrono::seconds      longest_wait{600};   // of those, for a request that brings nothing; 0: none is waited for
        // The server is in maintenance: whether to wait for its end here, for as long as it takes, asked again all
        // along on the threads that wait. Unset, or false: the read fails, saying so.
        std::function<bool()>     stay = nullptr;
        std::function<void(bool)> held = nullptr;   // told as such a wait begins (true) and as it is over; on any thread
        std::chrono::milliseconds look{2000};       // between two tries meanwhile: the client asks the server only at the time it gave
        // Whether the file can be had from elsewhere now: a failure is then tried once more only, and a wait of more than
        // LONG_WAIT not waited for. Unset: no. On any thread.
        std::function<bool()>     other = nullptr;
        // The file's chunks and its server's mirrors, found (Client::find_sources); without an index of chunks all of
        // the same size, or null: read as it comes, from the server alone.
        std::unique_ptr<lantern::FileSources> file = nullptr;
        // Instead of `file`, while the server is away: the file by its mirrors, whose chunks are known. The first read after
        // the server answered fails with SERVER_BACK.
        std::unique_ptr<AwayFile> away = nullptr;
        // Told of each request the server turned down, for what its answer ends; on any thread.
        std::function<void(const lantern::Error&)> refused = nullptr;
    };

    RangeSource(std::unique_ptr<RangeLink> first, PackageRequest request, Options options);

    uint64_t      size() const override { return request.size; }
    install::Done read(uint64_t offset, uint8_t* out, size_t n) override;
    install::Done stream(uint64_t offset, uint64_t length,
                         const std::function<bool(const uint8_t*, size_t)>& sink) override;
    RangeStats    stats() const;
    // For another server beside this one: not while mirrors give the file, which are several already, nor without a list of its chunks.
    uint64_t      border() const override { return options.away || this->by_mirrors() ? 0 : chunk_size; }
    install::Done piece(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop) override;
    install::Done stream_by(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink, const install::RangeFill& fill,
                            const install::SplitMore& more) override;
    int           connections() const override;
    uint64_t      room() const override { return options.piece * (uint64_t)this->connections(); }
    Spent         spent() const override;

  private:
    // A link in use, and which failure had been seen when it was taken.
    struct Lease
    {
        RangeLink* link = nullptr;
        int        epoch = 0;
    };
    using Moment = std::chrono::steady_clock::time_point;
    // A part of the time a piece took to come: its request not answered yet, or
    // (`held`) the pause before it is made again.
    struct Span
    {
        Moment from, to;
        bool   held = false;
    };
    install::Done run(uint64_t offset, uint64_t length, int connections, uint64_t most, const std::function<uint64_t(uint64_t)>& next_size,
                      const std::function<bool(const uint8_t*, size_t)>& sink, const install::RangeFill& fill, const install::SplitMore& more);
    void          note(uint64_t piece, Moment from, bool held);
    void          waited(uint64_t at, Moment from, Moment to);
    void          heard(const std::optional<lantern::Pace>& now);

    Lease         take(uint64_t offset, const std::atomic<bool>* stop);
    void          give_back(RangeLink* link);
    void          passed(size_t bytes);
    void          failed(int epoch, bool refused, const std::string& why);
    void          grow_later();
    bool          wait(std::chrono::milliseconds time, const std::atomic<bool>* stop);
    void          hold(bool on);
    install::Done fill(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told,
                       const std::atomic<bool>* stop);
    install::Done ask(uint64_t piece, uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told,
                      const std::atomic<bool>* stop);
    install::Done bring(uint64_t piece, uint64_t chunk, const std::atomic<bool>* stop);
    bool          by_mirrors() const;
    const lantern::ChunkIndex* index() const;
    bool          right(uint64_t offset, std::span<const uint8_t> chunk);

    const PackageRequest request;
    const Options        options;
    const uint64_t       chunk_size;   // of the index, 0 without one

    mutable std::mutex                      lock;
    std::condition_variable                 moved;
    std::vector<std::unique_ptr<RangeLink>> links;   // those opened
    std::vector<RangeLink*>                 idle;
    std::set<uint64_t>                      waiting;   // the offsets that want a link: the lowest first
    std::atomic<bool>                       back{false};   // the server answers again (Options::away)
    int                                     busy = 0;      // links in use or being opened
    int                                     holds = 0;     // the pieces waiting for the end of a maintenance
    std::mutex                              telling;       // Options::held in the order it happened; taken before `lock`
    int                                     allowed = 1;   // at most, now
    int                                     epoch = 0;     // failures that lowered it
    int                                     clean = 0;     // pieces passed since it moved, in LEAST_PIECE ones
    int                                     grow_after = 8;   // of them before one more is allowed
    bool                                    grown = false;    // one more was, since the last failure
    RangeStats                              counts;
    Pace                                    pace;      // of the streams, kept from one content to the next
    double                                  streamed = 0;   // seconds, in all
    bool                                    running = false;   // a stream does
    std::map<uint64_t, std::vector<Span>>   spans;     // by the byte each piece begins at: those not handed on yet
    std::mutex                              opening;   // one link opened at a time
    std::mutex                              edging;    // for the two below; taken before `lock`, and before a link is
    std::vector<uint8_t>                    edge;      // the last chunk read in part, whole and checked
    std::optional<uint64_t>                 edge_of;   // which
};

}   // namespace lantern_app
