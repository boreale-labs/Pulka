// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/range_source.hpp"
#include "lantern_app/why.hpp"

#include <algorithm>
#include <cstring>
#include <new>

#include "install/split_stream.hpp"
#include "lantern_kit/maintenance.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
constexpr int                       TRIES = 4;            // of a request that brings nothing
constexpr int                       TRIES_ELSEWHERE = 2;  // ... when somebody else has the file
constexpr int                       GROW_AFTER_MOST = 128;
constexpr int                       AWAY_CONNECTIONS = 2;
// Left to the install itself: the window of a compressed content (128 MiB at
// most, zstd's own limit), and 64 MiB for the screens and a fetch ahead.
constexpr uint64_t                  INSTALL_NEEDS = 192ull << 20;
constexpr std::chrono::milliseconds LOOK{100};              // how often a wait looks at the stop

// Longer than any connection stays silent before it is given up: the console slept.
constexpr double                    ASLEEP = 120;

using Clock = std::chrono::steady_clock;

double seconds_since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

bool is_set(const std::atomic<bool>* stop) { return stop && stop->load(); }

// The network or a server busy for now: not a refusal, nor an answer that is wrong. Nor a maintenance: it has
// its own end, waited for apart (Options::stay).
bool passing(const lantern::Error& e)
{
    if (lantern_kit::maintenance::in_maintenance(e)) return false;
    return e.category() == lantern::Category::transport || e.status() == 408 || e.status() == 429 || e.status() >= 500;
}

// describe(), with the status a busy server gave when its words leave it out:
// download/recovery reads there whether the job is worth trying again.
std::string reason(const lantern::Error& e)
{
    std::string why = why_of(e);
    if (why == library::TERMS_HELD) return why;
    if (e.status() != 0 && !why.contains("HTTP ")) why += " (HTTP " + std::to_string(e.status()) + ")";
    return why;
}

class TapHandler final : public lantern::ResponseHandler
{
  public:
    TapHandler(lantern::ResponseHandler& h, const std::function<bool(size_t)>& told_, const std::atomic<bool>* stop_,
               LineWatch* over_, std::optional<lantern::Pace>& said_)
        : inner(h), told(told_), stop(stop_), over(over_), said(said_)
    {
    }
    bool on_status(std::uint16_t s) override
    {
        partial = s == 206;
        said.reset();   // of an earlier answer
        return !given_up([&]() { (void)inner.on_status(s); }) && inner.on_status(s);
    }
    bool on_header(std::string_view name, std::string_view value) override
    {
        const auto same = [](char a, char b) { return a == (b >= 'A' && b <= 'Z' ? b - 'A' + 'a' : b); };
        if (std::ranges::equal(std::string_view("lantern-pace"), name, same)) said = lantern::read_pace(value);
        return inner.on_header(name, value);
    }
    bool on_body(std::span<const std::byte> chunk) override
    {
        if (given_up([&]() { (void)inner.on_body(chunk); }) || !inner.on_body(chunk)) return false;
        return !partial || !told || told(chunk.size());
    }

  private:
    // Whether to stop here. The client is told of it first (`seen`): the one that sends is not to blame.
    bool given_up(const std::function<void()>& seen)
    {
        if (!is_set(stop)) return false;
        if (over) {
            over->give_up();
            seen();
        }
        return true;
    }
    lantern::ResponseHandler&          inner;
    const std::function<bool(size_t)>& told;
    const std::atomic<bool>*           stop;
    LineWatch*                         over;
    std::optional<lantern::Pace>&      said;
    bool                               partial = false;
};

// What an index says of each chunk's length, 0 when it does not fit what is done here.
uint64_t chunk_size_of(const lantern::ChunkIndex* index, uint64_t size)
{
    if (!index || index->chunker != lantern::Chunker::fixed || index->size != size) return 0;
    return index->chunker_size;
}

