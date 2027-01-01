// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/critical_section.hpp"
#include "action/download_flow.hpp"
#include "lantern_app/convert_place.hpp"
#include "action/install_flow.hpp"

#include <algorithm>
#include <atomic>
#include <aurore.hpp>
#include <aurore/cadran/ui/cadran_frame.hpp>
#include <chrono>
#include <dirent.h>
#include <map>
#include <set>
#include <memory>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <utility>

#include "action/download_job.hpp"
#include "action/download_sources.hpp"
#include "action/library_flow.hpp"
#include "action/line_flow.hpp"
#include "action/local_saves_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/rebuilt.hpp"
#include "action/safety_logic.hpp"
#include "action/safety_probe.hpp"
#include "action/screen_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "util/keep_awake.hpp"
#include "core/led.h"
#include "ui/haptics.hpp"
#include "core/sim_env.h"
#include "download/line_pass.hpp"
#include "download/recovery.hpp"
#include "kit_text.hpp"
#include "install/console_core.hpp"
#include "install/installer.hpp"
#include "install/prefix_source.hpp"
#include "lantern_app/without_server.hpp"
#include "lantern_app/package.hpp"
#include "lantern_app/range_source.hpp"
#include "library/catalog.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "library/server_reason.hpp"
#include "library/services.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/crypto_backend.hpp"
#include "util/http.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"
#include "util/patches.hpp"
#include "view/line_text.hpp"

using namespace aurore::literals;

