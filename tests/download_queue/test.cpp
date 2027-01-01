// download/queue.cpp: the queue's file written and read back (every field,
// a journal and its checkpoint), a running job back as paused, what a
// hand-edited file cannot hold dropped, its schema and a newer journal's;
// the next job, what is pending, a package queued twice; the placeholders
// no job keeps; the speed and the time left.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "download/line_pass.hpp"
#include "download/queue.hpp"
#include "fs.hpp"
#include "temp_dir.hpp"

using namespace download;

namespace
{
install::ContentId cid(uint8_t b)
{
    install::ContentId id{};
    id.fill(b);
    return id;
}

Job job(const char* id, State state, const char* url = "https://shelf.example/files/a.nsp")
{
    Job j;
    j.id = id;
    j.name = std::string("Game ") + id;
    j.url = url;
    j.state = state;
    return j;
}

void test_file()
{
    TempDir tmp("download_queue", TempDir::Enter);
    Job     a = job("00000000000000a1", State::Running);
    a.server_id = "0123456789abcdef";
    a.title_id = 0x0100000000010000ull;
    a.version = 131072;
    a.size = 123456789;
    a.done = 1000;
    a.total = 5000;
    a.game = "Aster";
    a.label = "Update v65536";
    a.game_id = 0x0100000000010000ull;
    a.icon_url = "https://shelf.example/icon/1.jpg";
    install::Journal jn;
    jn.registered = {cid(1), cid(2)};
    jn.writing = cid(3);
    install::ContentStream::Checkpoint at;
    at.offset = 0x8000;
    at.nca_size = 0x10000;
    for (size_t i = 0; i < at.sha.size(); i++) at.sha[i] = (uint8_t)i;
    jn.at = at;
    a.journal = jn;
    Job b = job("00000000000000b2", State::Failed, "https://shelf.example/files/b.nsz");
    b.error = "not signed by Nintendo";
    b.unsigned_content = true;
    b.compressed_content = true;
    b.accept_unsigned = true;
    b.force = true;
    b.internal = true;
    b.place = true;
    b.place_split = false;
    b.place_folder = true;
    b.place_format = "nsz";
    b.place_convert = true;
    b.unpacked_size = 7000;
    std::string why;
    CHECK(save_queue({a, b}, &why));
    const std::vector<Job> back = load_queue();
    if (!CHECK(back.size() == 2)) return;
    CHECK(back[0].state == State::Paused);   // cut short by a restart
    CHECK(back[0].name == a.name && back[0].url == a.url && back[0].server_id == a.server_id);
    CHECK(back[0].title_id == a.title_id && back[0].version == a.version && !back[1].version && back[0].size == a.size && back[0].done == 1000 && back[0].total == 5000);
    CHECK(back[0].journal && *back[0].journal == jn);
    CHECK(back[0].game == "Aster" && back[0].label == "Update v65536" && back[0].game_id == a.game_id &&
          back[0].icon_url == a.icon_url);
    CHECK(back[1].state == State::Failed && back[1].error == b.error && back[1].unsigned_content && back[1].compressed_content && back[1].accept_unsigned);
    CHECK(back[1].force && !back[0].force);   // a repair stays one across a restart
    CHECK(back[1].internal && !back[0].internal);   // so does a choice of the internal memory
    CHECK(back[1].place && !back[1].place_split);   // a `nup` stays one, with its choice of parts, so a resume finds them
    CHECK(back[1].place_folder && back[1].place_format == "nsz" && !back[0].place_folder && back[0].place_format == "nup");
    CHECK(back[1].place_convert && back[1].unpacked_size == 7000 && !back[0].place_convert);   // converted once fetched
    CHECK(!back[0].place && back[0].place_split);   // an older file without the keys: installed, parts kept on
    CHECK(!back[1].journal);
    // Nothing secret in it: only the server's id.
    CHECK(fs::read(queue_file()).find("password") == std::string::npos);

    // What a file edited by hand cannot hold.
    CHECK(queue_from_json("not json").empty());
    CHECK(queue_from_json(R"({"jobs": [{"id": "1", "url": "ftp://plain/x.nsp"}, {"url": "https://a/x.nsp"},
                             {"id": "2", "url": "https://a/x.nsp", "state": "elsewhere"}]})").size() == 1);
    const auto odd = queue_from_json(R"({"jobs": [{"id": "3", "url": "https://a/x.nsp", "journal":
        {"registered": ["zz", "0101010101010101010101010101010101"], "writing": "03030303030303030303030303030303",
         "offset": 99, "nca_size": 10, "sha": "00"}}]})");
    if (CHECK(odd.size() == 1 && odd[0].journal)) {
        CHECK(odd[0].journal->registered.empty());   // neither is a content id
        CHECK(odd[0].journal->writing == cid(3) && !odd[0].journal->at);   // a checkpoint that does not read
        CHECK(odd[0].state == State::Waiting);
    }
}