// The checked chunks into a piece, told as each comes.
class ChunkSink final : public lantern::DownloadSink
{
  public:
    ChunkSink(std::span<uint8_t> o, size_t& a, const std::function<bool(size_t)>& t, bool& r) : out(o), at(a), told(t), refused(r) {}
    lantern::Result<void> write(std::span<const std::byte> bytes) override
    {
        if (bytes.size() > out.size() - at) return lantern::fail(lantern::Category::usage, "more bytes than the piece");
        std::memcpy(out.data() + at, bytes.data(), bytes.size());
        at += bytes.size();
        refused = !told(at);
        if (refused) return lantern::fail(lantern::Category::usage, "stopped");
        return {};
    }
    lantern::Result<void> restart() override { return lantern::fail(lantern::Category::usage, "a piece does not start again"); }

  private:
    std::span<uint8_t>                 out;
    size_t&                            at;
    const std::function<bool(size_t)>& told;
    bool&                              refused;
};
}   // namespace

uint64_t piece_for(uint64_t used, uint64_t total, int connections)
{
    const uint64_t free = total > used ? total - used : 0;
    const uint64_t room = free > INSTALL_NEEDS ? (free - INSTALL_NEEDS) / 4 : 0;
    const uint64_t each = room / (uint64_t)std::clamp(connections, 1, install::MAX_CONNECTIONS);
    return std::clamp(each >> 20 << 20, RangeSource::LEAST_PIECE, RangeSource::PIECE);   // whole MiB
}

uint64_t paced_piece(double pace, int connections, uint64_t most)
{
    const double each = pace * RangeSource::HOLD_SECONDS / std::clamp(connections, 1, install::MAX_CONNECTIONS);
    if (each >= (double)most) return most;
    return std::min(most, std::max(RangeSource::LEAST_PIECE, (uint64_t)each >> 20 << 20));
}

RangeStats& RangeStats::operator+=(const RangeStats& next)
{
    bytes += next.bytes;
    network_seconds += next.network_seconds;
    answer_seconds += next.answer_seconds;
    for (size_t i = 0; i < said_seconds.size(); i++) said_seconds[i] += next.said_seconds[i];
    if (!next.beside) {
        said = next.said;
        said_at = next.said_at;
        beside = false;
    }
    held_seconds += next.held_seconds;
    write_seconds += next.write_seconds;
    connections = std::max(connections, next.connections);
    fewest = std::min(fewest, next.fewest);
    retries += next.retries;
    requests += next.requests;
    largest = std::max(largest, next.largest);
    from_mirrors += next.from_mirrors;
    checked += next.checked;
    check_seconds += next.check_seconds;
    return *this;
}

bool Pace::went(uint64_t bytes, double seconds)
{
    pending += bytes;
    const double took = seconds - since;
    if (took < 1) return false;
    const double now = (double)pending / took;
    pace = pace > 0 ? (pace + now) / 2 : now;
    since = seconds;
    pending = 0;
    return true;
}

lantern::Result<void> RangeTap::send(const lantern::Request& request, lantern::ResponseHandler& handler)
{
    TapHandler tapped(handler, told, stopped, over, said);
    if (over && is_set(stopped)) {   // nothing is asked, and the client knows why
        (void)tapped.on_status(206);
        return lantern::fail(lantern::Category::transport, "given up");
    }
    if (patience.count() == 0) return inner.send(request, tapped);
    lantern::Request hurried = request;
    hurried.patience = request.patience.count() > 0 ? std::min(request.patience, patience) : patience;
    return inner.send(hurried, tapped);
}

void RangeTap::watch(std::function<bool(size_t)> arrived, const std::atomic<bool>* stop, LineWatch* line)
{
    over = line;
    told = std::move(arrived);
    stopped = stop;
}

RangeSource::RangeSource(std::unique_ptr<RangeLink> first, PackageRequest r, Options o)
    : request(std::move(r)), options(std::move(o)), chunk_size(chunk_size_of(this->index(), request.size))
{
    if (chunk_size)
        klog::info("install", "range source: chunks of {} KiB, each checked before it is given, {} mirror(s){}", chunk_size >> 10,
                   options.away ? options.away->file.left() : options.file->left(), options.away ? ", the server is away" : "");
    else if (options.file) klog::debug("install", "range source: no index that is of use, read as it comes");
    idle.push_back(first.get());
    links.push_back(std::move(first));
    allowed = this->connections();
    counts.fewest = allowed;
    counts.beside = request.beside;
}