namespace download_flow
{
namespace
{
using download_job::Control;
using download_job::Outcome;

// The UI thread's only.
std::vector<download::Job>     s_jobs;
Listeners                      s_listeners;
bool                           s_loaded = false;
bool                           s_patches_checked = false, s_safety_checked = false, s_asking = false;
std::set<uint64_t>             s_cheats_told;   // the games whose cheats were spoken of this run
std::set<uint64_t>             s_saves_kept;    // the games whose saves were backed up before an update this run
std::string                    s_running;   // the running job's id
std::shared_ptr<Control>       s_control;
bool                           s_take_up = false;   // the one stopping to pause goes on after all: "Resume all" came meanwhile
Live                           s_live;
download::Rate                 s_rate;
double                         s_last_byte = 0;   // when the running job's count last went on
double                         s_later = 0;       // until when its server asked to wait, 0 when it did not
bool                           s_ticking = false;
bool                           s_held = false;   // the running job waits, where it stands, for the end of its server's maintenance
// The jobs told of a maintenance that their server's handshake does not show: held until then (now_seconds()).
std::map<std::string, double>  s_held_until;
constexpr double               HELD_AGAIN = 60;
// The servers to do without for now, when another one has the file: until when, and whether their bytes were wrong.
struct Aside
{
    double until = 0;
    bool   wrong = false;
};
std::map<std::string, Aside> s_aside;
constexpr double             ASIDE_DOWN = 300, ASIDE_WRONG = 3600;

// The servers in whose line this console waits, by id: their jobs are held until its turn comes.
struct InLine
{
    double looked = 0;        // when the other servers were last asked whether they send its files now
    bool   looking = false;
    bool   asking = false;    // whether its mirrors give a held file is being asked
};
std::map<std::string, InLine> s_lines;
std::set<std::string>         s_placed;   // those where it may have a place, or a turn, to give back
std::string                   s_turn;     // the one whose turn has come and is not taken yet
constexpr double              LOOK_ELSEWHERE = 120;
download::LinePass            s_pass;     // the jobs its mirrors give while this console waits there
constexpr size_t              ASKED_AT_ONCE = 4;
constexpr uint32_t            AWAKE_MINUTES = 30;   // a longer wait lets the console sleep: its place is then the server's to keep

// A package fetched ahead (config prefetch) into ahead_path(): how much of
// it is there, while a worker fetches more.
struct Ahead
{
    std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
    bool                               running = false;
    bool                               drop = false;   // its job removed: the file goes once the worker ends
    bool                               failed = false; // could not (no room, the server refused): not tried again this run
    uint64_t                           have = 0, total = 0;
    std::shared_ptr<download_sources::Others> others = std::make_shared<download_sources::Others>();
};
std::map<std::string, Ahead> s_ahead;    // by job id
std::string                  s_starting; // a job about to run, waiting for its fetch ahead to stop

std::string ahead_dir()
{
    return paths::cache_dir() + "/prefetch";
}

std::string ahead_path(const std::string& id)
{
    return ahead_dir() + "/" + id + ".part";
}

// The room where the files fetched ahead go: the SD card, the installs'.
uint64_t sd_free()
{
    paths::ensure_dir(ahead_dir());
    struct statvfs fs;
    const bool     ok = statvfs(ahead_dir().c_str(), &fs) == 0;
    const uint64_t free_bytes = ok ? (uint64_t)fs.f_bavail * fs.f_frsize : 0;
    klog::verbose("download", "SD free space: {} byte(s) (statvfs {})", free_bytes, ok ? "ok" : "failed");
    return free_bytes;
}

double now_seconds()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

download::Job* find(const std::string& id)
{
    for (download::Job& j : s_jobs)
        if (j.id == id) return &j;
    return nullptr;
}

void tidy_lines();

void changed()
{
    if (!s_placed.empty()) tidy_lines();
    show_pill();
    s_listeners.notify();
}

void save()
{
    const std::vector<download::Job> copy = s_jobs;
    klog::verbose("download", "queue save asked: {} job(s)", copy.size());
    ui::write_later("queue", [copy]() {
        std::string why;
        if (!download::save_queue(copy, &why)) {
            klog::warn("download", "queue not saved ({} job(s)): {}", copy.size(), why);
            aurore::Logger::warning("downloads: the queue could not be saved: {}", why);
        } else {
            klog::debug("download", "queue saved: {} job(s)", copy.size());
        }
    }, download::queue_file());
}

// The downloads hold the console awake (the kit counts the holds, so the
// "keep the console awake" preference and this do not undo each other).
std::unique_ptr<keep_awake::Guard> s_awake_guard;

void awake(bool on)
{
    klog::debug("download", "awake {} (hold {}, always-awake preference {})", on, s_awake_guard ? "taken" : "free",
                config::get().keep_awake);
    if (on && !s_awake_guard) s_awake_guard = std::make_unique<keep_awake::Guard>("download");
    else if (!on) s_awake_guard.reset();
    screen_flow::active(on);
}

// The job's server, when it is still there.
std::optional<lantern_kit::Server> server_for(const download::Job& job)
{
    if (job.server_id.empty()) {
        klog::verbose("download", "job {}: no server id", job.id);
        return std::nullopt;
    }
    const std::vector<lantern_kit::Server> servers = lantern_kit::load_servers();
    const lantern_kit::Server*             s = lantern_kit::find_server(servers, job.server_id);
    if (!s) klog::warn("download", "job {}: its server is gone ({} server(s) known)", job.id, servers.size());
    return s ? std::optional<lantern_kit::Server>(*s) : std::nullopt;
}

void start_next();
void fetch_ahead();
void ask_mirrors(const std::string& server_id, InLine& line);
void tick();
void drop_ahead(const std::string& id);

bool in_maintenance(const download::Job& job)
{
    const auto server = server_of(job);
    return server && maintenance_flow::closed(*server);
}

// Its server waits for what it requires to be agreed to, or is not called since that was refused.
bool terms_owed(const download::Job& job)
{
    const auto server = server_of(job);
    return server && server_sharing_flow::left_alone(*server);
}

// It waits for this console's turn: said after a maintenance, during which the line stands still.
bool in_line(const download::Job& job)
{
    return job.held && s_lines.contains(job.server_id) && !s_held_until.contains(job.id) && !in_maintenance(job);
}

std::optional<lantern_kit::Server> server_by_id(const std::string& id)
{
    const auto                 servers = lantern_kit::load_servers();
    const lantern_kit::Server* s = lantern_kit::find_server(servers, id);
    return s ? std::optional<lantern_kit::Server>(*s) : std::nullopt;
}

// Its server has this console wait: the place is kept while something else goes on.
void wait_in_line(const std::string& server_id)
{
    const auto server = server_by_id(server_id);
    if (!server) return;
    s_placed.insert(server_id);
    if (s_turn == server_id) s_turn.clear();
    if (s_lines.contains(server_id)) return;
    klog::info("download", "server {}: this console waits for its turn", server_id);
    s_lines[server_id].looked = now_seconds();   // the job asked them itself
    line_flow::keep(*server);
}

// The places nothing here needs any more go back at once; one whose jobs are all paused is left to the server to keep.
void tidy_lines()
{
    for (const std::string& id : std::set<std::string>(s_placed)) {
        bool needed = false, waits = false;
        for (const download::Job& j : s_jobs) {
            if (j.server_id != id) continue;
            waits |= j.state == download::State::Waiting || (j.state == download::State::Running && s_pass.through(j.id));   // its place is still wanted
            needed |= waits || j.state == download::State::Running || j.state == download::State::Paused || j.retry_at > 0;
        }
        if (needed && (waits || !s_lines.contains(id))) continue;
        const auto server = server_by_id(id);
        if (!needed) {
            klog::info("download", "server {}: nothing waits there any more, the place is given back", id);
            s_placed.erase(id);
            if (server) line_flow::leave(*server);
        } else {
            klog::debug("download", "server {}: its jobs are paused, the place is no longer asked about", id);
            if (server) line_flow::let_go(*server);
        }
        s_lines.erase(id);
        if (s_turn == id) s_turn.clear();
    }
}

bool aside(const std::string& server_id)
{
    const auto it = s_aside.find(server_id);
    return it != s_aside.end() && it->second.until > now_seconds();
}

void put_aside(const std::string& server_id, download::Cause cause, bool wrong)
{
    if (!wrong && !download::no_answer(cause)) return;
    Aside& a = s_aside[server_id];
    a.wrong = wrong || (a.wrong && a.until > now_seconds());
    a.until = std::max(a.until, now_seconds() + (wrong ? ASIDE_WRONG : ASIDE_DOWN));
    klog::info("download", "server {} left aside for {:.0f} s{}", server_id, a.until - now_seconds(), a.wrong ? ", its bytes were wrong" : "");
}

// The other servers that have the job's file: those that answer first, none whose bytes were wrong.
std::vector<download::Place> others_of(const download::Job& job)
{
    std::vector<download::Place> places = library_flow::places(job);
    std::erase_if(places, [](const download::Place& p) { return aside(p.server_id) && s_aside[p.server_id].wrong; });
    std::ranges::stable_partition(places, [](const download::Place& p) { return !aside(p.server_id); });
    return places;
}

// The job read from `to` from now on.
void go_to(download::Job& job, const download::Place& to, const std::string& from, download::Cause why)
{
    klog::info("download", "job {}: goes on from {} instead of {} ({})", job.id, to.server_id, job.server_id, download::cause_name(why));
    aurore::Logger::info("downloads: {}: the rest from {}, not {}", job.name, to.server, from);
    job.server_id = to.server_id;
    job.url = to.url;
    job.chunks = to.chunks;
    job.left = from;
    job.taken = to.server;
    job.left_why = download::cause_name(why);
}

std::string name_of_server(const download::Job& job)
{
    const auto server = server_of(job);
    return server ? server->name : "";
}

// Its server left for one that answers and has the very file.
bool go_elsewhere(download::Job& job, download::Cause why)
{
    const auto places = others_of(job);
    if (places.empty() || aside(places.front().server_id)) return false;
    go_to(job, places.front(), name_of_server(job), why);
    return true;
}

// The same version in another file, when no server gives this one.
bool take_other_package(download::Job& job, download::Cause why)
{
    const auto other = library_flow::other_package(job, aside);
    if (!other) return false;
    const std::string from = name_of_server(job);
    go_to(job, other->place, from, why);
    download::take_package(job, other->place, other->sha256, other->size);
    drop_ahead(job.id);
    return true;
}

// The running job, and those fetched ahead, told who else has their files.
void tell_others()
{
    if (const download::Job* running = s_control ? find(s_running) : nullptr) s_control->others.set(others_of(*running));
    for (auto& [id, a] : s_ahead)
        if (const download::Job* job = a.running ? find(id) : nullptr) a.others->set(others_of(*job));
}

// A download went on from another server.
void moved(const std::string& id, const download_sources::Move& m)
{
    const download::Cause cause = m.wrong ? download::Cause::Corrupt : download::cause_of(m.why);
    put_aside(m.from_id, cause, m.wrong);
    if (download::Job* j = find(id)) {
        j->without = false;
        j->beside.clear();
        go_to(*j, m.to, m.from, cause);
    }
    if (cause == download::Cause::Queued) wait_in_line(m.from_id);   // given back below when no other job needs it
    if (id == s_running) {
        s_last_byte = now_seconds();
        s_later = 0;
        s_rate.reset();
    }
    tell_others();
    save();
    changed();
}

// The running download goes on without its server, whose mirrors give the rest, or from it again.
void without(const std::string& id, const std::string& server_id, bool on)
{
    download::Job* j = find(id);
    if (!j || j->server_id != server_id || j->without == on) return;
    j->without = on;
    aurore::Logger::info("downloads: {}: {} {}", j->name, name_of_server(*j), on ? "does not answer, the rest from its mirrors" : "answers again");
    s_last_byte = now_seconds();
    s_later = 0;
    changed();
}

// Another server gives a part of the running download too, or no more.
void beside(const std::string& id, const download_sources::Beside& b)
{
    if (!b.why.empty()) put_aside(b.id, b.wrong ? download::Cause::Corrupt : download::cause_of(b.why), b.wrong);
    if (b.wrong) tell_others();
    download::Job* j = find(id);
    const std::string name = b.on ? b.name : "";
    if (!j || j->beside == name) return;
    j->beside = name;
    aurore::Logger::info("downloads: {}: {} and {}", j->name, name_of_server(*j), b.on ? b.name + " at once" : b.name + " no more");
    changed();
}

// What a job's server waits for: the agreement, or nothing more since it was refused.
std::string terms_text(const lantern_kit::Server& server)
{
    if (lantern_kit::away_for_service(server.uid)) return library_flow::reason_text(library::SERVICE_OFF);
    return library_flow::reason_text(lantern_kit::stays_away(server.uid) ? library::TERMS_REFUSED : library::TERMS_HELD);
}

// Which jobs wait for the end of a maintenance, for an agreement or for their turn, as it is now; of the first, those another server has the file of go on from it.
bool hold()
{
    const double now = now_seconds();
    std::erase_if(s_held_until, [now](const auto& until) { return until.second <= now; });
    bool                  any = false;
    std::set<std::string> told;   // the servers said once, whatever the jobs
    for (download::Job& j : s_jobs) {
        if (j.state != download::State::Waiting) {
            j.held = false;
            continue;
        }
        bool       held = s_held_until.contains(j.id) || in_maintenance(j);
        if (held && (go_elsewhere(j, download::Cause::Maintenance) || take_other_package(j, download::Cause::Maintenance))) {
            s_held_until.erase(j.id);
            held = false;
            any = true;
        }
        bool terms = !held && terms_owed(j);
        if (terms && (go_elsewhere(j, download::Cause::Terms) || take_other_package(j, download::Cause::Terms))) {
            terms = false;
            any = true;
        }
        const bool line = !held && !terms && s_lines.contains(j.server_id) && !s_pass.through(j.id);
        held |= line || terms;
        if (held != j.held)
            klog::info("download", "job {}: {}", j.id,
                       terms ? "held, its server waits for an agreement" : line ? "held, this console waits for its turn there"
                       : held ? "held, its server is in maintenance" : "no longer held");
        // Said, not shown: no screen comes up by itself over what the person does.
        if (held && !j.held && terms)
            if (const auto server = server_of(j); server && told.insert(server->id).second)
                ui::notify(server->name + " · " + terms_text(*server), ui::Toast::Refused);
        any |= held != j.held;
        j.held = held;
    }
    return any;
}

// The running job waits where it stands for its server's maintenance to end, and something else could go meanwhile:
// it stops there, its journal kept.
void leave_held()
{
    if (!s_held || !s_control || s_control->leave) return;
    const download::Job* running = find(s_running);
    if (running && !in_maintenance(*running)) return;   // over: it goes on by itself within the second
    // Another server that has its file is read without stopping it (action/download_sources); another file is not.
    if (!running || (download::next_job(s_jobs) < 0 && !library_flow::other_package(*running, aside))) {
        klog::debug("download", "nothing else can go: the running job waits where it stands");
        return;
    }
    klog::info("download", "job {}: stops where it stands, another download can go", s_running);
    s_control->leave = true;
}

// A server's maintenance began, changed or is over.
void maintenance_changed()
{
    klog::debug("download", "a maintenance changed");
    tell_others();
    if (hold()) save();
    changed();
    start_next();
    fetch_ahead();
}

// The turn that came is taken: by the first job of that server, now, or fetched ahead of the one that runs, which steps
// aside when neither can be. A turn not taken within a minute goes to somebody else.
void take_turn()
{
    if (s_turn.empty()) return;
    const long next = download::next_job(s_jobs, s_turn);
    if (next < 0) {
        klog::debug("download", "the turn at {} is of no use any more", s_turn);
        s_turn.clear();
        return;
    }
    if (s_running.empty()) return start_next();
    const download::Job* running = find(s_running);
    if (!s_control || !running || s_control->stop) return;   // it is stopping: what comes next takes it
    // A conversion works on the card alone: it holds no turn at a server, and starting it over would lose it.
    if (s_live.converting) return;
    if (running->server_id == s_turn && !s_pass.in_the_way(s_jobs, s_running)) {
        s_turn.clear();
        return;
    }
    fetch_ahead();
    for (const auto& [id, a] : s_ahead)
        if (const download::Job* j = a.running ? find(id) : nullptr; j && j->server_id == s_turn) {
            klog::debug("download", "the turn at {} is taken by a fetch ahead", s_turn);
            s_turn.clear();
            return;
        }
    klog::info("download", "job {}: steps aside, the turn at {} has come", s_running, s_turn);
    s_take_up = true;
    s_control->pause = true;
    s_control->stop = true;
}

// The other servers asked now and then whether they send now what waits in the line of `server_id`.
void look_elsewhere(const std::string& server_id, InLine& line, bool priority)
{
    if (line.looking || now_seconds() - line.looked < LOOK_ELSEWHERE) return;
    const bool without = lantern_app::without_wanted(config::get().without_server);
    const auto others  = [priority](const download::Job& j) { return priority ? std::vector<download::Place>{} : others_of(j); };   // a pass is not wasted
    const auto job = std::ranges::find_if(s_jobs, [&](const download::Job& j) {
        return j.server_id == server_id && in_line(j) && (!others(j).empty() || (without && library_flow::without_server(j)));
    });
    line.looked = now_seconds();
    if (job == s_jobs.end()) return;
    line.looking = true;
    klog::debug("download", "job {}: whether its server is still there, and whether another one sends it now", job->id);
    ui::in_background("elsewhere", [id = job->id, server_id, url = job->url, places = others(*job), alone = without && library_flow::without_server(*job)]() {
        std::optional<download::Place> free;
        const auto                     servers = lantern_kit::load_servers();
        const lantern_kit::Server*     own     = lantern_kit::find_server(servers, server_id);
        const bool                     gone    = alone && own && !ui::quitting() && download_sources::gone(*own, url);
        for (const download::Place& p : places) {
            const lantern_kit::Server* s = lantern_kit::find_server(servers, p.server_id);
            lantern_kit::Platform      platform;
            if (gone || !s || ui::quitting() || !lantern_app::sends_now(platform, *s, p.url)) continue;
            free = p;
            break;
        }
        aurore::sync([id, server_id, free, gone]() {
            const auto it = s_lines.find(server_id);
            if (it == s_lines.end()) return;
            it->second.looking = false;
            if (gone) {   // nobody keeps a place there: its mirrors give the file (action/download_sources), and the line is taken again when it is back
                klog::info("download", "server {}: it does not answer any more, nothing to wait for", server_id);
                if (const auto server = server_by_id(server_id)) line_flow::let_go(*server);
                s_lines.erase(it);
                hold();
                save();
                changed();
                start_next();
                return;
            }
            download::Job* j = find(id);
            if (!free || !j || j->server_id != server_id || !in_line(*j)) return;
            it->second.looked = 0;   // the next one of this server too
            go_to(*j, *free, name_of_server(*j), download::Cause::Queued);
            hold();
            save();
            changed();
            start_next();
        });
    });
}

// A held file that a mirror of its server holds is read from there meanwhile, the place kept (download/line_pass).
void ask_mirrors(const std::string& server_id, InLine& line)
{
    if (line.asking) return;
    auto which = s_pass.to_ask(s_jobs, server_id, now_seconds());
    if (which.size() > ASKED_AT_ONCE) which.resize(ASKED_AT_ONCE);
    if (which.empty()) return;
    std::vector<std::pair<std::string, lantern_app::PackageRequest>> asked;
    for (size_t i : which) {
        const download::Job& j = s_jobs[i];
        asked.push_back({ j.id, { .url = j.url, .size = j.size, .sha256 = j.sha256, .peers = {}, .chunks = j.chunks } });
    }
    line.asking = true;
    klog::debug("download", "server {}: asking whether its mirrors have {} waiting file(s)", server_id, asked.size());
    ui::in_background("mirrors", [server_id, asked]() {
        std::string              found;
        std::vector<std::string> none;
        const auto               servers = lantern_kit::load_servers();
        const lantern_kit::Server* server = lantern_kit::find_server(servers, server_id);
        for (const auto& [id, request] : asked) {
            if (!server || ui::quitting()) break;
            lantern_kit::Platform platform;
            if (lantern_app::mirrors_have(platform, *server, request)) {
                found = id;
                break;
            }
            none.push_back(id);
        }
        aurore::sync([server_id, found, none]() {
            const auto it = s_lines.find(server_id);
            if (it == s_lines.end()) return;
            it->second.asking = false;
            for (const std::string& id : none) s_pass.none(id, now_seconds());
            download::Job* j = find(found);
            if (!j || j->server_id != server_id || !in_line(*j)) return;
            klog::info("download", "job {}: its server's mirrors have the file, read while this console waits there", j->id);
            s_pass.let_through(j->id);
            hold();
            save();
            changed();
            start_next();
        });
    });
}

// What a server said of its line, or a place that ended.
void lines_changed()
{
    bool                     over = false;
    std::vector<std::string> ended;
    for (auto it = s_lines.begin(); it != s_lines.end();) {
        const auto server = server_by_id(it->first);
        const auto at = server ? line_flow::place(*server) : std::nullopt;
        if (at && at->stand == waiting_line::Stand::WAITING) {
            look_elsewhere(it->first, it->second, at->priority);
            if (!at->priority) ask_mirrors(it->first, it->second);   // a pass is not wasted
            ++it;
            continue;
        }
        klog::info("download", "server {}: {}", it->first, at && at->stand == waiting_line::Stand::TURN ? "this console's turn has come" : "nothing to wait for there any more");
        if (server) line_flow::let_go(*server);
        s_turn = it->first;
        ended.push_back(it->first);
        it = s_lines.erase(it);
        over = true;
    }
    if (over && hold()) save();
    changed();
    if (over) take_turn();
    for (const std::string& id : ended) s_pass.line_over(s_jobs, id);   // once the turn is taken, which looks at it
    if (s_running.empty()) start_next();
}

// The jobs whose time to be tried again came: waiting again.
void retry_due()
{
    const double now = now_seconds();
    bool         any = false;
    for (download::Job& j : s_jobs)
        if (j.state == download::State::Failed && j.retry_at > 0 && j.retry_at <= now) {
            aurore::Logger::info("downloads: {} tried again ({} of {})", j.name, j.attempts, download::RETRIES);
            klog::info("download", "job {} tried again ({} of {})", j.id, j.attempts, download::RETRIES);
            j.retry_at = 0;
            j.state = download::State::Waiting;
            any = true;
        }
    if (!any) return;
    save();
    changed();
    start_next();
}

// Every second while a job runs or waits to be tried again: the screens
// told (a job standing still, the time before a try), the tries due made.
void tick()
{
    const bool waiting_retry = std::any_of(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) { return j.retry_at > 0; });
    if (s_running.empty() && !waiting_retry) {
        s_ticking = false;
        return;
    }
    s_ticking = true;
    klog::verbose("download", "tick: running {}, waiting for a retry {}", !s_running.empty(), waiting_retry);
    retry_due();
    const bool quiet = !s_running.empty() && !s_held && (now_seconds() - s_last_byte >= download::QUIET_SHOWN || s_later > now_seconds());
    if (quiet || waiting_retry) changed();
    aurore::delay(1000, []() { tick(); });
}

void start_ticking()
{
    if (!s_ticking) tick();
}

// What was fetched ahead of a job, forgotten and its file deleted (the
// worker's end does it when one still runs).
void drop_ahead(const std::string& id)
{
    const auto it = s_ahead.find(id);
    if (it != s_ahead.end() && it->second.running) {
        klog::debug("download", "fetch ahead of {}: dropped when its worker ends", id);
        it->second.drop = true;
        *it->second.stop = true;
        return;
    }
    klog::debug("download", "fetch ahead of {}: dropped now", id);
    s_ahead.erase(id);
    std::remove(ahead_path(id).c_str());
}

// Its server answered that it holds Pulka: left alone until the agreement.
void note_terms(const download::Job& job, const std::string& why)
{
    if (why != library::TERMS_HELD) return;   // refused: the kit keeps that itself
    if (const auto server = server_of(job)) server_sharing_flow::note_held(server->uid, true);
}

// A worker's end, on the UI thread.
void ahead_ended(const std::string& id, uint64_t have, uint64_t total, const std::string& why, const std::vector<download::Served>& served = {})
{
    if (download::Job* j = find(id)) download::add_served(j->served, served);
    Ahead& a = s_ahead[id];
    a.running = false;
    a.have = have;
    if (total) a.total = total;
    klog::debug("download", "fetch ahead of {} ended: {} of {} byte(s), {}", id, have, a.total,
                why.empty() ? "ok" : why);
    if (a.drop || !find(id)) {
        drop_ahead(id);
    } else if (download::cause_of(why) == download::Cause::Maintenance || (!why.empty() && in_maintenance(*find(id)))) {
        klog::info("download", "fetch ahead of {}: stopped at {} byte(s), its server is in maintenance", id, have);
        maintenance_flow::tick();
        hold();
    } else if (download::cause_of(why) == download::Cause::Terms) {
        klog::info("download", "fetch ahead of {}: stopped at {} byte(s), its server waits for an agreement", id, have);
        note_terms(*find(id), why);
        hold();
    } else if (download::cause_of(why) == download::Cause::Queued) {
        klog::info("download", "fetch ahead of {}: stopped at {} byte(s), this console waits for its turn", id, have);
        s_pass.turned_away(id, now_seconds());
        wait_in_line(find(id)->server_id);
        hold();
    } else if (!why.empty() && why != "cancelled") {
        aurore::Logger::warning("downloads: fetching ahead of {} stopped: {}", find(id)->name, why);
        a.failed = true;
    }
    changed();
    if (s_starting == id) {
        s_starting.clear();
        start_next();
    } else {
        fetch_ahead();
    }
}

// While a job runs: the next waiting ones (config prefetch) fetched into
// files of the cache, each by a worker of its own, while the SD card has
// room for them and for their install.
void fetch_ahead()
{
    const int count = config::get().prefetch;
    if (count <= 0 || s_running.empty()) {
        klog::verbose("download", "fetch ahead: nothing to do (prefetch {}, running {})", count, !s_running.empty());
        return;
    }
    const uint64_t reserve = s_live.total > s_live.done ? s_live.total - s_live.done : 0;
    for (size_t i : download::ahead_jobs(s_jobs, s_running, count)) {
        const download::Job& job = s_jobs[i];
        Ahead&               a = s_ahead[job.id];
        if (a.running || a.failed || (a.total && a.have >= a.total)) {
            klog::verbose("download", "fetch ahead of {}: skipped (running {}, failed {}, {} of {} byte(s))", job.id,
                          a.running,
                          a.failed, a.have, a.total);
            continue;
        }
        a.running = true;
        a.stop = std::make_shared<std::atomic<bool>>(false);
        const auto server = server_for(job);
        if (!server || job.size == 0 || job.sha256.empty()) {
            klog::warn("download", "fetch ahead of {}: not possible (server {}, size {}, checksum {})", job.id,
                       server.has_value(),
                       job.size, job.sha256.empty() ? "missing" : "present");
            a.running = false;
            a.failed = true;
            continue;
        }
        const std::string id = job.id, path = ahead_path(job.id);
        const lantern_app::PackageRequest request{ .url = job.url, .size = job.size, .sha256 = job.sha256, .peers = {}, .in_turn = true, .chunks = job.chunks };
        const auto        stop = a.stop;
        const auto        others = a.others;
        others->set(others_of(job));
        aurore::Logger::info("downloads: fetching {} ahead", job.name);
        klog::info("download", "fetching job {} ahead ({} byte(s), reserve {})", job.id, job.size, reserve);
        ui::in_background("fetch ahead", [id, server = *server, request, path, stop, reserve, others]() {
            const uint64_t total = request.size;
            uint64_t       have = download_job::file_size(path);
            klog::debug("download", "fetch ahead of {}: {} of {} byte(s) already on the SD card", id, have, total);
            if (have > total) {   // another package's: started over
                klog::warn("download", "fetch ahead of {}: file larger than the package, started over", id);
                std::remove(path.c_str());
                have = 0;
            }
            if (have < total && !download::room_ahead(sd_free(), total - have, total, reserve)) {
                klog::warn("download", "fetch ahead of {}: no room on the SD card", id);
                aurore::sync([id, have, total]() { ahead_ended(id, have, total, "no room on the SD card"); });
                return;
            }
            std::string                   why;
            std::vector<download::Served> served;
            if (have < total) {
                auto                      last = std::chrono::steady_clock::now();
                download_sources::Chooser chooser({ server.id, server.name, request.url, request.chunks }, others.get());
                lantern_app::SharedIndex  index;
                const auto got = download_sources::fetch_from_any(chooser, [&](const download::Place& place) -> download_sources::Fetched {
                    const auto                 servers = lantern_kit::load_servers();
                    const lantern_kit::Server* from = lantern_kit::find_server(servers, place.server_id);
                    if (!from) return { .why = download::SERVER_GONE };
                    const uint64_t              before = download_job::file_size(path);
                    lantern_kit::Platform       platform;
                    lantern_app::PackageRequest its = request;
                    its.url = place.url;
                    its.chunks = place.chunks;
                    its.index = &index;
                    uint64_t   mirrors = 0;
                    const auto told = [&](uint64_t n) {
                        const auto t = std::chrono::steady_clock::now();
                        if (t - last < std::chrono::milliseconds(500)) return;
                        last = t;
                        klog::verbose("download", "fetch ahead of {}: {} / {} byte(s)", id, n, total);
                        aurore::sync([id, n, total]() {
                            Ahead& now = s_ahead[id];
                            now.have = n;
                            now.total = total;
                            changed();
                        });
                    };
                    const auto permit = download_sources::permit_for(*from, its.sha256, lantern_app::without_wanted(config::get().without_server));
                    const auto part = download_sources::fetch_or_without(*from, permit, [&](const lantern_app::Permit& without) -> download_sources::Fetched {
                        its.without = without;
                        const auto one = lantern_app::fetch_package(platform, *from, its, path, stop.get(), told);
                        mirrors += one.from_mirrors;
                        return { .ok = one.ok, .stopped = one.stopped, .why = one.why };
                    });
                    const uint64_t after = download_job::file_size(path);
                    download::add_served(served, { { from->id, from->name, after > before ? after - before : 0,
                                                     !part.ok && download_job::gave_wrong(part.why, before), std::min(mirrors, after > before ? after - before : 0) } });
                    return part;
                }, [&path]() { std::remove(path.c_str()); }, have > 0,
                   [id](const download_sources::Move& m) { aurore::sync([id, m]() { moved(id, m); }); });
                if (!got.ok) why = got.stopped ? "cancelled" : got.why;
                klog::debug("download", "fetch ahead of {}: transfer {}", id, got.ok ? "ok" : why);
            }
            have = download_job::file_size(path);
            if (have >= total) why.clear();
            aurore::sync([id, have, total, why, served]() { ahead_ended(id, have, total, why, served); });
        });
    }
}

void finished(const std::string& id, const Outcome& o)
{
    klog::debug("download", "job {} finished: ok {}, cancelled {}, paused {}, undone {}", id, o.ok, o.cancelled,
                o.paused, o.undone);
    s_running.clear();
    s_control.reset();
    s_held = false;
    const bool take_up = std::exchange(s_take_up, false);
    s_live = Live{};
    s_rate.reset();
    download::Job* j = find(id);
    if (j) {
        j->without = false;
        j->beside.clear();
    }
    // Its server in maintenance, or no longer answering during one it had announced: it waits, nothing failed.
    const download::Cause cause = o.ok || o.cancelled || o.paused ? download::Cause::Other : download::cause_of(o.why, o.unsigned_content);
    const bool maintained = j && !o.undone && (cause == download::Cause::Maintenance ||
                                               (download::no_answer(cause) && in_maintenance(*j)));
    const bool queued = j && !o.undone && cause == download::Cause::Queued;
    const bool terms  = j && !o.undone && cause == download::Cause::Terms;
    // What no server gives: the same version in another file, what is installed kept.
    const std::string server_id = j ? j->server_id : "";
    if (j && !o.ok && !o.cancelled && !o.paused) put_aside(server_id, cause, false);
    else if (j && o.ok) s_aside.erase(server_id);
    for (const download::Served& s : o.served)
        if (s.wrong) put_aside(s.server_id, download::Cause::Corrupt, true);
    // The install undid what its runs did: nothing left to take up, nor to say of who gave it.
    if (j && o.undone) {
        j->journal.reset();
        j->served.clear();
    }
    const bool other = j && !maintained && !terms && !o.ok && !o.cancelled && !o.paused && download::other_package_now(cause, j->attempts) &&
                       take_other_package(*j, cause);
    // The controller's HOME light: the job's pulse stops; a failure (not a pause or a cancel) blinks until seen.
    led_work_end(o.ok || o.cancelled || o.paused || maintained || queued || terms || other);
    // What was fetched ahead of it: of no use once it is installed or given
    // up (a content that failed may be the file's fault); kept while it may
    // take up again.
    if (o.ok || o.cancelled || o.undone) drop_ahead(id);
    if (j && o.cancelled) {
        klog::info("download", "job {} cancelled and removed", id);
        std::erase_if(s_jobs, [&](const download::Job& x) { return x.id == id; });
    } else if (j && o.ok) {
        if (j->place) aurore::Logger::info("downloads: {} placed in Games", j->name);
        else aurore::Logger::info("downloads: {} installed", j->name);
        klog::info("download", "job {} {}: {} byte(s)", id, j->place ? "placed" : "installed", o.total);
        rebuilt::note(o.programs);
        j->state = download::State::Done;
        j->journal.reset();
        j->done = j->total;
        j->attempts = 0;
        // Once for a game, with its last package: not one message for each of its updates and add-ons
        const bool more = j->game_id && std::ranges::any_of(s_jobs, [j](const download::Job& x) {
            return x.game_id == j->game_id && (x.state == download::State::Waiting || x.retry_at > 0);
        });
        if (!more) {
            ui::notify(aurore::getStr(j->place ? "pulka/downloads/placed_toast" : "pulka/downloads/done_toast", j->game.empty() ? j->name : j->game),
                       ui::Toast::Done);
            ui::haptic(haptics::Event::DONE);
        }
    } else if (j && o.paused) {
        klog::info("download", "job {} paused{}", id, take_up ? ", and taken up again" : "");
        j->state = take_up ? download::State::Waiting : download::State::Paused;
    } else if (maintained) {
        klog::info("download", "job {} waits at {} byte(s): its server is in maintenance", id, j->done);
        aurore::Logger::info("downloads: {} waits, its server is in maintenance", j->name);
        j->state = download::State::Waiting;
        maintenance_flow::tick();   // told to the player now
        if (!in_maintenance(*j)) {
            s_held_until[id] = now_seconds() + HELD_AGAIN;
            aurore::delay((long)(HELD_AGAIN * 1000) + 500, []() { maintenance_changed(); });
        }
    } else if (terms) {
        klog::info("download", "job {} waits at {} byte(s): its server waits for an agreement", id, j->done);
        aurore::Logger::info("downloads: {} waits, its server asks for an agreement", j->name);
        j->state = download::State::Waiting;
        note_terms(*j, o.why);
        hold();
    } else if (queued) {
        klog::info("download", "job {} waits at {} byte(s) for its turn", id, j->done);
        aurore::Logger::info("downloads: {} waits for its turn, its server has too many downloads at once", j->name);
        j->state = download::State::Waiting;
        s_pass.turned_away(id, now_seconds());
        wait_in_line(j->server_id);
        hold();
    } else if (other) {
        klog::info("download", "job {} goes on with another package: {}", id, o.why);
        j->state = download::State::Waiting;
        j->attempts = 0;
    } else if (j) {
        aurore::Logger::warning("downloads: {} failed: {}", j->name, o.why);
        klog::error("download", "job {} failed: {} (unsigned {}, attempt {})", id, o.why, o.unsigned_content,
                    j->attempts);
        j->state = download::State::Failed;
        ui::haptic(haptics::Event::ERROR);
        j->error = o.why;
        j->unsigned_content = o.unsigned_content;
        j->compressed_content = o.compressed_content;
        const auto delay = download::retry_delay(cause, j->attempts);
        if (delay) {
            j->attempts++;
            j->retry_at = now_seconds() + *delay;
            aurore::Logger::info("downloads: {} tried again in {} s", j->name, *delay);
            klog::info("download", "job {} will be tried again in {} s", id, *delay);
        } else {
            klog::warn("download", "job {} given up: no retry", id);
            ui::notify(aurore::getStr("pulka/downloads/failed_toast", j->name), ui::Toast::Refused);
        }
        start_ticking();
    }
    save();
    changed();
    // What the console has: read again for the Library and Catalogue tabs' covers.
    library_flow::reread_installed([]() { changed(); });
    start_next();
}

void run(download::Job& job)
{
    // One left aside for its silence alone is asked all the same when its mirrors may give the file.
    if (aside(job.server_id) && (s_aside[job.server_id].wrong || !library_flow::without_server(job))) (void)go_elsewhere(job, s_aside[job.server_id].wrong ? download::Cause::Corrupt : download::Cause::Network);
    job.state = download::State::Running;
    job.error.clear();
    job.unsigned_content = false;
    job.compressed_content = false;
    s_running = job.id;
    if (s_turn == job.server_id) s_turn.clear();
    led_work_begin();
    s_control = std::make_shared<Control>();
    s_control->others.set(others_of(job));
    s_live = Live{};
    s_live.id = job.id;
    s_live.done = job.done;
    s_live.total = job.total;
    s_rate.reset();
    s_last_byte = now_seconds();
    s_later = 0;
    s_held = false;
    awake(true);
    start_ticking();
    klog::info("download", "job {} starts: {} byte(s), done {}, attempt {}, internal {}", job.id, job.size, job.done,
               job.attempts,
               job.internal);

    const auto server = server_for(job);
    const download::Job              copy = job;
    const std::vector<download::Job> snapshot = s_jobs;
    const auto                       ctl = s_control;
    aurore::Logger::info("downloads: {} started", job.name);
    ui::in_background("download", [copy, server, snapshot, ctl]() {
        Outcome o;
        download_job::Hooks hooks;
        hooks.moved = [id = copy.id](const download_sources::Move& m) {
            if (s_running == id) moved(id, m);
        };
        hooks.away = [id = copy.id](const std::string& server_id, bool on) {
            if (s_running == id) without(id, server_id, on);
        };
        hooks.beside = [id = copy.id](const download_sources::Beside& b) {
            if (s_running == id) beside(id, b);
        };
        if (server && copy.place) {
            // A `nup`: written under /Games/ for a launcher, nothing installed.
            hooks.progress = [id = copy.id](uint64_t done, uint64_t total) {
                if (s_running != id) return;
                if (done > s_live.done) {
                    s_last_byte = now_seconds();
                    s_later = 0;
                }
                s_live.done = done;
                s_live.total = total;
                s_rate.add(done, now_seconds());
                if (download::Job* j = find(id)) {
                    j->done = done;
                    j->total = total;
                }
                changed();
            };
            hooks.converting = [id = copy.id](uint64_t done, uint64_t total) {
                if (s_running != id) return;
                s_last_byte = now_seconds();
                s_later = 0;
                s_live.converting = true;
                s_live.done = done;
                s_live.total = total;
                s_rate.reset();
                changed();
            };
            o = download_job::run_place(copy, *server, ctl, hooks);
        } else if (server) {
            // On the UI thread, from the worker: how far, and what to keep.
            hooks.progress = [id = copy.id](uint64_t done, uint64_t total) {
                if (s_running != id) return;
                klog::verbose("download", "job {}: {} / {} byte(s)", id, done, total);
                if (done > s_live.done) {
                    s_last_byte = now_seconds();
                    s_later = 0;
                }
                s_live.done = done;
                s_live.total = total;
                s_rate.add(done, now_seconds());
                if (download::Job* j = find(id)) {
                    j->done = s_live.done;
                    j->total = s_live.total;
                }
                changed();
            };
            // Added to what its earlier runs measured.
            hooks.spent = [id = copy.id, before = copy.spent, link = copy.link](const download::TimeSpent& spent, const download::LinkSeen& seen,
                                                                                           const download::Said& said) {
                download::Job* j = s_running == id ? find(id) : nullptr;
                if (!j) return;
                (j->spent = before) += spent;
                (j->link = link) += seen;
                j->said = said;
            };
            hooks.served = [id = copy.id, before = copy.served](const std::vector<download::Served>& served) {
                if (download::Job* j = s_running == id ? find(id) : nullptr) download::add_served(j->served = before, served);
            };
            hooks.later = [id = copy.id](double seconds) {
                if (s_running != id) return;
                klog::debug("download", "job {}: its server asks to come back in {:.0f} s", id, seconds);
                s_later = std::max(s_later, now_seconds() + seconds);
                changed();
            };
            hooks.held = [id = copy.id](bool on) {
                if (s_running != id || s_held == on) return;
                klog::info("download", "job {}: {}", id, on ? "waits where it stands, its server is in maintenance" : "goes on, the maintenance is over");
                s_held = on;
                s_last_byte = now_seconds();
                s_later = 0;
                s_rate.reset();
                awake(!on);   // hours, maybe: the console may sleep, and its light rests
                if (on) led_work_end(true);
                else led_work_begin();
                maintenance_flow::tick();
                if (on) leave_held();
                changed();
            };
            hooks.journal = [id = copy.id](const install::Journal& jn) {
                if (download::Job* j = find(id)) {
                    klog::verbose("download", "job {}: journal kept", id);
                    j->journal = jn;
                    save();
                }
            };
            o = download_job::run(copy, *server, snapshot, ctl, ahead_path(copy.id), hooks);
            // Its server may be told how fast it came, all its runs together. Not when some of it was fetched ahead:
            // that part's time was not measured. Nor when another server gave some, or a mirror of its own: what it took says nothing of this one.
            std::vector<download::Served> served = copy.served;
            download::add_served(served, o.served);
            if (o.ok && !o.ahead && download::served_by_one(served, server->id)) {
                download::TimeSpent spent = copy.spent;
                download::LinkSeen  link = copy.link;
                server_sharing_flow::measured(*server, spent += o.spent, link += o.link, copy.internal);
            }
        }
        else {
            klog::warn("download", "job {}: server gone, not run", copy.id);
            o.why = download::SERVER_GONE;
        }
        aurore::sync([id = copy.id, o, before = copy.spent, link = copy.link, served = copy.served]() {
            if (download::Job* j = find(id)) {
                download::add_served(j->served = served, o.served);
                (j->spent = before) += o.spent;
                (j->link = link) += o.link;
                j->said = o.said;
            }
            finished(id, o);
        });
    });
    save();
    changed();
    fetch_ahead();
}

// Its turn would be missed by a console that sleeps.
bool turn_soon()
{
    return std::ranges::any_of(s_lines, [](const auto& line) {
        const auto server = server_by_id(line.first);
        const auto at = server ? line_flow::place(*server) : std::nullopt;
        return at && at->minutes && *at->minutes <= AWAKE_MINUTES;
    });
}

void start_next()
{
    if (hold()) {
        save();
        changed();
    }
    if (s_held) leave_held();
    if (!s_running.empty() || s_asking || install_flow::busy()) {
        klog::verbose("download", "start_next: busy (running {}, asking {}, install from an address {})", !s_running.empty(),
                      s_asking, install_flow::busy());
        return;
    }
    long i = s_turn.empty() ? -1 : download::next_job(s_jobs, s_turn);   // a turn lasts a minute
    if (i < 0) i = download::next_job(s_jobs);
    if (i < 0) {
        klog::debug("download", "start_next: nothing to run, {} job(s) in the queue", s_jobs.size());
        for (auto& [id, line] : s_lines)   // what waits there may be on a mirror: just asked for, or since
            if (const auto server = server_by_id(id))
                if (const auto at = line_flow::place(*server); at && !at->priority) ask_mirrors(id, line);
        awake(turn_soon());
        return;
    }
    const bool placing = s_jobs[(size_t)i].place;   // a `nup` is written to /Games/: the console's patches and its safety are of no concern
    // Once a run: the console patches signature checks, or the user goes on.
    if (!placing && !s_patches_checked) {
        s_patches_checked = true;
        const auto patched = patches::status(ui::patch_report());
        klog::debug("download", "signature patches status {}", (int)patched);
        if (patched == patches::Status::None) {
            klog::warn("download", "no signature patches: asking the user");
            s_asking = true;
            ui::confirm(
                "pulka/downloads/no_patches_body"_i18n, "pulka/downloads/no_patches_go"_i18n,
                []() {
                    klog::info("download", "no signature patches: the user goes on");
                    s_asking = false;
                    start_next();
                },
                []() {
                    klog::info("download", "no signature patches: the user pauses the queue");
                    s_asking = false;
                    pause_all();
                });
            return;
        }
    }
    // Once a run, before the first install: the console is looked at (emuMMC, the names of Nintendo's servers),
    // and the user told when it is at risk. What is not known says nothing.
    if (!placing && !s_safety_checked) {
        s_safety_checked = true;
        s_asking = true;
        ui::in_background("safety", []() {
            const safety_logic::Probe probe = safety_probe::run();
            klog::debug("download", "safety probe: emuMMC {}, Nintendo blocked {}", (int)probe.emummc,
                        (int)probe.nintendo_blocked);
            aurore::sync([probe]() {
                if (!safety_logic::risky(probe)) {
                    klog::debug("download", "safety probe: no risk");
                    s_asking = false;
                    start_next();
                    return;
                }
                klog::warn("download", "safety probe: console at risk, asking the user");
                std::string reasons;
                if (probe.emummc == safety_logic::Answer::No) reasons += "pulka/downloads/risk_sysmmc"_i18n;
                if (probe.nintendo_blocked == safety_logic::Answer::No) {
                    if (!reasons.empty()) reasons += "\n";
                    reasons += "pulka/downloads/risk_online"_i18n;
                }
                ui::confirm(
                    aurore::getStr("pulka/downloads/risk_body", reasons), "pulka/downloads/no_patches_go"_i18n,
                    []() {
                        klog::info("download", "console risk: the user goes on");
                        s_asking = false;
                        start_next();
                    },
                    []() {
                        klog::info("download", "console risk: the user pauses the queue");
                        s_asking = false;
                        pause_all();
                    });
            });
        });
        return;
    }
    download::Job& job = s_jobs[(size_t)i];
    // What can no longer be done as it stands: its server removed, its
    // package on the console by now (another installer, an earlier job).
    if (!job.server_id.empty()) {
        const std::vector<lantern_kit::Server> servers = lantern_kit::load_servers();
        if (!lantern_kit::find_server(servers, job.server_id)) {
            klog::warn("download", "job {}: its server is no longer there", job.id);
            aurore::Logger::warning("downloads: {}: its server is no longer there", job.name);
            job.state = download::State::Failed;
            job.error = download::SERVER_GONE;
            save();
            changed();
            start_next();
            return;
        }
    }
    if (download::installed_already(job, *library_flow::installed())) {
        aurore::Logger::info("downloads: {} is on the console already", job.name);
        klog::info("download", "job {} is on the console already", job.id);
        job.state = download::State::Done;
        job.journal.reset();
        job.done = job.total;
        ui::notify(aurore::getStr("pulka/downloads/already_toast", job.name), ui::Toast::Done);
        save();
        changed();
        start_next();
        return;
    }
    // An update changes the game's version, and the cheats installed for it (Atmosphere keeps them by build id)
    // stop matching: once a run per game, the user is told before the update installs, and can leave it.
    if (!job.place && library::kind_of(job.title_id) == library::Kind::Update) {
        const uint64_t game = library::base_of(job.title_id);
        if (!s_cheats_told.contains(game) && !library::installed_cheats(paths::sd_root(), game).empty()) {
            s_cheats_told.insert(game);
            klog::info("download", "cheats installed for {:016X}: asking before its update", game);
            s_asking = true;
            const std::string id = job.id;
            ui::confirm(
                aurore::getStr("pulka/downloads/cheats_body", job.game.empty() ? job.name : job.game),
                "pulka/downloads/no_patches_go"_i18n,
                []() {
                    klog::info("download", "cheats: the user goes on with the update");
                    s_asking = false;
                    start_next();
                },
                [id]() {
                    klog::info("download", "cheats: the user leaves the update, job {} paused", id);
                    s_asking = false;
                    pause(id);
                    start_next();
                });
            return;
        }
    }
    // An update can go wrong, and a save is not made again: once a run per game, the saves of its users are
    // copied to the SD card before the update installs (the last few of each user are kept). What cannot be
    // copied is no reason to hold the update back. Preferences can turn it off.
    if (!job.place && config::get().saves_before_update && library::kind_of(job.title_id) == library::Kind::Update) {
        const uint64_t game = library::base_of(job.title_id);
        if (!s_saves_kept.contains(game)) {
            s_saves_kept.insert(game);
            klog::info("download", "saves of {:016X} copied before its update", game);
            s_asking = true;
            const std::string name = job.game.empty() ? job.name : job.game;
            const local_saves_flow::About about = local_saves_flow::about(game);
            ui::in_background("saves before update", [game, name, about]() {
                critical_section::Guard critical("saves before update");   // HOME blocked and the exit held back while this writes
                const local_saves_flow::Outcome o = local_saves_flow::back_up_game(game, about);
                aurore::sync([o, name]() {
                    if (o.copies > 0) ui::notify(aurore::getStr("pulka/saves_local/auto_done", name));
                    if (!o.error.empty()) klog::warn("download", "saves before an update: {}", o.error);
                    klog::debug("download", "saves before an update: {} cop(ies) made", o.copies);
                    if (!o.error.empty()) aurore::Logger::warning("saves before an update: {}: {}", name, o.error);
                    s_asking = false;
                    start_next();
                });
            });
            return;
        }
    }
    // Its fetch ahead stopped first: the install reads its file.
    if (const auto a = s_ahead.find(job.id); a != s_ahead.end() && a->second.running) {
        klog::debug("download", "job {}: waiting for its fetch ahead to stop", job.id);
        s_starting = job.id;
        *a->second.stop = true;
        return;
    }
    run(job);
}

// A job that is not running, removed: what its runs registered deleted.
void undo_stopped(const download::Job& job)
{
    if (job.place) {
        // A `nup` given up: the parts it began are of no use.
        klog::info("download", "undoing a placed job: its .part files are deleted");
        lantern_app::drop_parts(download_job::place_plan(job), paths::sd_root());
        if (job.place_convert) lantern_app::drop_converted(download_job::converted_placement(job), paths::sd_root());
        return;
    }
    if (!job.journal) return;
    const install::Journal jn = *job.journal;
    const bool internal = job.internal;
    klog::info("download", "undoing a stopped job: {} content(s) registered, writing {}", jn.registered.size(),
               jn.writing.has_value());
    ui::in_background("download undo", [jn, internal]() {
        critical_section::Guard critical("download undo");   // HOME blocked and the exit held back while this writes
        install::CoreConsole console(internal ? CoreStorage_Nand : CoreStorage_Sd);
        if (!console.ok()) {
            klog::warn("download", "undo: console storage not available: {}", console.error());
            return;
        }
        for (const auto& id : jn.registered) console.delete_content(id);
        if (jn.writing) console.delete_placeholder(*jn.writing);
        klog::debug("download", "undo done");
        aurore::sync([]() { library_flow::reread_installed([]() { changed(); }); });
    });
}
}   // namespace