// The schema: none counts as 1; a newer file is read as an empty queue and
// never written over; a job whose journal is newer is not taken up, its
// journal kept; keys this build does not know written back.
void test_schema()
{
    TempDir tmp("download_queue_schema", TempDir::Enter);
    const std::string old = R"({"jobs": [{"id": "c3", "url": "https://shelf.example/files/c.nsp", "state": "waiting"}]})";
    CHECK(queue_from_json(old).size() == 1);

    fs::write(queue_file(), R"({"schema": 1, "lane": "fast", "jobs": [
        {"id": "d4", "url": "https://shelf.example/files/d.nsp", "state": "paused", "mirror": "https://m.example/d.nsp",
         "journal": {"registered": [], "writing": "03030303030303030303030303030303", "chunk": 7}},
        {"id": "e5", "url": "https://shelf.example/files/e.nsp", "state": "paused",
         "journal": {"schema": 2, "parts": ["03030303030303030303030303030303"]}}]})");
    std::vector<Job> jobs = load_queue();
    if (!CHECK(jobs.size() == 2)) return;
    CHECK(jobs[0].state == State::Paused && jobs[0].journal && jobs[0].journal->writing == cid(3));
    CHECK(jobs[1].state == State::Failed && jobs[1].error == NEWER_JOURNAL && !jobs[1].journal);
    // The first job done, its journal gone; the rest written back.
    jobs[0].state = State::Done;
    jobs[0].journal.reset();
    std::string why;
    CHECK(save_queue(jobs, &why));
    const std::string text = fs::read(queue_file());
    CHECK(text.find("\"lane\": \"fast\"") != std::string::npos && text.find("m.example/d.nsp") != std::string::npos);
    CHECK(text.find("\"chunk\"") == std::string::npos);   // its journal, finished
    CHECK(text.find("\"parts\"") != std::string::npos && text.find("\"schema\": 2") != std::string::npos);
    // A journal of its own replaces the newer one; a journal's unknown key
    // stays while it is written again.
    jobs = load_queue();
    if (!CHECK(jobs.size() == 2)) return;
    install::Journal jn;
    jn.writing = cid(4);
    jobs[1].journal = jn;
    CHECK(queue_to_json(jobs).find("\"parts\"") == std::string::npos);
    const auto again = queue_from_json(R"({"jobs": [{"id": "f6", "url": "https://shelf.example/files/f.nsp",
        "journal": {"schema": 1, "writing": "03030303030303030303030303030303", "chunk": 7}}]})");
    if (CHECK(again.size() == 1 && again[0].journal)) CHECK(queue_to_json(again).find("\"chunk\": 7") != std::string::npos);

    // A newer file: nothing read, the save refused, the file as it was.
    const std::string newer = R"({"schema": 2, "jobs": [{"id": "g7", "url": "https://shelf.example/files/g.nsp"}]})";
    fs::write(queue_file(), newer);
    CHECK(queue_newer(newer) && !queue_newer(old));
    CHECK(load_queue().empty());
    CHECK(!save_queue({job("00000000000000h8", State::Waiting)}, &why) && !why.empty());
    CHECK(fs::read(queue_file()) == newer);
}

Job titled(const char* id, uint64_t title_id, State state = State::Waiting)
{
    Job j = job(id, state);
    j.title_id = title_id;
    return j;
}