// A link for the piece at `offset`, opened when there are fewer than allowed;
// none when `stop` is set first.
RangeSource::Lease RangeSource::take(uint64_t offset, const std::atomic<bool>* stop)
{
    std::unique_lock<std::mutex> l(lock);
    for (;;) {
        waiting.insert(offset);
        while (!is_set(stop) && (busy >= allowed || *waiting.begin() != offset)) moved.wait_for(l, LOOK);
        waiting.erase(offset);
        moved.notify_all();
        if (is_set(stop)) return {};
        busy++;
        if (!idle.empty()) {
            RangeLink* link = idle.back();
            idle.pop_back();
            return { link, epoch };
        }
        // Fewer links than allowed: one more, while the others go on.
        l.unlock();
        std::string                why;
        std::unique_ptr<RangeLink> made;
        {
            const std::lock_guard<std::mutex> one(opening);
            if (!is_set(stop)) made = options.open(&why);
        }
        l.lock();
        if (made) {
            links.push_back(std::move(made));
            counts.connections = std::max(counts.connections, (int)links.size());
            klog::debug("install", "range source: connection {} opened", links.size());
            return { links.back().get(), epoch };
        }
        busy--;
        if (is_set(stop)) return {};
        // The server takes no more of them: with those there are.
        allowed = std::max(1, std::min(allowed, (int)links.size()));
        counts.fewest = std::min(counts.fewest, allowed);
        clean = 0;
        grow_later();
        klog::warn("install", "range source: no connection more than {}: {}", links.size(), why);
    }
}

void RangeSource::give_back(RangeLink* link)
{
    link->tap->unwatch();
    {
        const std::lock_guard<std::mutex> g(lock);
        idle.push_back(link);
        busy--;
    }
    moved.notify_all();
}

// A piece came whole: one connection more from time to time, up to what was
// asked for. Counted by its bytes: larger pieces do not make it later.
void RangeSource::passed(size_t bytes)
{
    const std::lock_guard<std::mutex> g(lock);
    const int most = this->connections();
    if (allowed >= most) return;
    clean += std::max(1, (int)(bytes / LEAST_PIECE));
    if (clean < grow_after) return;
    clean = 0;
    allowed++;
    grown = true;
    klog::debug("install", "range source: {} connections allowed again", allowed);
}

// One more is tried less and less often. Under `lock`.
void RangeSource::grow_later()
{
    grow_after = std::min(grow_after * 2, GROW_AFTER_MOST);
    grown = false;
}

// A request failed: half the connections, once for all those a same cut took.
// Those that a cut of the network took come back soon; not those that the
// server turned away (`refused`), nor when it is one more that broke it.
void RangeSource::failed(int seen, bool refused, const std::string& why)
{
    const std::lock_guard<std::mutex> g(lock);
    counts.retries++;
    if (seen != epoch) return;
    epoch++;
    clean = 0;
    if (refused || grown) grow_later();
    allowed = std::max(1, allowed / 2);
    counts.fewest = std::min(counts.fewest, allowed);
    klog::info("install", "range source: {} connection(s) from now on after: {}", allowed, why);
}

void RangeSource::note(uint64_t piece, Moment from, bool held)
{
    const Moment                      now = Clock::now();
    const std::lock_guard<std::mutex> g(lock);
    spans[piece].push_back({from, now, held});
}

// The installer waited from `from` to `to` for the byte at `at`: counted by what its piece was doing then.
// Under `lock`; the pieces before that one are done with.
void RangeSource::waited(uint64_t at, Moment from, Moment to)
{
    double answer = 0, held = 0;
    auto   piece = spans.upper_bound(at);
    if (piece != spans.begin()) {
        --piece;
        for (const Span& s : piece->second) {
            const double both = std::chrono::duration<double>(std::min(s.to, to) - std::max(s.from, from)).count();
            if (both > 0) (s.held ? held : answer) += both;
        }
        spans.erase(spans.begin(), piece);
    }
    const double all = std::chrono::duration<double>(to - from).count();
    if (all > ASLEEP) {
        klog::debug("install", "range source: {:.0f} s without a byte left out, the console slept", all);
        counts.held_seconds += all;
        return;
    }
    counts.held_seconds += held;
    counts.answer_seconds += answer;
    const double network = std::max(0.0, all - held);
    counts.network_seconds += network;
    if (counts.said) counts.said_seconds[(size_t)counts.said->word] += network;
}