void init()
{
    if (s_loaded) return;
    s_loaded = true;
    s_jobs = download::load_queue();
    maintenance_flow::listen([]() { maintenance_changed(); });
    line_flow::listen([]() { lines_changed(); });
    klog::debug("download", "init: queue read, {} job(s)", s_jobs.size());
    // The files fetched ahead: those of jobs still there taken up, the
    // others deleted.
    if (DIR* d = ::opendir(ahead_dir().c_str())) {
        while (const dirent* e = ::readdir(d)) {
            const std::string name = e->d_name;
            if (name.size() < 6 || name.compare(name.size() - 5, 5, ".part") != 0) continue;
            const std::string id = name.substr(0, name.size() - 5);
            if (find(id)) {
                s_ahead[id].have = download_job::file_size(ahead_path(id));
                klog::debug("download", "init: fetch ahead of {} taken up, {} byte(s)", id, s_ahead[id].have);
            } else {
                klog::debug("download", "init: stale fetch ahead {} deleted", id);
                std::remove(ahead_path(id).c_str());
            }
        }
        ::closedir(d);
    }
    if (!s_jobs.empty()) klog::info("download", "init: {} in the queue, {} not finished", s_jobs.size(),
                                    download::pending(s_jobs));
    if (!s_jobs.empty()) aurore::Logger::info("downloads: {} in the queue, {} not finished", s_jobs.size(), download::pending(s_jobs));
}

