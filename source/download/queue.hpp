// queue — the downloads Pulka installs one after the other, kept in
// sd:/config/boreale/pulka/queue.json (written whole, atomically) so that a
// restart loses none of them: each package's address and where it comes
// from (a library server's id: its credentials and its pin are taken from
// its profile when the install starts, never written here), its state, and
// the install's journal (install::Journal) to take it up again. A job that
// was running when Pulka stopped (a crash, the console turned off)
// comes back paused.
//
// Also what the queue screen shows: the speed over the last seconds and the
// time left; and the placeholders no job's journal keeps (an install cut
// short and given up, another installer's), to be deleted.
//
// Plain C++ for the host tests (tests/download_queue).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "download/time_spent.hpp"
#include "install/installer.hpp"
#include "library/catalog.hpp"

namespace download
{

enum class State : uint8_t { Waiting, Running, Paused, Done, Failed };

// What a server gave of a package, over all the runs.
struct Served
{
    std::string server_id, server;   // its name then
    uint64_t    bytes = 0;
    bool        wrong = false;       // a content of its own did not match its hash
    uint64_t    mirrors = 0;         // of these bytes, those its mirrors gave
};

struct Job
{
    std::string id;          // 16 hex digits, made once
    std::string name;        // shown alone: "Game · Update v65536"
    std::string game;        // its game's name ("" for none known)
    std::string label;       // which package of it: "Base game", "Update v65536", an add-on's name
    uint64_t    game_id = 0; // its base game's title id (0: unknown, a line of its own)
    std::string icon_url;    // the game's icon on its server ("" for none)
    std::string url;         // library::web_address
    std::string server_id;   // the library server's (library/servers), "" for none
    uint64_t    title_id = 0;
    std::optional<uint32_t> version;   // the package's, as the catalogue gives it
    uint64_t    size = 0;    // the package's, as the catalogue gives it (0: unknown)
    std::string sha256;      // the file's as the server serves it, lower-case hex (64 digits)
    std::optional<library::ChunkList> chunks;   // the server's list of the file's chunks, when it has one
    State       state = State::Waiting;
    std::string error;       // Failed: why
    bool        unsigned_content = false;   // Failed: on a content not signed by Nintendo
    bool        compressed_content = false; // ... a content stored compressed: a game rebuilt for the console's own compression
    bool        accept_unsigned = false;    // the user said to install it anyway
    bool        internal = false;           // installs to the console's internal memory, not the SD card (a choice after "not enough space")
    bool        force = false;              // install it though the console lists its package: a repair, some of its files are to be written again
    bool        place = false;              // placed on the SD card for a launcher, never installed (lantern_app/nup_place)
    std::string place_format = "nup";       // ... its format: "nup", or a Switch package where nothing installs
    bool        place_folder = false;       // ... its parts as a folder, for a launcher that reads no `.001`
    bool        place_convert = false;      // ... an `nsz` or `xcz` made over into its `nsp` or `xci` once fetched (lantern_app/convert_place)
    uint64_t    unpacked_size = 0;          // ... what the result takes, as the catalogue says (0: it does not)
    bool        place_split = true;         // ... in parts of 4 GiB - 1 over that size (decided when the job was made, so a resume finds its parts)
    uint64_t    done = 0, total = 0;        // the install's bytes, as last known
    std::optional<install::Journal> journal;
    std::vector<Served> served;   // the order they came
    // The job as queue.json held it (a JSON object): the keys this build
    // does not know are written back with it, a newer build's journal too.
    std::string kept;
    // Not kept in the file: Pulka's own tries since the user's last
    // word, and when it tries again (a steady clock's seconds, 0: it does
    // not).
    int    attempts = 0;
    double retry_at = 0;
    // Nor these: the files of its version it was done with before this one, by their SHA-256; and the last server it
    // went on without, for the screens: its name, that of the one after it, why (a download::Cause's name).
    std::vector<std::string> packages;
    std::string              left, taken, left_why;
    std::string              beside;            // the server that gives a part of it too now, beside its own: its name
    bool                     without = false;   // nor this: its server does not answer, and its mirrors give the rest now
    // Nor this: where its time went since Pulka started, over all its runs, and
    // the console's link meanwhile. Nothing for a `nup`, not measured.
    // Nor this: its server is in maintenance, or has this console wait in its line. A waiting job stays so, and lets the others go.
    bool      held = false;
    TimeSpent spent;
    LinkSeen  link;
    Said      said;   // by its server, last
};

constexpr size_t MAX_JOBS = 256;
// queue.json's format, and a job's journal's: one more when a key changes
// meaning (none counts as 1). A file of a newer schema is read as an empty
// queue and never written over; a job whose journal is of a newer one is
// not taken up (Failed, NEWER_JOURNAL), its journal written back as it is.
constexpr int QUEUE_SCHEMA = 1;
constexpr int JOURNAL_SCHEMA = 1;
extern const char* const NEWER_JOURNAL;

// `previous`: the file's text before, whose other keys are written back.
std::string      queue_to_json(const std::vector<Job>& jobs, const std::string& previous = "");
std::vector<Job> queue_from_json(const std::string& text);
// Whether queue.json's text is of a newer schema than this build's.
bool             queue_newer(const std::string& text);

std::string      queue_file();
std::vector<Job> load_queue();
bool             save_queue(const std::vector<Job>& jobs, std::string* why);

std::string new_job_id();

// The job to start next: the first waiting one, -1 when none. Except that an
// update or an add-on waits for its game when the game is waiting too (it goes
// first): an update is made to be installed over the game it is for. One that
// is held is left out, and what goes over it too. `server_id`: among those of that server only.
long next_job(const std::vector<Job>& jobs, const std::string& server_id = "");
// The jobs not finished: waiting, running or paused.
size_t pending(const std::vector<Job>& jobs);
// `asked` already in the queue and not finished: the same address, or the same
// package from another server (the same file, or the same version of it, placed
// for a launcher or installed alike).
bool queued(const std::vector<Job>& jobs, const Job& asked);

// Fetching ahead (config prefetch): the jobs to fetch while one installs,
// the next `count` waiting ones not held in the queue's order (indexes), the one
// that runs aside.
std::vector<size_t> ahead_jobs(const std::vector<Job>& jobs, const std::string& running_id, int count);
// Room on the SD card to fetch the rest of a package (`left` bytes) of
// `size`: what it takes now, the same again once it is installed, what the
// running install still writes (`reserve`), and 1 GiB to spare.
bool room_ahead(uint64_t free, uint64_t left, uint64_t size, uint64_t reserve);

// The jobs of one game, from whichever servers, in the queue's order.
struct Group
{
    std::string         game;       // the first job's game, else its name
    std::string         icon_url;
    std::vector<size_t> jobs;       // indexes in the queue
};
std::vector<Group> groups(const std::vector<Job>& jobs);

// A package of a group's timeline: its share of the line (by size) and
// how much of it is done (the running one's `done` of `total`, given).
struct Segment
{
    double weight = 0;   // 0..1, the segments' add up to 1
    State  state = State::Waiting;
    double filled = 0;   // 0..1
};
std::vector<Segment> timeline(const Group& g, const std::vector<Job>& jobs, const std::string& running_id = "",
                              uint64_t running_done = 0, uint64_t running_total = 0);

// The group's state, the jobs' put together: running when one runs, else
// failed when one did, else waiting, paused, and done when all are.
State group_state(const Group& g, const std::vector<Job>& jobs);
// The job a group waits for when none of its waiting ones can go: the first held. Nothing for a group in
// another state, or when one of them can.
const Job* held_job(const Group& g, const std::vector<Job>& jobs);

// The placeholders of `present` that no job's journal keeps.
std::vector<install::ContentId> orphans(const std::vector<install::ContentId>& present, const std::vector<Job>& jobs);

// The speed of a download: bytes over the last WINDOW seconds.
class Rate
{
  public:
    static constexpr double WINDOW = 5.0;
    // `bytes`: how many so far, at `seconds` (any clock that only goes on).
    void   add(uint64_t bytes, double seconds);
    void   reset() { samples.clear(); }
    // 0 until two samples a second apart at least.
    double bytes_per_second() const;
    // Seconds left for `left` bytes at that speed; nothing when unknown.
    std::optional<double> eta(uint64_t left) const;

  private:
    std::deque<std::pair<double, uint64_t>> samples;
};

}   // namespace download