// What an answer says of its bytes' pace, nothing too: the time waited from then on goes by it.
void RangeSource::heard(const std::optional<lantern::Pace>& now)
{
    const std::lock_guard<std::mutex> g(lock);
    if (now && (!counts.said || counts.said->word != now->word))
        klog::info("install", "range source: the server says its bytes are {}{}",
                   now->word == lantern::PaceWord::limited ? "limited" : now->word == lantern::PaceWord::busy ? "slowed by others" : "fetched from a slower place",
                   now->ends_in ? ", for " + std::to_string(*now->ends_in) + " s" : "");
    counts.said = now;
    counts.said_at = std::chrono::system_clock::now();
}

bool RangeSource::wait(std::chrono::milliseconds time, const std::atomic<bool>* stop)
{
    const auto                   until = Clock::now() + time;
    std::unique_lock<std::mutex> l(lock);
    while (!is_set(stop) && Clock::now() < until) moved.wait_until(l, std::min(until, Clock::now() + LOOK));
    return !is_set(stop);
}

// One more piece waits for the end of a maintenance, or one less.
void RangeSource::hold(bool on)
{
    const std::lock_guard<std::mutex> order(telling);
    bool told = false;
    {
        const std::lock_guard<std::mutex> g(lock);
        told = on ? holds++ == 0 : --holds == 0;
    }
    if (!told) return;
    klog::info("install", "range source: {}", on ? "the server is in maintenance, waiting for its end" : "the maintenance is over, or no longer waited for");
    if (options.held) options.held(on);
}

const lantern::ChunkIndex* RangeSource::index() const
{
    return options.away ? options.away->file.index() : options.file ? options.file->index() : nullptr;
}

// Whether what is asked next goes to a mirror first.
bool RangeSource::by_mirrors() const
{
    return chunk_size && (options.away || options.file->left() > 0);
}

// Whether a whole chunk is what the index says.
bool RangeSource::right(uint64_t offset, std::span<const uint8_t> chunk)
{
    const Moment from = Clock::now();
    const auto&  listed = this->index()->chunks[(size_t)(offset / chunk_size)];
    const bool   same = listed.length == chunk.size() && lantern::same_digest(lantern::Sha256::of(std::as_bytes(chunk)), listed.sha256);
    const std::lock_guard<std::mutex> g(lock);
    counts.checked += chunk.size();
    counts.check_seconds += seconds_since(from);
    return same;
}

// The chunk number `chunk` into `edge`, unless it is there. Under `edging`.
install::Done RangeSource::bring(uint64_t piece, uint64_t chunk, const std::atomic<bool>* stop)
{
    if (edge_of == chunk) return {};
    edge_of.reset();
    const uint64_t from = chunk * chunk_size;
    edge.resize((size_t)std::min(chunk_size, request.size - from));
    if (const auto got = this->ask(piece, from, edge, [](size_t) { return true; }, stop); !got) return got;
    edge_of = chunk;
    klog::verbose("install", "range source: chunk {} brought whole for a part of it", chunk);
    return {};
}

// `out` from `offset`: as it comes, or by whole chunks once each is checked.
install::Done RangeSource::fill(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told,
                                const std::atomic<bool>* stop)
{
    if (!chunk_size) return this->ask(offset, offset, out, told, stop);
    const uint64_t end = offset + out.size();
    try {
        for (size_t at = 0; at < out.size();) {
            const uint64_t from = offset + at, chunk = from / chunk_size;
            const uint64_t whole = end == request.size ? end : end / chunk_size * chunk_size;   // where the last whole one ends
            if (from % chunk_size == 0 && whole > from) {
                const auto got = this->ask(offset, from, out.subspan(at, (size_t)(whole - from)), [&](size_t n) { return told(at + n); }, stop);
                if (!got) return got;
                at = (size_t)(whole - offset);
                continue;
            }
            {
                const std::lock_guard<std::mutex> g(edging);
                if (is_set(stop)) return install::fail("cancelled");
                if (const auto got = this->bring(offset, chunk, stop); !got) return got;
                const size_t skip = (size_t)(from % chunk_size), n = std::min(edge.size() - skip, out.size() - at);
                std::memcpy(out.data() + at, edge.data() + skip, n);
                at += n;
            }
            if (!told(at)) return install::fail("stopped");
        }
    } catch (const std::bad_alloc&) {
        klog::warn("install", "range source: no memory for a chunk of {} KiB", chunk_size >> 10);
        return install::fail("not enough memory for the download");
    }
    return {};
}