const std::vector<download::Job>& jobs()
{
    return s_jobs;
}

Live live()
{
    Live l = s_live;
    if (l.id.empty()) return l;
    l.held = s_held;
    l.pausing = s_control && s_control->pause && !s_take_up;
    l.speed = s_rate.bytes_per_second();
    l.quiet = s_held ? 0 : now_seconds() - s_last_byte;
    l.later = std::max(0.0, s_later - now_seconds());
    l.eta = l.total > l.done ? s_rate.eta(l.total - l.done) : std::nullopt;
    return l;
}

bool holds(uint64_t title_id)
{
    const uint64_t game = library::base_of(title_id);
    return game && std::ranges::any_of(s_jobs, [game](const download::Job& j) {
        return j.game_id && library::base_of(j.game_id) == game && j.state != download::State::Done;
    });
}

size_t add(std::vector<download::Job> more)
{
    size_t added = 0;
    for (download::Job& j : more) {
        if (s_jobs.size() >= download::MAX_JOBS || download::queued(s_jobs, j)) {
            klog::debug("download", "add: {} refused ({})", j.id.empty() ? "a job" : j.id,
                        s_jobs.size() >= download::MAX_JOBS ? "queue full" : "already queued");
            continue;
        }
        if (j.id.empty()) j.id = download::new_job_id();
        j.state = download::State::Waiting;
        klog::verbose("download", "add: job {} ({} byte(s))", j.id, j.size);
        s_jobs.push_back(std::move(j));
        added++;
    }
    klog::info("download", "add: {} of {} job(s) queued, {} in the queue", added, more.size(), s_jobs.size());
    if (!added) return 0;
    save();
    changed();
    start_next();
    return added;
}

