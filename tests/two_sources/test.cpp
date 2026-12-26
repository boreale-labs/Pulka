// install/two_sources.cpp over simulated servers, each with its line, its delay and its limit a connection, behind the
// console's own: what two give in order and whole, never asked for more at once than one would be; the second tried once the
// first is known, kept when the whole comes faster, given back when it does not; a slower one that gives less, or nothing;
// late, silent, wrong or gone; the first one gone; one alone when asked. With TWO_SOURCES_TABLE=1, what is gained and
// what is lost at the paces of the study, a table (about a minute).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "install/two_sources.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <thread>
#include <vector>

using namespace install;

namespace
{
using Clock = std::chrono::steady_clock;

// A 64th of the bytes and a 16th of the time: 4 MiB pieces are 64 KiB ones, and 4 MB/s is 1 MB/s here.
constexpr uint64_t PIECE = 64 << 10;
constexpr double   BYTES = 64, TIME = 16;
double here(double real_mbs) { return real_mbs * 1e6 / BYTES * TIME; }

double seconds_since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

// What so many bytes a second go through, shared by those that use it.
struct Line
{
    explicit Line(double r) : rate(r) {}
    std::atomic<double> rate;
    std::mutex          lock;
    Clock::time_point   free = Clock::now();
    Clock::time_point   pass(size_t n)
    {
        const std::lock_guard g(lock);
        free = std::max(free, Clock::now()) + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>((double)n / rate));
        return free;
    }
};

std::vector<uint8_t> s_body;

struct World
{
    explicit World(double console_mbs = 1000, double card_mbs = 1000) : console(here(console_mbs)), card(here(card_mbs)) {}
    Line             console, card;
    std::atomic<int> busy{ 0 }, most{ 0 };   // the requests at once, all servers together
};

struct Server
{
    explicit Server(double mbs, double each_mbs = 0) : line(here(mbs)), each(each_mbs > 0 ? here(each_mbs) : 0) {}
    Line                  line;
    double                each;                          // at most, a connection
    double                delay = 0.03 / TIME;
    std::atomic<uint64_t> wrong{ UINT64_MAX };           // the piece there is not the file's
    std::atomic<int>      lives{ INT32_MAX };            // the requests it answers, then
    std::atomic<bool>     silent{ false };               // ... nothing for a while, or at once a failure
    std::atomic<int>      asked{ 0 };
    std::atomic<uint64_t> bytes{ 0 };
};