// An update or an add-on goes after its game when the game waits too, whatever order they were added in.
void test_game_first()
{
    const uint64_t game = 0x0100000000010000ull, update = game | 0x800, dlc = game + 0x1000 + 1, other = 0x0100000000020000ull;
    // The update and the add-on came first: the game goes, then the update, then the add-on.
    std::vector<Job> jobs = {titled("u", update), titled("d", dlc), titled("g", game)};
    CHECK(next_job(jobs) == 2);
    jobs[2].state = State::Done;
    CHECK(next_job(jobs) == 0);
    jobs[0].state = State::Done;
    CHECK(next_job(jobs) == 1);
    jobs[1].state = State::Done;
    CHECK(next_job(jobs) == -1);

    // A game that is not waiting does not hold its update back: done, paused, failed or running.
    for (State s : {State::Done, State::Paused, State::Failed, State::Running}) {
        jobs = {titled("u", update), titled("g", game, s)};
        CHECK(next_job(jobs) == 0);
    }
    jobs = {titled("u", update), titled("o", other)};
    CHECK(next_job(jobs) == 0);   // another game's job is not its game

    // Another game's update stays where it is, and a job of unknown title is a line of its own.
    jobs = {titled("u", update), titled("x", other | 0x800), titled("g", game)};
    CHECK(next_job(jobs) == 2);
    jobs = {titled("n", 0), titled("g", game)};
    CHECK(next_job(jobs) == 0);
    jobs = {titled("g", game), titled("u", update)};
    CHECK(next_job(jobs) == 0);   // in order already
}

// What can go now that its turn came at one server, whatever waits elsewhere.
void test_of_a_server()
{
    std::vector<Job> jobs = { job("1", State::Waiting, "https://a/1.nsp"), job("2", State::Waiting, "https://b/2.nsp"), job("3", State::Waiting, "https://b/3.nsp") };
    jobs[0].server_id = "a";
    jobs[1].server_id = jobs[2].server_id = "b";
    CHECK(next_job(jobs) == 0 && next_job(jobs, "b") == 1 && next_job(jobs, "c") == -1);
    jobs[1].held = true;
    CHECK(next_job(jobs, "b") == 2);
}

void test_queue()
{
    std::vector<Job> jobs = {job("1", State::Done, "https://a/1.nsp"), job("2", State::Paused, "https://a/2.nsp"),
                             job("3", State::Waiting, "https://a/3.nsp"), job("4", State::Waiting, "https://a/4.nsp"),
                             job("5", State::Failed, "https://a/5.nsp")};
    CHECK(next_job(jobs) == 2);
    CHECK(pending(jobs) == 3);
    const auto at = [](const char* url) { return job("", State::Waiting, url); };
    CHECK(queued(jobs, at("https://a/2.nsp")) && queued(jobs, at("https://a/3.nsp")));
    CHECK(!queued(jobs, at("https://a/1.nsp")) && !queued(jobs, at("https://a/5.nsp")) && !queued(jobs, at("https://a/9.nsp")));
    // The same package from another server: by its version, or by what the file holds.
    jobs[2].title_id = 0x0100000000010800;
    jobs[2].version = 65536;
    jobs[3].sha256 = std::string(64, 'a');
    jobs[3].size = 7;
    Job other = at("https://b/3.nsz");
    CHECK(!queued(jobs, other));
    other.title_id = 0x0100000000010800;
    CHECK(!queued(jobs, other));   // which version is not said
    other.version = 131072;
    CHECK(!queued(jobs, other));
    other.version = 65536;
    CHECK(queued(jobs, other));
    other.place = true;            // for a launcher: not what is being installed
    CHECK(!queued(jobs, other));
    Job file = at("https://b/4.nsp");
    file.sha256 = std::string(64, 'a');
    CHECK(!queued(jobs, file));
    file.size = 7;
    CHECK(queued(jobs, file));
    jobs[2].state = jobs[3].state = State::Done;
    CHECK(next_job(jobs) == -1);
    CHECK(new_job_id().size() == 16 && new_job_id() != new_job_id());

    // The placeholders of jobs not done are kept; the others are orphans.
    jobs[1].journal = install::Journal{};
    jobs[1].journal->writing = cid(7);
    jobs[0].journal = install::Journal{};
    jobs[0].journal->writing = cid(8);   // done: its placeholder is no longer of use
    const auto lost = orphans({cid(7), cid(8), cid(9)}, jobs);
    CHECK(lost == std::vector<install::ContentId>({cid(8), cid(9)}));

    // A stop between create_placeholder and the first point of resume leaves
    // a placeholder no journal names yet: it is found, and the restarted
    // install deletes it before making its own.
    std::vector<Job> early = {job("e", State::Running, "https://a/e.nsp")};
    CHECK(!early[0].journal);
    CHECK(orphans({cid(5)}, early) == std::vector<install::ContentId>({cid(5)}));
}