void pause(const std::string& id)
{
    download::Job* j = find(id);
    if (!j) {
        klog::debug("download", "pause: job {} not found", id);
        return;
    }
    klog::info("download", "pause asked: job {} ({})", id, id == s_running ? "running" : "not running");
    if (id == s_running && s_control) {
        s_control->pause = true;
        s_take_up = false;
        s_control->stop = true;
        changed();   // said at once: a server that no longer answers can hold it for a while
    } else if (j->state == download::State::Waiting) {
        j->state = download::State::Paused;
        save();
        changed();
    }
}

void resume(const std::string& id)
{
    download::Job* j = find(id);
    if (!j || (j->state != download::State::Paused && j->state != download::State::Failed)) {
        klog::debug("download", "resume: job {} not paused or failed", id);
        return;
    }
    klog::info("download", "resume: job {}", id);
    j->state = download::State::Waiting;
    j->error.clear();
    j->attempts = 0;
    j->packages.clear();
    j->retry_at = 0;
    save();
    changed();
    start_next();
}

void install_internal(const std::string& id)
{
    if (download::Job* j = find(id)) {
        klog::info("download", "job {}: install on the internal memory", id);
        j->internal = true;
        resume(id);
    }
}

void accept_unsigned(const std::string& id)
{
    if (download::Job* j = find(id)) {
        klog::info("download", "job {}: accepted without a Nintendo signature", id);
        j->accept_unsigned = true;
        resume(id);
    }
}