class Lane final : public LaneSource
{
  public:
    Lane(World& w, Server& s, int c = 4) : world(w), server(s), most(c) {}
    uint64_t size() const override { return s_body.size(); }
    uint64_t border() const override { return checked ? PIECE : 0; }
    int      connections() const override { return most; }
    uint64_t room() const override { return 2 * PIECE * (uint64_t)most; }
    Spent    spent() const override
    {
        const std::lock_guard g(lock);
        return times;
    }
    Done read(uint64_t offset, uint8_t* out, size_t n) override { return this->piece(offset, { out, n }, [](size_t) { return true; }, nullptr); }
    Done piece(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop) override
    {
        struct Busy
        {
            explicit Busy(World& on) : w(on) { w.most = std::max<int>(w.most, ++w.busy); }
            ~Busy() { w.busy--; }
            World& w;
        } busy(world);
        const auto stopped = [&]() { return stop && *stop; };
        server.asked++;
        if (--server.lives < 0) {
            if (server.silent) std::this_thread::sleep_for(std::chrono::milliseconds(600));
            return fail(stopped() ? "cancelled" : "transport: the connection timed out");
        }
        std::this_thread::sleep_for(std::chrono::duration<double>(server.delay));
        auto mine = Clock::now();
        for (size_t at = 0; at < out.size();) {
            const size_t n = std::min<size_t>(4096, out.size() - at);
            auto         due = std::max(server.line.pass(n), world.console.pass(n));
            if (server.each > 0) due = std::max(due, mine += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>((double)n / server.each)));
            std::this_thread::sleep_until(due);
            if (stopped()) return fail("cancelled");
            std::memcpy(out.data() + at, s_body.data() + offset + at, n);
            at += n;
            server.bytes += n;
        }
        if (offset <= server.wrong && server.wrong < offset + out.size()) return fail(Source::WRONG_BYTES);
        return told(out.size()) ? Done{} : fail("stopped");
    }
    // As it was: pieces of two chunks, four at once
    Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        return this->run(offset, length, sink, 2 * PIECE, [this](uint64_t at, std::span<uint8_t> out, const auto& told, const auto* stop) {
            return this->piece(at, out, told, stop);
        }, {});
    }
    Done stream_by(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink, const RangeFill& fill, const SplitMore& more) override
    {
        return this->run(offset, length, sink, PIECE, fill, more);
    }
    bool checked = true;

  private:
    Done run(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink, uint64_t piece, const RangeFill& fill, const SplitMore& more)
    {
        auto since = Clock::now();
        return split_fill(offset, length, most, fill, [&](const uint8_t* data, size_t n) {
            const auto came = Clock::now();
            std::this_thread::sleep_until(world.card.pass(n));
            const bool goes_on = sink(data, n);
            const std::lock_guard g(lock);
            times.network += std::chrono::duration<double>(came - since).count();
            since = Clock::now();
            times.install += std::chrono::duration<double>(since - came).count();
            return goes_on;
        }, nullptr, piece, [piece](uint64_t at) { return piece - at % piece; }, more);
    }
    World&             world;
    Server&            server;
    const int          most;
    mutable std::mutex lock;
    Spent              times;
};

struct Told
{
    std::string      id, why;
    TwoSources::Said how;
};

// A read of the file by the first server and those that may be beside it.
struct Reading
{
    World&               world;
    std::vector<Server*> others;
    std::vector<Told>    told;
    std::mutex           lock;
    size_t               opened = 0;
    int                  connections = 4;
    TwoSources::Options  options;
    std::map<std::string, uint64_t> given;
    double               took = 0;
    std::string          why;
    std::function<void()> once_kept;   // on the thread that tells it

    Reading(World& w, std::vector<Server*> o) : world(w), others(std::move(o))
    {
        options.may = [this]() { return opened < others.size(); };
        options.open = [this]() -> std::optional<TwoSources::Second> {
            if (opened >= others.size()) return std::nullopt;
            Server& s = *others[opened++];
            return TwoSources::Second{ "other" + std::to_string(opened), std::make_unique<Lane>(world, s, connections) };
        };
        options.told = [this](const std::string& id, TwoSources::Said how, const std::string& because) {
            {
                const std::lock_guard g(lock);
                told.push_back({ id, because, how });
            }
            if (how == TwoSources::Said::Kept && once_kept) once_kept();
        };
        options.least_file = 100'000'000 / (uint64_t)BYTES;
        options.least_left = (64u << 20) / (uint64_t)BYTES;
        options.settle = 8 / TIME;
        options.rest = 60 / TIME;
        options.grace = 0.5 / TIME;
    }
    std::vector<uint8_t> go(Server& first, uint64_t offset = 0, uint64_t length = 0, bool alone = false, bool checked = true)
    {
        auto lane = std::make_unique<Lane>(world, first, connections);
        lane->checked = checked;
        TwoSources           source("first", std::move(lane), options);
        std::vector<uint8_t> got;
        got.reserve(s_body.size());
        source.alone(alone);
        const auto began = Clock::now();
        const Done done = source.stream(offset, length ? length : s_body.size() - offset, [&](const uint8_t* data, size_t n) {
            got.insert(got.end(), data, data + n);
            given[source.giver()] += n;
            return true;
        });
        took = seconds_since(began);
        why = done ? "" : done.error();
        CHECK(world.most <= connections);
        return got;
    }
};

bool right(const std::vector<uint8_t>& got, uint64_t offset = 0)
{
    return offset + got.size() <= s_body.size() && std::equal(got.begin(), got.end(), s_body.begin() + (long)offset);
}