void test_groups()
{
    auto of = [](const char* id, uint64_t game, const char* server, uint64_t size, State st) {
        Job j = job(id, st, (std::string("https://a/") + id).c_str());
        j.game_id = game;
        j.game = game ? "Game " + std::to_string(game) : "";
        j.server_id = server;
        j.size = size;
        return j;
    };
    std::vector<Job> jobs = {of("1", 1, "s", 300, State::Done),    of("2", 2, "s", 100, State::Waiting),
                             of("3", 1, "s", 100, State::Running), of("4", 0, "s", 50, State::Waiting),
                             of("5", 0, "s", 0, State::Paused),    of("6", 1, "t", 100, State::Failed),
                             of("7", 1, "s", 0, State::Waiting)};
    jobs[0].icon_url = "";
    jobs[2].icon_url = "https://a/icon.jpg";
    const auto g = groups(jobs);
    // Game 1 of servers s and t (jobs 1, 3, 6, 7), game 2, two of no game.
    if (!CHECK(g.size() == 4)) return;
    CHECK(g[0].jobs == std::vector<size_t>({0, 2, 5, 6}) && g[0].game == "Game 1" && g[0].icon_url == "https://a/icon.jpg");
    CHECK(g[1].jobs == std::vector<size_t>({1}));
    CHECK(g[2].jobs == std::vector<size_t>({3}) && g[2].game == "Game 4");   // no game: the job's name
    CHECK(g[3].jobs == std::vector<size_t>({4}));

    CHECK(group_state(g[0], jobs) == State::Running);
    CHECK(group_state(g[3], jobs) == State::Paused);
    std::vector<Job> done = jobs;
    for (Job& j : done) j.state = State::Done;
    CHECK(group_state(g[0], done) == State::Done);

    // By size: 300, 100 and an unknown one counted as the smallest (100).
    Group three = g[0];
    three.jobs = {0, 2, 6};
    const auto t = timeline(three, jobs, "3", 25, 100);
    if (!CHECK(t.size() == 3)) return;
    CHECK(t[0].weight == 0.6 && t[1].weight == 0.2 && t[2].weight == 0.2);
    CHECK(t[0].state == State::Done && t[0].filled == 1);
    CHECK(t[1].state == State::Running && t[1].filled == 0.25);
    CHECK(t[2].state == State::Waiting && t[2].filled == 0);
    // Nothing known of any size: equal shares.
    const auto alone = timeline(g[3], jobs);
    CHECK(alone.size() == 1 && alone[0].weight == 1);
}

void test_rate()
{
    Rate r;
    CHECK(r.bytes_per_second() == 0 && !r.eta(100));
    r.add(0, 0.0);
    r.add(500, 0.5);
    CHECK(r.bytes_per_second() == 0);   // under a second
    r.add(2000, 2.0);
    CHECK(r.bytes_per_second() == 1000);
    CHECK(r.eta(3000) && *r.eta(3000) == 3.0);
    // Only the last seconds count.
    for (int t = 3; t <= 12; t++) r.add(2000 + (uint64_t)(t - 2) * 4000, t);
    CHECK(r.bytes_per_second() > 3900 && r.bytes_per_second() <= 4000);
    // Another job: its count starts again.
    r.add(10, 13.0);
    CHECK(r.bytes_per_second() == 0);
}
}   // namespace

// A server in maintenance: what is asked of it waits, what is asked of the others goes.
void test_held()
{
    std::vector<Job> q = { job("01", State::Waiting), job("02", State::Waiting), job("03", State::Waiting) };
    CHECK(next_job(q) == 0);
    q[0].held = true;
    CHECK(next_job(q) == 1 && ahead_jobs(q, "02", 2) == std::vector<size_t>{ 2 });
    // An update does not go before the game it is for, held.
    q[0].title_id = 0x0100000000010000ull;
    q[1].title_id = 0x0100000000010800ull;
    CHECK(next_job(q) == 2);
    q[1].held = q[2].held = true;
    CHECK(next_job(q) == -1 && pending(q) == 3);
    const auto all = groups(q);
    REQUIRE(!all.empty());
    const Job* held = held_job(all[0], q);
    CHECK(held && held->id == "01");
    q[2].held = false;
    CHECK(held_job(all[0], q) == held && next_job(q) == 2);
    // Not said in the file: found out again at the next start.
    CHECK(queue_to_json(q).find("held") == std::string::npos);
}