void cancel(const std::string& id)
{
    klog::info("download", "cancel asked: job {} ({})", id, id == s_running ? "running" : "not running");
    if (id == s_running && s_control) {
        s_control->cancel = true;
        s_control->stop = true;
        return;
    }
    const auto it = std::find_if(s_jobs.begin(), s_jobs.end(), [&](const download::Job& j) { return j.id == id; });
    if (it == s_jobs.end()) {
        klog::debug("download", "cancel: job {} not found", id);
        return;
    }
    if (it->state != download::State::Done) undo_stopped(*it);
    drop_ahead(id);
    s_jobs.erase(it);
    save();
    changed();
}

void pause_all()
{
    klog::info("download", "pause all: {} job(s)", s_jobs.size());
    for (download::Job& j : s_jobs)
        if (j.state == download::State::Waiting || j.retry_at > 0) {
            j.state = download::State::Paused;
            j.retry_at = 0;
        }
    if (!s_running.empty()) pause(s_running);
    for (auto& kv : s_ahead)
        if (kv.second.running) *kv.second.stop = true;
    save();
    changed();
}

void resume_all()
{
    klog::info("download", "resume all: {} job(s)", s_jobs.size());
    for (download::Job& j : s_jobs)
        if (j.state == download::State::Paused) j.state = download::State::Waiting;
    s_take_up = s_control && s_control->pause;
    save();
    changed();
    start_next();
}

