// download_flow — the downloads' queue at work (download/queue): the jobs
// read from queue.json at start-up (one cut short by a restart comes back
// paused, its journal kept), added from the Catalogue and Library tabs,
// installed one after the other on a worker thread (install::Installer to
// the SD card, each from the journal of its earlier runs). A library server's
// credentials and pin are taken from its profile when the job starts, and
// go only to that server's addresses.
//
// A failed job (download/recovery): a transfer cut short pauses the install
// rather than undoing it, and Pulka tries again from there by itself
// (10 s, 30 s, 2 min later); what needs the user is offered (the server's
// other address, its profile, the package found again in its catalogue). A
// job whose server was removed fails before it starts; one whose package
// the console has by now is done.
//
// A server in maintenance (the kit's action/maintenance_flow): its jobs wait,
// they never fail. The one that runs stays where it stands when nothing else
// can go, and goes on at the same byte once it is over; otherwise it stops
// there, its journal kept, and the jobs of the other servers go.
//
// A server with too many downloads at once (the kit's action/line_flow, SPEC.md § 25):
// its jobs wait for this console's turn, they never fail either. The others go
// meanwhile, and the one that runs steps aside when the turn comes, since a turn is
// kept a minute only. A job whose file another server sends now is read from it. The
// place is given back once nothing here needs it; paused, or Pulka closed, it is
// kept as long as the server keeps it.
//
// Several servers: a job whose server fails goes on from another one that has
// its very file, at the byte where it stood (action/download_sources); when none
// has, with another package of the same version, what is installed kept. A
// server that did not answer is left aside a few minutes by the next jobs, one
// whose bytes were wrong for an hour. The job keeps who served what (Job::served).
//
// Fetching ahead (config prefetch): see ahead_of() below.
//
// Before the first job of a run: whether the console patches signature
// checks (util/patches; asked to go on when nothing is found). Before each
// job: the placeholders no job keeps are deleted. While jobs run, the
// console does not go to sleep by itself (the kit's keep_awake::Guard).
//
// Everything here runs on the UI thread; listeners are told of every
// change (a job's state, its progress at most twice a second).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "download/queue.hpp"
#include "download/recovery.hpp"
#include "lantern_kit/servers.hpp"
#include "util/waiting_line.hpp"

namespace download_flow
{

// Reads the queue (at start-up, once the main screen is up).
void init();

const std::vector<download::Job>& jobs();

// The running job's live figures.
struct Live
{
    std::string           id;   // "" when none runs
    uint64_t              done = 0, total = 0;
    double                speed = 0;   // bytes a second
    std::optional<double> eta;         // seconds left
    double                quiet = 0;   // seconds since its last byte
    double                later = 0;   // seconds left of a wait its server asked for: nothing comes until then
    bool                  held = false;      // its server is in maintenance: it goes on by itself when it is over
    bool                  pausing = false;   // asked to pause: it stops once what it waits for comes, or not
    bool                  converting = false;   // fetched: its NSZ or XCZ is being made into an NSP or XCI, `done` of `total`
};
Live live();

// Adds these jobs at the end (a package already waiting or running is not
// added twice), saves, and starts the queue. Returns how many were added.
size_t add(std::vector<download::Job> jobs);

// Whether something of this game is in the queue, not installed yet.
bool holds(uint64_t title_id);

void pause(const std::string& id);
void resume(const std::string& id);      // a paused or failed job: waiting again
void install_internal(const std::string& id);   // failed for lack of room on the SD card: again, to the internal memory
void accept_unsigned(const std::string& id);   // failed on a content not signed by Nintendo: again, taking it
// Removes it, what its runs installed undone (a running one is cancelled).
void cancel(const std::string& id);
void pause_all();
void resume_all();
void clear_finished();
void ask_clear_finished();   // the same, once the user says yes

// A failed job Pulka tries again by itself (a cut, a busy server; at
// most download::RETRIES times): the seconds before it does, -1 when not.
double retry_in(const download::Job& job);
// The server a job waits for because it is in maintenance; nothing for any other job.
std::optional<lantern_kit::Server> held_by(const download::Job& job);
// This console's place in the line of the job's server, for a job that waits for its turn there.
std::optional<waiting_line::Place> place_of(const download::Job& job);
// "Go first" on one: a pass used, once the person said so.
void go_first(const std::string& id);
// "In maintenance, back at about 23:30", "4th in line · about 6 min", for a job held; "" otherwise.
std::string held_text(const download::Job& job);
// An agreement was given or withdrawn: the jobs that waited for it go on.
void terms_changed();
// The same in a word or two: "In maintenance", "In line".
std::string held_word(const download::Job& job);
// "Try again" on one: its server is asked now.
void try_held(const std::string& id);

// What the user can do about a failed job (download/recovery), besides
// removing it; and those that need the flow:
std::vector<download::Remedy> remedies(const download::Job& job);
std::optional<lantern_kit::Server> server_of(const download::Job& job);   // the job's server, as servers.json has it
void use_other_address(const std::string& id);   // the server's other address (LAN ↔ WAN), then waiting again
// Its server's catalogue read again, the package found in it (its title at
// that version): its new address taken, then waiting again.
void find_again(const std::string& id);

// Fetching ahead (config prefetch): while a job installs, the next waiting
// ones (as many as the setting says) are fetched into files of the cache,
// when the SD card has room for them and their install; a job starts from
// its file, the rest from the server. What a job has fetched ahead (bytes,
// of its size), nothing when none; and the setting changed.
std::optional<std::pair<uint64_t, uint64_t>> ahead_of(const std::string& id);
void prefetch_changed();
// What the screens say of the queue changed, not the queue: they say it again.
void said_again();
// The servers, or what is known of what they have, changed: who else has the files is worked out again.
void sources_changed();


// Told of every change, on the UI thread; returns an id for unlisten().
int  listen(std::function<void()> changed);
void unlisten(int id);

// "2 to install · 34 %", "1 paused", "1 failed", "" when nothing is left
// to do.
std::string summary();
// The summary in the header's pill, whichever tab is shown (amber when a
// job failed or waits paused, or the running one stands still); none when
// the queue is empty.
void show_pill();
// An install from an address ended: the pill redrawn, the queue started if it waited for it.
void kick();

}   // namespace download_flow
