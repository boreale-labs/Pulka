// download_job — what one download does on its worker thread: the package
// read from the SD card (what a fetch ahead left) and from the library
// server where the installer asks, installed to the SD card from the job's
// journal (install::Installer). The queue (action/download_flow) owns the
// state; this tells it how far the install is through `Hooks`, on the UI
// thread, and how it ended through the Outcome.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "action/download_sources.hpp"
#include "download/queue.hpp"
#include "install/installer.hpp"
#include "lantern_app/nup_place.hpp"
#include "lantern_kit/servers.hpp"

namespace download_job
{
// What the UI thread tells the running job.
struct Control
{
    std::atomic<bool> pause{false}, cancel{false};
    std::atomic<bool> stop{false};   // either: the download itself cut at once
    std::atomic<bool> cut{false};    // the pause is the transfer's, not the user's
    std::atomic<bool> leave{false};  // its server in maintenance is not waited for in place: the job stops where it stands
    download_sources::Others others; // the other servers that have its file
};

struct Outcome
{
    bool             ok = false, paused = false, cancelled = false, unsigned_content = false, compressed_content = false;
    bool             undone = false;   // failed in the install: what every run did undone, the journal of no use
    std::string      why;
    uint64_t         total = 0;
    download::TimeSpent spent;   // where this run's time went (run() only)
    download::LinkSeen  link;    // the console's link meanwhile
    bool             ahead = false;   // some of it was fetched ahead: its time says nothing of the network's pace
    std::vector<download::Served> served;   // what each server gave in this run
    download::Said      said;    // what the server said last of its speed
    std::map<uint64_t, bool> programs;   // the program NCAs written, by base game: true for a rebuilt one
};

// Told on the UI thread: how far the install is (about twice a second), and
// the journal to keep once it changed.
struct Hooks
{
    std::function<void(uint64_t done, uint64_t total)> progress;
    // A placed NSZ or XCZ being made into its NSP or XCI, once fetched: the result's bytes.
    std::function<void(uint64_t done, uint64_t total)> converting;
    std::function<void(const install::Journal&)>       journal;
    // With each progress: where the time of this run went so far.
    std::function<void(const download::TimeSpent&, const download::LinkSeen&, const download::Said&)> spent;
    // The server asked to come back in so many seconds: nothing comes until then.
    std::function<void(double seconds)> later;
    // The server is in maintenance: the install waits where it stands (true), until it goes on (false).
    std::function<void(bool)> held;
    // What each server gave so far in this run, with each progress.
    std::function<void(const std::vector<download::Served>&)> served;
    // The job goes on from another server.
    std::function<void(const download_sources::Move&)> moved;
    // The server of that id does not answer and its mirrors give the rest (true), or it answers again (false).
    std::function<void(const std::string& server_id, bool)> away;
    // Another server gives a part of it too, or no more.
    std::function<void(const download_sources::Beside&)> beside;
};

// Whether a fetch into a file that held `before` bytes failed for what this server gave.
bool gave_wrong(const std::string& why, uint64_t before);
// The size of `path`, 0 when it is not there.
uint64_t file_size(const std::string& path);

// The connections a download may open here: the setting's, two at most in
// applet mode (from the Album), where Aurore opens two sessions of the
// console's network service: a third request would hold up every other.
int connections_here();

// The most bytes each of `connections` asks for at once: 8 MiB, less when the
// process has little memory left (lantern_app::piece_for).
uint64_t piece_here(int connections);

// Runs `job` on `server` from `fetched` (the file a fetch ahead left, may be
// missing or short), going on from another of `ctl->others` where it fails
// (action/download_sources); `snapshot` is the queue, for the placeholders no job
// owns. On the worker thread.
Outcome run(const download::Job& job, const lantern_kit::Server& server, const std::vector<download::Job>& snapshot,
            const std::shared_ptr<Control>& ctl, const std::string& fetched, const Hooks& hooks);

// The files a `place` job writes (lantern_app/nup_place): its game's name, id,
// version and size, in parts when the job says so. The same on every run, so a
// resume finds its parts.
std::vector<lantern_app::PlaceFile> place_plan(const download::Job& job);

// What a converted job's result is placed as (its size not known yet): lantern_app/convert_place.
lantern_app::Placement converted_placement(const download::Job& job);

// Places `job`'s `nup` under /Games/ on the SD card from `server`: its parts
// fetched (resumed from what a cut left, from another server when one fails),
// the SHA-256 of the whole checked,
// renamed, an older version of the game removed, placed.json written.
// Progress goes to `hooks.progress`. On the worker thread.
Outcome run_place(const download::Job& job, const lantern_kit::Server& server, const std::shared_ptr<Control>& ctl,
                  const Hooks& hooks);

// The book of what was placed.
std::string placed_book_file();

}   // namespace download_job