void ask_clear_finished()
{
    // ZL filters on other screens: say what goes before doing it.
    ui::confirm("pulka/downloads/clear_body"_i18n, "pulka/downloads/clear"_i18n, []() { clear_finished(); });
}

void clear_finished()
{
    klog::info("download", "clear finished: {} job(s) before", s_jobs.size());
    std::erase_if(s_jobs, [](const download::Job& j) { return j.state == download::State::Done; });
    save();
    changed();
}

double retry_in(const download::Job& job)
{
    return job.retry_at > 0 ? std::max(0.0, job.retry_at - now_seconds()) : -1;
}

std::optional<lantern_kit::Server> held_by(const download::Job& job)
{
    return (job.held && !in_line(job)) || (s_held && job.id == s_running) ? server_of(job) : std::nullopt;
}

std::optional<waiting_line::Place> place_of(const download::Job& job)
{
    const auto server = in_line(job) ? server_of(job) : std::nullopt;
    if (!server) return std::nullopt;
    return line_flow::place(*server).value_or(waiting_line::Place{ .stand = waiting_line::Stand::WAITING });
}

void terms_changed()
{
    klog::debug("download", "an agreement changed");
    if (hold()) save();
    changed();
    start_next();
    fetch_ahead();
}

void go_first(const std::string& id)
{
    const download::Job* j = find(id);
    const auto           server = j && in_line(*j) ? server_of(*j) : std::nullopt;
    if (!server) return;
    klog::info("download", "job {}: the person wants to go first", id);
    line_flow::use_pass(*server);
}