void body(double real_mb)
{
    s_body.resize((size_t)(real_mb * 1e6 / BYTES));
    for (size_t i = 0; i < s_body.size(); i++) s_body[i] = (uint8_t)(i * 31 + (i >> 9));
}

// Two far away, as slow: nearly twice as fast, half from each.
void test_faster()
{
    World   w;
    Server  a(8), b(8);
    Reading r(w, { &b });
    CHECK(right(r.go(a, 100), 100) && r.why.empty());
    CHECK(r.told.size() == 1 && r.told[0].how == TwoSources::Said::Kept && r.told[0].id == "other1");
    CHECK(r.given["first"] + r.given["other1"] == s_body.size() - 100);
    CHECK(r.given["other1"] > s_body.size() / 5);
    CHECK(b.bytes >= r.given["other1"] && b.bytes - r.given["other1"] < s_body.size() / 20);   // but for a piece that was late
}

// The console's own line is the limit, or its card: given back, or not even asked.
void test_no_faster()
{
    World   w(8);
    Server  a(100), b(100);
    Reading r(w, { &b });
    CHECK(right(r.go(a)) && r.told.size() == 1 && r.told[0].how == TwoSources::Said::NoFaster);
    CHECK(r.given["first"] > r.given["other1"]);
    World   card(1000, 8);
    Reading by_card(card, { &b });
    CHECK(right(by_card.go(a)) && by_card.opened == 0 && by_card.told.empty());
}

// Many times slower: hardly asked, its late pieces taken back.
void test_much_slower()
{
    World   w;
    Server  a(12), b(0.6);
    Reading r(w, { &b });
    CHECK(right(r.go(a)) && r.told.size() == 1 && r.told[0].how == TwoSources::Said::NoFaster);
    CHECK(r.given["other1"] <= 3 * PIECE);
}

// It fails, silent or at once, or sends other bytes: nothing of it is lost for the read, and the next one is tried.
void test_second_fails()
{
    for (const int how : { 0, 1, 2 }) {
        World  w;
        Server a(8), b(8), c(8);
        b.silent = how == 1;
        Reading r(w, { &b, &c });
        if (how == 2) b.wrong = s_body.size() * 2 / 3;
        // It fails once it is kept, whenever that is: one that goes before is given back as no faster, which is not what
        // is looked at here, and a count of requests would say which of the two only by how fast the machine runs.
        else r.once_kept = [&b]() { b.lives = 4; };
        // Silent, its pieces are let time out: taken back as late, they would end cancelled and it would only be left in case.
        if (how == 1) r.options.grace = 10;
        // Whoever has the piece that is wrong: the first one is right
        CHECK(right(r.go(a)) && r.why.empty());
        const auto failed = std::ranges::find(r.told, TwoSources::Said::Failed, &Told::how);
        if (how != 2) CHECK(failed != r.told.end() && failed->id == "other1" && failed->why.contains("timed out"));
        else if (failed != r.told.end()) CHECK(failed->why == Source::WRONG_BYTES);
    }
}

// The first one's failure is the read's, at a byte up to which all is right.
void test_first_fails()
{
    World  w;
    Server a(8), b(8);
    a.lives = 30;
    Reading    r(w, { &b });
    const auto got = r.go(a);
    CHECK(right(got) && got.size() < s_body.size() && r.why.contains("timed out"));
}

// Nobody else, no list of chunks, one connection, a small content, one alone wanted: read as it ever was.
void test_as_before()
{
    World   w;
    Server  a(200), b(200);
    Reading nobody(w, {});
    CHECK(right(nobody.go(a)) && a.asked <= (int)(s_body.size() / (2 * PIECE)) + 2);
    World   single;
    Reading unchecked(w, { &b }), alone(w, { &b }), one(single, { &b }), small(w, { &b });
    CHECK(right(unchecked.go(a, 0, 0, false, false)) && right(alone.go(a, 0, 0, true)));
    one.connections = 1;
    CHECK(right(one.go(a)) && right(small.go(a, 5, PIECE), 5));
    CHECK(b.asked == 0 && unchecked.opened + alone.opened + one.opened + small.opened == 0);
}