void test_ahead()
{
    std::vector<Job> q = { job("01", State::Done), job("02", State::Running), job("03", State::Waiting),
                           job("04", State::Paused), job("05", State::Waiting), job("06", State::Waiting) };
    CHECK(ahead_jobs(q, "02", 2) == (std::vector<size_t>{ 2, 4 }));
    CHECK(ahead_jobs(q, "02", 1) == std::vector<size_t>{ 2 });
    CHECK(ahead_jobs(q, "02", 0).empty());
    q[2].place = true;   // a `nup` is written where it stays: nothing is fetched ahead of it
    CHECK(ahead_jobs(q, "02", 2) == (std::vector<size_t>{ 4, 5 }));
    q[2].place = false;
    CHECK(ahead_jobs(q, "", 5) == (std::vector<size_t>{ 2, 4, 5 }));
    // The room: the rest, the package again, the reserve and 1 GiB.
    const uint64_t G = 1ull << 30;
    CHECK(room_ahead(10 * G, 2 * G, 3 * G, 1 * G));
    CHECK(!room_ahead(6 * G, 2 * G, 3 * G, 1 * G));
    CHECK(room_ahead(7 * G, 2 * G, 3 * G, 1 * G));
    CHECK(!room_ahead(UINT64_MAX, UINT64_MAX, UINT64_MAX, 0));
}

// What goes on while its server has the console wait (download/line_pass).
void test_line_pass()
{
    const auto held = [](const char* id) {
        Job j = job(id, State::Waiting);
        j.server_id = "0123456789abcdef";
        j.size = 10;
        j.sha256 = std::string(64, 'a');
        j.chunks = library::ChunkList{ "https://shelf.example/chunks", 100, std::string(64, 'b') };
        j.held = true;
        return j;
    };
    std::vector<Job> jobs{ held("00000000000000a1"), held("00000000000000a2"), held("00000000000000a3") };
    jobs[1].chunks.reset();   // nothing to check a mirror's bytes by
    const std::string server = "0123456789abcdef";
    LinePass          pass;
    CHECK(pass.to_ask(jobs, server, 100).size() == 2);
    CHECK(pass.to_ask(jobs, "another", 100).empty());

    pass.none("00000000000000a1", 100);
    CHECK(pass.to_ask(jobs, server, 101) == std::vector<size_t>{ 2 });
    CHECK(pass.to_ask(jobs, server, 100 + LinePass::LOOK_AGAIN).size() == 2);

    pass.let_through("00000000000000a3");
    CHECK(pass.through("00000000000000a3"));
    CHECK(pass.to_ask(jobs, server, 1000).empty());   // one at a time
    CHECK(pass.in_the_way(jobs, "00000000000000a3"));    // a1 waits before it: the turn is a1's
    CHECK(!pass.in_the_way(jobs, "00000000000000a1"));
    jobs[0].state = State::Done;
    jobs[1].state = State::Paused;
    CHECK(!pass.in_the_way(jobs, "00000000000000a3"));
    jobs[0].state = State::Waiting;
    jobs[1].state = State::Waiting;

    pass.turned_away("00000000000000a3", 1000);   // the mirrors did not bring it: left longer
    CHECK(!pass.through("00000000000000a3"));
    CHECK(pass.to_ask(jobs, server, 1000 + LinePass::LOOK_AGAIN) == std::vector<size_t>{ 0 });
    CHECK(pass.to_ask(jobs, server, 1000 + LinePass::TURNED_AWAY).size() == 2);
    pass.turned_away("00000000000000a1", 2000);   // never let through: asked again as any
    CHECK(pass.to_ask(jobs, server, 2000 + LinePass::LOOK_AGAIN).size() == 2);

    // An update waits behind its game while that one is held: not asked about.
    jobs[0].title_id = 0x0100000000010000ull;
    jobs[2].title_id = 0x0100000000010800ull;
    CHECK((pass.to_ask(jobs, server, 1e9) == std::vector<size_t>{ 0 }));
    jobs[0].held = false;
    CHECK((pass.to_ask(jobs, server, 1e9) == std::vector<size_t>{ 2 }));
    jobs[0].held = true;

    pass.let_through("00000000000000a1");
    jobs[0].state = State::Running;
    pass.let_through("00000000000000a3");
    pass.line_over(jobs, server);
    CHECK(pass.through("00000000000000a1"));    // it runs on
    CHECK(!pass.through("00000000000000a3"));
}

int main()
{
    test_line_pass();
    test_ahead();
    test_held();
    test_file();
    test_schema();
    test_queue();
    test_of_a_server();
    test_game_first();
    test_groups();
    test_rate();
    return CHECK_DONE("download queue: its file and journals, a restart, the next job, orphan placeholders, jobs by game and their timeline, the speed, fetching ahead passed");
}