std::string held_word(const download::Job& job)
{
    if (place_of(job)) return kit_text::str("line/in_line");
    const auto server = held_by(job);
    if (!server) return "";
    return server_sharing_flow::left_alone(*server) ? terms_text(*server) : kit_text::str("maintenance/now");
}

std::string held_text(const download::Job& job)
{
    if (const auto place = place_of(job)) return line_text::phrase(*place);
    const auto server = held_by(job);
    if (!server) return "";
    if (server_sharing_flow::left_alone(*server)) return terms_text(*server);
    const std::string said = maintenance_flow::sentence(*server);
    return said.empty() || !maintenance_flow::closed(*server) ? kit_text::str("maintenance/now") : said;
}

void try_held(const std::string& id)
{
    const download::Job* j = find(id);
    const auto           server = j ? held_by(*j) : std::nullopt;
    if (!server) return;
    klog::info("download", "job {}: its server is asked again", id);
    s_held_until.erase(id);
    maintenance_flow::check(*server, [](bool over) {
        klog::debug("download", "the maintenance is {}", over ? "over" : "still on");
        maintenance_changed();
    });
}

std::optional<lantern_kit::Server> server_of(const download::Job& job)
{
    if (job.server_id.empty()) return std::nullopt;
    const std::vector<lantern_kit::Server> servers = lantern_kit::load_servers();
    const lantern_kit::Server*             s = lantern_kit::find_server(servers, job.server_id);
    return s ? std::optional<lantern_kit::Server>(*s) : std::nullopt;
}

namespace
{
// The job's address on its server's other address (LAN ↔ WAN); "" for none.
std::string other_url(const download::Job& job, const lantern_kit::Server& s)
{
    if (s.lan_url.empty() || s.wan_url.empty()) return "";
    if (lantern_kit::same_origin(job.url, s.lan_url)) return download::rebase(job.url, s.lan_url, s.wan_url);
    if (lantern_kit::same_origin(job.url, s.wan_url)) return download::rebase(job.url, s.wan_url, s.lan_url);
    return "";
}
}   // namespace

std::vector<download::Remedy> remedies(const download::Job& job)
{
    download::Situation at;
    at.on_sd = !job.internal;
    if (const auto s = server_of(job)) {
        at.server_known = true;
        at.other_address = !other_url(job, *s).empty();
    }
    return download::remedies(download::cause_of(job.error, job.unsigned_content), at);
}

void use_other_address(const std::string& id)
{
    download::Job* j = find(id);
    if (!j) return;
    const auto        s = server_of(*j);
    const std::string url = s ? other_url(*j, *s) : "";
    if (url.empty()) {
        klog::debug("download", "job {}: no other address on its server", id);
        return;
    }
    klog::info("download", "job {}: switched to its server's other address", id);
    aurore::Logger::info("downloads: {} from the server's other address", j->name);
    j->url = url;
    resume(id);
}

void find_again(const std::string& id)
{
    const download::Job* j = find(id);
    const auto           s = j ? server_of(*j) : std::nullopt;
    if (!s) {
        klog::debug("download", "find again: job {} or its server not found", id);
        return;
    }
    klog::info("download", "find again: job {} looked up in its server's catalogue", id);
    if (library_flow::reading(s->id)) {
        klog::debug("download", "find again: its server is being read");
        ui::notify("pulka/downloads/find_busy"_i18n, ui::Toast::Refused);
        return;
    }
    library_flow::forget(s->id);
    library_flow::load(*s, [id](const std::shared_ptr<const library_flow::Loaded>& l, const std::string& why) {
        download::Job* job = find(id);
        if (!job) return;
        if (!l) {
            klog::warn("download", "find again: job {}: catalogue not read ({})", id, why.empty() ? "no reason" : why);
            const auto server = server_by_id(find(id) ? find(id)->server_id : "");
            if (server && server_sharing_flow::failed(*server, why, [id]() { find_again(id); })) return;
            if (!why.empty()) ui::notify(aurore::getStr("pulka/downloads/find_failed", library_flow::reason_text(why)), ui::Toast::Refused);
            return;
        }
        const long at = download::find_again(*job, l->fetch.catalog.items);
        if (at < 0) {
            klog::warn("download", "find again: job {} not in the catalogue ({} item(s))", id,
                       l->fetch.catalog.items.size());
            ui::notify(aurore::getStr("pulka/downloads/find_none", job->name), ui::Toast::Refused);
            return;
        }
        const library::Item& it = l->fetch.catalog.items[(size_t)at];
        aurore::Logger::info("downloads: {} found again in the catalogue", job->name);
        const bool moved = it.url != job->url;
        klog::info("download", "find again: job {} found, moved {}, size {} -> {}", id, moved, job->size, it.size);
        // Another file, maybe: what an earlier run kept is of no use.
        if (moved) {
            undo_stopped(*job);
            job->journal.reset();
            job->done = 0;
        }
        job->url = it.url;
        if (it.size) job->size = it.size;
        ui::notify(aurore::getStr(moved ? "pulka/downloads/found_toast" : "pulka/downloads/found_same", job->name),
                   moved ? ui::Toast::Done : ui::Toast::Info);
        resume(id);
    });
}

std::optional<std::pair<uint64_t, uint64_t>> ahead_of(const std::string& id)
{
    const auto it = s_ahead.find(id);
    if (it == s_ahead.end() || !it->second.total || !it->second.have) return std::nullopt;
    return std::make_pair(std::min(it->second.have, it->second.total), it->second.total);
}

void said_again()
{
    changed();
}

void sources_changed()
{
    klog::debug("download", "the servers' files changed");
    tell_others();
    for (auto& [id, line] : s_lines) line.looked = 0;
    if (!s_lines.empty()) lines_changed();
    if (std::ranges::any_of(s_jobs, [](const download::Job& j) { return j.held; })) start_next();
}

void prefetch_changed()
{
    // Off: the fetches under way stopped, what they have kept for their
    // jobs; on: started.
    klog::info("download", "prefetch setting changed: {}", config::get().prefetch);
    if (config::get().prefetch <= 0) {
        for (auto& kv : s_ahead)
            if (kv.second.running) *kv.second.stop = true;
        return;
    }
    for (auto& kv : s_ahead) kv.second.failed = false;
    fetch_ahead();
}

int listen(std::function<void()> on_change)
{
    return s_listeners.listen(std::move(on_change));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

std::string summary()
{
    const size_t left = download::pending(s_jobs);
    // Nothing goes, for a maintenance alone: until when.
    const download::Job* held = nullptr;
    const bool           others = std::ranges::any_of(s_jobs, [&held](const download::Job& j) {
        const bool waits = (j.state == download::State::Waiting && j.held) || (s_held && j.id == s_running);
        if (waits && !held) held = &j;
        return !waits && (j.state == download::State::Waiting || j.state == download::State::Running);
    });
    if (held && !others) return held_text(*held);
    if (!left) {
        const auto failed = std::count_if(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) { return j.state == download::State::Failed; });
        return failed ? aurore::getStr("pulka/downloads/summary_failed", failed) : "";
    }
    if (!s_running.empty()) {
        const Live l = live();
        const int  percent = l.total ? (int)std::min<uint64_t>(100, l.done * 100 / l.total) : 0;
        return aurore::getStr("pulka/downloads/summary_running", left, percent);
    }
    const bool waiting = std::any_of(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) { return j.state == download::State::Waiting; });
    return aurore::getStr(waiting ? "pulka/downloads/summary_waiting" : "pulka/downloads/summary_paused", left);
}

void kick()
{
    klog::debug("download", "kick: an install from an address ended");
    changed();
    start_next();
}

void show_pill()
{
    const bool stuck = std::any_of(s_jobs.begin(), s_jobs.end(), [](const download::Job& j) {
        return j.state == download::State::Failed || j.state == download::State::Paused;
    });
    // A job standing still is amber too.
    const bool quiet = !s_running.empty() && !s_held && s_later <= now_seconds() && now_seconds() - s_last_byte >= download::QUIET_SHOWN;
    klog::verbose("download", "pill: {} job(s), stuck {}, quiet {}", s_jobs.size(), stuck, quiet);
    std::string text = summary();
    if (const std::string install = install_flow::summary(); !install.empty()) text = text.empty() ? install : install + " · " + text;
    cadran::set_pill(text, "download", (stuck && s_running.empty()) || quiet ? cadran::Tone::WARN : cadran::Tone::OK);
}

}   // namespace download_flow
