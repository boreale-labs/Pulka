// download/roster.cpp: which server a download goes on from when one fails, what is said when none is left; what each
// one served, put together over the runs.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "download/recovery.hpp"
#include "download/roster.hpp"

using namespace download;

namespace
{
const std::vector<Place> PLACES = {
    { "a", "Club", "https://club.example.org/files/1" },
    { "b", "Home", "https://home.example.org/files/1" },
    { "c", "Den", "https://den.example.org/files/1" },
};
constexpr const char* CUT = "transport: the TLS connection broke, or timed out";

std::string picked(const Roster& r, double now)
{
    const Place* p = r.next(PLACES, now);
    return p ? p->server_id : "";
}

void test_order()
{
    Roster r;
    CHECK(picked(r, 0) == "a");
    r.failed("a", CUT, 0);
    CHECK(picked(r, 1) == "b");
    r.failed("b", "maintenance: a larger disk", 5);
    CHECK(picked(r, 6) == "c");
    r.failed("c", CUT, 10);
    CHECK(picked(r, 11).empty());
    // One that failed may answer again a while later
    CHECK(picked(r, 0 + Roster::AGAIN) == "a");
}

void test_refusals_are_for_good()
{
    for (const char* why : { "problem: HTTP 404", "problem: HTTP 403", "auth: HTTP 401", "the server's certificate is not the one trusted" }) {
        Roster r;
        r.failed("a", why, 0);
        CHECK(picked(r, 10'000) == "b");
    }
    Roster r;
    r.failed("a", "sha-256 differs", 0, true);
    CHECK(picked(r, 10'000) == "b");
}

// What would pass by itself is said first: the queue tries it again.
void test_why()
{
    Roster r;
    CHECK(r.why().empty());
    r.failed("a", "problem: HTTP 404", 0);
    r.failed("b", CUT, 1);
    r.failed("c", "problem: HTTP 403", 2);
    CHECK(r.why() == CUT);
    Roster refused;
    refused.failed("a", "problem: HTTP 404", 0);
    refused.failed("b", "problem: HTTP 403", 1);
    CHECK(refused.why() == "problem: HTTP 404");
    // A maintenance has an end of its own: the job waits for it rather than fail
    Roster held;
    held.failed("a", CUT, 0);
    held.failed("b", "maintenance: a larger disk", 1);
    CHECK(cause_of(held.why()) == Cause::Maintenance);
    // A turn comes by itself too, and is said first
    held.failed("c", "queued: this console waits for its turn", 2);
    CHECK(cause_of(held.why()) == Cause::Queued);
}

void test_served()
{
    std::vector<Served> all = { { "a", "Club", 100, false } };
    add_served(all, { { "b", "Home", 50, false }, { "a", "Club", 10, true } });
    CHECK(all.size() == 2 && all[0].bytes == 110 && all[0].wrong && all[1].bytes == 50 && !all[1].wrong);
    add_served(all, { { "c", "Den", 0, false } });   // it gave nothing
    CHECK(all.size() == 2);
    CHECK(!served_by_one(all, "a"));
    CHECK(served_by_one({ { "a", "Club", 100, false } }, "a") && !served_by_one({ { "a", "Club", 100, false } }, "b"));
    CHECK(!served_by_one({}, "a"));
    // Its mirrors' bytes are not its own
    CHECK(!served_by_one({ { "a", "Club", 100, false, 1 } }, "a"));
    add_served(all, { { "a", "Club", 10, false, 7 }, { "b", "Home", 10, false, 2 } });
    add_served(all, { { "a", "Club", 10, false, 1 } });
    CHECK(all[0].mirrors == 8 && all[1].mirrors == 2);
}

// Kept with the job, like the rest of it.
void test_kept()
{
    Job job;
    job.id = "0123456789abcdef";
    job.url = PLACES[0].url;
    job.served = { { "a", "Club", 100, true }, { "b", "Home", 50, false } };
    const auto back = queue_from_json(queue_to_json({ job }));
    CHECK(back.size() == 1 && back[0].served.size() == 2);
    CHECK(back[0].served[0].server_id == "a" && back[0].served[0].server == "Club" && back[0].served[0].bytes == 100 && back[0].served[0].wrong);
    CHECK(!back[0].served[1].wrong);
    CHECK(!back[0].chunks && back[0].served[0].mirrors == 0);
    job.chunks = library::ChunkList{ "https://a.example.org/chunks/1", 900, std::string(64, 'c') };
    job.served[0].mirrors = 60;
    const auto more = queue_from_json(queue_to_json({ job }));
    CHECK(more[0].chunks == job.chunks && more[0].served[0].mirrors == 60 && more[0].served[1].mirrors == 0);
    job.chunks->url = "ftp://a.example.org/chunks/1";   // edited by hand
    CHECK(!queue_from_json(queue_to_json({ job }))[0].chunks);
    // Gone from the job: gone from what is written too
    Job plain = more[0];
    plain.chunks.reset();
    CHECK(!queue_to_json({ plain }).contains("chunks"));
    Job none = back[0];
    none.served.clear();
    CHECK(!queue_to_json({ none }).contains("served"));
    // What is not one is left out
    CHECK(queue_from_json(R"({"schema":1,"jobs":[{"id":"1","url":"https://a.example.org/1","served":[3,{"bytes":-1},{"server":"a","name":"Club","bytes":7}]}]})")[0].served.size() == 1);
}

// Another package of the same version instead: what is installed stays, the content being written begins again.
void test_other_package()
{
    Job job;
    job.id = "1";
    job.url = PLACES[0].url;
    job.sha256 = std::string(64, 'a');
    job.size = 100;
    job.journal.emplace();
    job.journal->registered.push_back(install::ContentId{});
    job.journal->writing = install::ContentId{};
    job.journal->at.emplace();
    job.chunks = library::ChunkList{ "https://a.example.org/chunks/1", 900, std::string(64, 'c') };
    take_package(job, PLACES[1], std::string(64, 'b'), 90);
    CHECK(!job.chunks);   // the other file's, which has none here
    CHECK(job.server_id == "b" && job.url == PLACES[1].url && job.sha256 == std::string(64, 'b') && job.size == 90);
    CHECK(job.packages == std::vector<std::string>{ std::string(64, 'a') });   // not taken again
    CHECK(job.journal && job.journal->registered.size() == 1 && !job.journal->writing && !job.journal->at);
}

void test_when_other_package()
{
    for (const Cause c : { Cause::Gone, Cause::Auth, Cause::Certificate, Cause::Maintenance, Cause::Corrupt }) CHECK(other_package_now(c, 0));
    for (const Cause c : { Cause::Network, Cause::Server }) CHECK(!other_package_now(c, 0) && other_package_now(c, 1));
    for (const Cause c : { Cause::NoSpace, Cause::Unsigned, Cause::ServerGone, Cause::Other }) CHECK(!other_package_now(c, 3));
}
}   // namespace

int main()
{
    test_order();
    test_refusals_are_for_good();
    test_why();
    test_served();
    test_kept();
    test_other_package();
    test_when_other_package();
    return CHECK_DONE("download roster: the next server, what is said when none is left, who served what, another package passed");
}