// `out` from `offset`, for the piece at `piece`: tried again from the byte reached while failures pass. With an index
// both ends are borders of chunks, and `told` is of the bytes that are checked.
install::Done RangeSource::ask(uint64_t piece, uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told,
                               const std::atomic<bool>* stop)
{
    const lantern::DownloadTarget target{request.url, request.size, {}};
    size_t                        at = 0;            // the bytes that came
    size_t                        good = 0;          // those checked, with an index
    int                           tries = 0;
    bool                          refused = false;   // by `told`: not a cut, not asked again
    bool                          wrong = false;     // a chunk of the server's
    auto                          pause = options.pause;
    std::chrono::seconds          later{0};          // waited for the server since its last byte
    struct Holding
    {
        RangeSource& source;
        bool         on = false;
        void         set(bool to)
        {
            if (to != on) source.hold(on = to);
        }
        ~Holding() { set(false); }
    } holding{ *this };
    // The server's own bytes, `n` more of them: false to go no further.
    const auto came = [&](size_t n) {
        at += n;
        if (!chunk_size) {
            refused = !told(at);
            return !refused;
        }
        for (size_t length; good < out.size() && at - good >= (length = std::min<size_t>(chunk_size, out.size() - good));) {
            if (!this->right(offset + good, out.subspan(good, length))) {
                wrong = true;
                return false;
            }
            good += length;
            if (!told(good)) {
                refused = true;
                return false;
            }
        }
        return true;
    };
    for (;;) {
        if (back) {
            klog::info("install", "range read stops at {}: the server answers again", offset + at);
            return install::fail(SERVER_BACK);
        }
        const Lease lease = take(offset + at, stop);
        if (!lease.link) return install::fail("cancelled");
        // A mirror has its chunks from their start: what came of one is left.
        const bool mirrors = this->by_mirrors();
        if (mirrors) at = good;
        const size_t from = at;
        {
            const std::lock_guard<std::mutex> g(lock);
            counts.requests++;
            counts.largest = std::max<uint64_t>(counts.largest, out.size() - from);
        }
        const Moment asked = Clock::now();
        bool         answered = false;
        LineWatch*   watch = lease.link->watch.get();
        if (watch) watch->begin();
        lease.link->tap->watch(
            [&](size_t n) {
                if (!answered) {
                    note(piece, asked, false);
                    heard(lease.link->tap->pace());
                    holding.set(false);
                }
                answered = true;
                return mirrors || came(n);
            },
            stop, watch);
        std::optional<lantern::Error> error;
        if (mirrors) {
            ChunkSink  sink(out, good, told, refused);
            const auto first = (size_t)((offset + from) / chunk_size), count = (size_t)((out.size() - from + chunk_size - 1) / chunk_size);
            const auto* ended = watch ? watch->ended() : nullptr;
            const auto got = options.away ? lease.link->client->read_chunks(options.away->file, first, count, sink, ended)
                                          : lease.link->client->read_chunks(*options.file, first, count, sink, ended);
            if (!got) error = got.error();
            if (options.away && !options.away->file.away()) back = true;
            at = good;
            wrong = error && error->category() == lantern::Category::integrity;
        }
        else {
            const auto got = lease.link->client->read_range(
                target, lantern::ByteRange{offset + from, offset + out.size() - 1}, std::as_writable_bytes(out.subspan(from)),
                watch ? watch->ended() : nullptr);
            if (!got) error = got.error();
        }
        const auto said = lease.link->tap->pace();
        const bool queued = watch && watch->in_line();
        give_back(lease.link);
        if (!answered) note(piece, asked, false);
        {
            const std::lock_guard<std::mutex> g(lock);
            counts.bytes += (error || wrong ? at : out.size()) - from;
        }
        if (!error && !wrong) {
            klog::verbose("install", "range read {}..{}{}", offset + from, offset + out.size() - 1, mirrors ? ", mirrors first" : "");
            passed(out.size());
            return {};
        }
        if (is_set(stop)) return install::fail("cancelled");
        if (refused) return install::fail("stopped");
        if (wrong) {
            klog::warn("install", "range read: the chunk at {} is not what its server listed, none of it is given", offset + good);
            return install::fail(install::Source::WRONG_BYTES);
        }
        if (queued) {
            klog::info("install", "range read stops at {}: this console waits for its turn", offset + at);
            return install::fail(IN_LINE);
        }
        const std::string why = reason(*error);
        // A mirror's refusal says nothing of this console's access: the server's alone does
        if (error->status() && options.refused && (!options.away || back)) options.refused(*error);
        if (back) {
            klog::info("install", "range read stops at {}: the server answers again: {}", offset + at, why);
            return install::fail(SERVER_BACK);
        }
        if (at > from) {   // it goes on: counted from here
            tries = 0;
            pause = options.pause;
            later = {};
        }
        if (lantern_kit::maintenance::in_maintenance(*error) && options.stay && options.stay()) {
            holding.set(true);
            const Moment paused = Clock::now();
            const bool   go_on = wait(options.look, stop);
            note(piece, paused, true);
            if (!go_on) return install::fail("cancelled");
            continue;
        }
        // Asked to come back later: not one of the tries, as long as it is not too long in all.
        const std::chrono::seconds asked_for(error->retry_after());
        const bool                 waits = asked_for.count() > 0 && passing(*error);
        const bool                 other = options.away || (options.other && options.other());
        if (!passing(*error) || (waits ? (later += asked_for) > (other ? std::min(LONG_WAIT, options.longest_wait) : options.longest_wait) : ++tries >= (other ? TRIES_ELSEWHERE : TRIES))) {
            if (lantern_kit::maintenance::in_maintenance(*error)) klog::info("install", "range read stops at {}: the server is in maintenance", offset + at);
            else klog::warn("install", "range read failed at {}: {}", offset + at, why);
            return install::fail(options.away ? NOBODY : why);   // what its last mirror said is not the server's word
        }
        klog::debug("install", "range read cut at {} (try {}): {}", offset + at, tries, why);
        failed(lease.epoch, error->status() != 0, why);
        if (options.cut && error->category() == lantern::Category::transport) options.cut();
        if (at == out.size()) return {};   // the cut came after its last byte
        const Moment paused = Clock::now();
        if (waits) {
            heard(said);
            klog::info("install", "range source: the server asks to come back in {} s", asked_for.count());
            if (options.later) options.later(asked_for);
        }
        const bool go_on = wait(std::max<std::chrono::milliseconds>(pause, asked_for), stop);
        note(piece, paused, true);
        if (!go_on) return install::fail("cancelled");
        if (!waits) pause *= 3;
    }
}

