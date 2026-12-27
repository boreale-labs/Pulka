// line_pass — which downloads go on while their server has this console wait (SPEC.md § 25, L-25.5-7): those whose file
// its mirrors give (§ 19.7). Asking for a grant takes no place in the line, so Pulka asks, one file at a time, and lets
// the job read while the place is kept. The server is not asked for bytes before its turn: the Lantern client sees to it.
//
// Plain C++ for the host tests (tests/download_queue).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "download/queue.hpp"

namespace download
{

class LinePass
{
  public:
    static constexpr double LOOK_AGAIN = 120;   // no mirror has it: they keep what is asked for, and change
    static constexpr double TURNED_AWAY = 600;  // they had it, and the file did not come whole

    bool through(const std::string& id) const { return open.contains(id); }

    // The held jobs of `server_id` worth asking about now (indexes): none while one of its jobs is let through already,
    // nor for a file without a list of its chunks, which mirrors cannot be checked by.
    std::vector<size_t> to_ask(const std::vector<Job>& jobs, const std::string& server_id, double now) const
    {
        std::vector<size_t> out;
        for (size_t i = 0; i < jobs.size(); i++) {
            const Job& j = jobs[i];
            if (j.server_id != server_id) continue;
            if (through(j.id) && (j.state == State::Waiting || j.state == State::Running)) return {};
            if (j.state != State::Waiting || !j.held || !j.chunks || !j.chunks->usable() || j.sha256.empty() || j.size == 0) continue;
            if (behind_its_game(jobs, j)) continue;
            const auto at = later.find(j.id);
            if (at == later.end() || at->second <= now) out.push_back(i);
        }
        return out;
    }

    void let_through(const std::string& id) { open.insert(id); }
    void none(const std::string& id, double now) { later[id] = now + LOOK_AGAIN; }

    // The server has it wait: held, and asked about later; much later when it was let through already.
    void turned_away(const std::string& id, double now) { later[id] = now + (open.erase(id) ? TURNED_AWAY : LOOK_AGAIN); }

    // There is no line at `server_id` any more: what does not run has nothing to go through.
    void line_over(const std::vector<Job>& jobs, const std::string& server_id)
    {
        for (const Job& j : jobs)
            if (j.server_id == server_id && j.state != State::Running) {
                open.erase(j.id);
                later.erase(j.id);
            }
    }

    // Whether the running job, let through, is to step aside for the turn of its server: only for one before it in the
    // queue, which is then the next one taken.
    bool in_the_way(const std::vector<Job>& jobs, const std::string& running_id) const
    {
        if (!through(running_id)) return false;
        std::string server;
        for (const Job& j : jobs)
            if (j.id == running_id) server = j.server_id;
        for (const Job& j : jobs) {
            if (j.id == running_id) return false;
            if (j.server_id == server && j.state == State::Waiting) return true;
        }
        return false;
    }

  private:
    // An update or an add-on goes after its game (next_job): no use asking while the game is held.
    static bool behind_its_game(const std::vector<Job>& jobs, const Job& job)
    {
        if (job.title_id == 0 || library::kind_of(job.title_id) == library::Kind::Base) return false;
        const uint64_t game = library::base_of(job.title_id);
        return std::ranges::any_of(jobs, [game](const Job& j) { return j.state == State::Waiting && j.title_id == game && j.held; });
    }

    std::set<std::string>         open;
    std::map<std::string, double> later;
};

}   // namespace download