// A stop in the middle, and a sink that wants no more.
void test_stopped()
{
    World      w;
    Server     a(8), b(8);
    Reading    r(w, { &b });
    TwoSources source("first", std::make_unique<Lane>(w, a), r.options);
    size_t     got = 0;
    const Done done = source.stream(0, s_body.size(), [&](const uint8_t*, size_t n) { return (got += n) < s_body.size() * 3 / 4; });
    CHECK(!done && done.error() == "stopped" && w.busy == 0);
}

// ---- the table

double time_of(double console, double card, double first, double other, double each, double* share)
{
    World   w(console, card);
    Server  a(first, each), b(std::max(other, 0.001), each);
    Reading r(w, other > 0 ? std::vector<Server*>{ &b } : std::vector<Server*>{});
    CHECK(right(r.go(a)));
    if (share) *share = (double)r.given["other1"] / (double)s_body.size();
    return r.took * TIME;
}

void table()
{
    struct Row
    {
        const char* what;
        double      console, card, first, other, each;
    };
    const Row rows[] = {
        { "Wi-Fi 10, two at home 110", 10, 40, 110, 110, 0 },
        { "Wi-Fi 10, two far 11.7", 10, 40, 11.7, 11.7, 0 },
        { "Wi-Fi 10, two far 5.9", 10, 40, 5.9, 5.9, 0 },
        { "Wi-Fi 10, two far 2.4", 10, 40, 2.4, 2.4, 0 },
        { "wired 40, two far 11.7", 40, 60, 11.7, 11.7, 0 },
        { "wired 40, 11.7 and 5.9", 40, 60, 11.7, 5.9, 0 },
        { "wired 40, 5.9 and 11.7", 40, 60, 5.9, 11.7, 0 },
        { "wired 40, 11.7 and 3.9", 40, 60, 11.7, 3.9, 0 },
        { "wired 40, 11.7 and 2.4", 40, 60, 11.7, 2.4, 0 },
        { "wired 40, 2.4 and 11.7", 40, 60, 2.4, 11.7, 0 },
        { "wired 40, 11.7 and 0.6", 40, 60, 11.7, 0.6, 0 },
        { "wired 40, 1.5 a connection", 40, 60, 30, 30, 1.5 },
        { "card 15, two far 30", 40, 15, 30, 30, 0 },
    };
    body(1000);
    std::vector<std::string> lines(std::size(rows));
    std::vector<std::thread> running;
    for (size_t i = 0; i < lines.size(); i++)
        running.emplace_back([&rows, &lines, i]() {
            const Row&   row = rows[i];
            double       share = 0, one = 0;
            std::thread  beside([&]() { one = time_of(row.console, row.card, row.first, 0, row.each, nullptr); });
            const double two = time_of(row.console, row.card, row.first, row.other, row.each, &share);
            beside.join();
            lines[i] = std::format("{:<30} {:>9.1f} {:>9.1f} {:>6.2f}x {:>6.0f}%", row.what, one, two, one / two, share * 100);
        });
    for (std::thread& t : running) t.join();
    std::printf("%-30s %9s %9s %7s %7s\n", "1 GB, paces in MB/s", "one, s", "two, s", "gain", "second");
    for (const std::string& line : lines) std::printf("%s\n", line.c_str());
}
}   // namespace

int main()
{
    if (std::getenv("TWO_SOURCES_TABLE")) {
        table();
        return CHECK_DONE("two sources: the table");
    }
    body(400);
    std::vector<std::thread> running;   // they mostly wait
    for (void (*test)() : { test_faster, test_no_faster, test_much_slower, test_second_fails, test_first_fails, test_as_before, test_stopped })
        running.emplace_back(test);
    for (std::thread& t : running) t.join();
    return CHECK_DONE("two sources: a file from two servers at once, tried, kept or given back, whatever becomes of either, passed");
}