install::Done RangeSource::read(uint64_t offset, uint8_t* out, size_t n)
{
    if (offset > request.size || n > request.size - offset) {
        klog::warn("install", "range read past the end: offset {} + {} of {}", offset, n, request.size);
        return install::fail("a read past the end of the package");
    }
    for (size_t done = 0; done < n;) {
        const size_t len = (size_t)std::min<uint64_t>(n - done, options.piece);
        const auto   began = Clock::now();
        const auto   got = fill(offset + done, { out + done, len }, [](size_t) { return true; }, options.stop);
        {
            const std::lock_guard<std::mutex> g(lock);
            waited(offset + done, began, Clock::now());
            spans.clear();
        }
        if (!got) return got;
        done += len;
    }
    return {};
}

install::Done RangeSource::stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink)
{
    if (offset > request.size || length > request.size - offset) {
        klog::warn("install", "range stream past the end: offset {} + {} of {}", offset, length, request.size);
        return install::fail("a read past the end of the package");
    }
    // A content too small for a whole piece on each connection: smaller ones,
    // so that they all have some of it.
    int            connections = this->connections();
    const uint64_t share = (length + (uint64_t)connections - 1) / (uint64_t)connections;
    uint64_t       most = std::min(options.piece, std::max(share, LEAST_PIECE));
    if (chunk_size) {
        // Whole chunks, in the same memory: a mirror's is held once more by the client while it comes, and where a
        // piece cannot be as small as a chunk there are fewer of them.
        const uint64_t room = options.piece * (uint64_t)connections;
        // Away, fewer connections ask for more at once: a mirror counts the requests of a console without its server.
        if (options.away) connections = std::min(connections, AWAY_CONNECTIONS);
        const uint64_t held = this->by_mirrors() ? chunk_size : 0;
        const uint64_t one = options.away ? room / (uint64_t)connections : options.piece;
        const uint64_t fits = one > held ? (one - held) / chunk_size * chunk_size : 0;
        most = std::max(chunk_size, std::min(fits, (std::max(share, LEAST_PIECE) + chunk_size - 1) / chunk_size * chunk_size));
        connections = (int)std::clamp<uint64_t>(room / (most + held), 1, (uint64_t)connections);
    }
    const auto next_size = [&](uint64_t at) {
        const uint64_t wanted = [&]() {
            const std::lock_guard<std::mutex> g(lock);
            return paced_piece(pace.get(), allowed, most);
        }();
        if (!chunk_size) return wanted;
        // Up to a border, the next one at least.
        const uint64_t border = (at + wanted) / chunk_size * chunk_size;
        return (border > at ? border : (at / chunk_size + 1) * chunk_size) - at;
    };
    return this->run(offset, length, connections, most, next_size, sink,
                     [this](uint64_t at, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop) {
                         return fill(at, out, told, stop);
                     }, {});
}

install::Done RangeSource::piece(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop)
{
    const auto                        got = this->fill(offset, out, told, stop);
    const std::lock_guard<std::mutex> g(lock);
    if (!running) spans.erase(offset);   // the one that streams measures the waits
    return got;
}

int RangeSource::connections() const { return options.open ? std::clamp(options.connections, 1, install::MAX_CONNECTIONS) : 1; }

install::LaneSource::Spent RangeSource::spent() const
{
    const std::lock_guard<std::mutex> g(lock);
    return { counts.network_seconds, counts.write_seconds };
}

install::Done RangeSource::stream_by(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink,
                                     const install::RangeFill& by, const install::SplitMore& more)
{
    if (!chunk_size || offset > request.size || length > request.size - offset) {
        klog::warn("install", "range stream not to be shared: offset {} + {} of {}, chunks of {}", offset, length, request.size, chunk_size);
        return install::fail("a read past the end of the package");
    }
    return this->run(offset, length, std::min(this->connections(), more.held), chunk_size, [this](uint64_t at) { return chunk_size - at % chunk_size; }, sink, by, more);
}

install::Done RangeSource::run(uint64_t offset, uint64_t length, int connections, uint64_t most, const std::function<uint64_t(uint64_t)>& next_size,
                               const std::function<bool(const uint8_t*, size_t)>& sink, const install::RangeFill& by, const install::SplitMore& more)
{
    const auto   began = Clock::now();
    const double before = [&]() {
        const std::lock_guard<std::mutex> g(lock);
        running = true;
        return streamed;
    }();
    uint64_t   due = offset;      // the byte the installer waits for
    auto       since = began;     // and since when
    const auto done = install::split_fill(
        offset, length, connections, by,
        [&](const uint8_t* data, size_t n) {
            const auto t = Clock::now();
            const bool wanted = sink(data, n);
            const auto now = Clock::now();
            const std::lock_guard<std::mutex> g(lock);
            waited(due, since, t);
            counts.write_seconds += std::chrono::duration<double>(now - t).count();
            due += n;
            since = now;
            if (pace.went(n, before + seconds_since(began)))
                klog::verbose("install", "range stream: {:.1f} MB/s, pieces of {} KiB over {}", pace.get() / 1e6,
                              paced_piece(pace.get(), allowed, most) >> 10, allowed);
            return wanted;
        },
        options.stop, most, next_size, more);
    const std::lock_guard<std::mutex> g(lock);
    running = false;
    streamed = before + seconds_since(began);
    if (due < offset + length) waited(due, since, Clock::now());   // what never came
    spans.clear();
    return done;
}

RangeStats RangeSource::stats() const
{
    const std::lock_guard<std::mutex> g(lock);
    RangeStats                        out = counts;
    if (chunk_size) out.from_mirrors = options.away ? options.away->file.read().from_mirrors : options.file->read().from_sources;
    return out;
}

}   // namespace lantern_app
