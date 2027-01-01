// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/group_progress.hpp"

#include <algorithm>
#include <cmath>

#include <aurore.hpp>

#include "action/download_actions.hpp"
#include "action/library_flow.hpp"
#include "download/recovery.hpp"
#include "kit_text.hpp"
#include "library/titles.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/line_text.hpp"

using namespace aurore::literals;
using download::State;

namespace group_progress
{

std::optional<download::Group> of_game(uint64_t title_id)
{
    if (!download_flow::holds(title_id)) return std::nullopt;
    const auto& jobs = download_flow::jobs();
    for (download::Group& group : download::groups(jobs)) {
        const uint64_t game = jobs[group.jobs.front()].game_id;
        if (game && library::base_of(game) == library::base_of(title_id) && download::group_state(group, jobs) != State::Done) return std::move(group);
    }
    return std::nullopt;
}

const download::Job* failed_of(const download::Group& group)
{
    const download::Job* found = nullptr;
    for (size_t i : group.jobs) {
        const download::Job& job = download_flow::jobs()[i];
        if (job.state == State::Failed && (!found || download_flow::retry_in(job) < 0)) found = &job;
    }
    return found;
}

const download::Job* held_of(const download::Group& group)
{
    const auto& jobs = download_flow::jobs();
    if (const download::Job* held = download::held_job(group, jobs)) return held;
    const download_flow::Live live = download_flow::live();
    const auto                its = std::ranges::find_if(group.jobs, [&](size_t i) { return live.held && jobs[i].id == live.id; });
    return its == group.jobs.end() ? nullptr : &jobs[*its];
}

std::optional<waiting_line::Place> place_of(const download::Group& group)
{
    const download::Job* held = held_of(group);
    return held ? download_flow::place_of(*held) : std::nullopt;
}

bool only_retry(const download::Group& group)
{
    return std::ranges::all_of(group.jobs, [](size_t i) {
        const download::Job& job = download_flow::jobs()[i];
        if (job.state != State::Failed) return true;
        const auto remedies = download_flow::remedies(job);
        return !remedies.empty() && remedies.front() == download::Remedy::Retry;
    });
}

uint64_t size_of(const download::Group& group)
{
    uint64_t size = 0;
    for (size_t i : group.jobs) size += download_flow::jobs()[i].size;
    return size;
}

Progress of(const download::Group& group)
{
    const auto&               jobs = download_flow::jobs();
    const download_flow::Live live = download_flow::live();
    Progress                  out;
    out.state = download::group_state(group, jobs);
    for (const download::Segment& s : download::timeline(group, jobs, live.id, live.done, live.total)) out.done += s.weight * s.filled;
    out.done = std::clamp(out.done, 0.0, 1.0);
    const download::Job* held = held_of(group);
    out.held = held != nullptr;
    out.pausing = live.pausing && out.state == State::Running;
    out.again = out.state == State::Failed && download_flow::retry_in(*failed_of(group)) >= 0;

    const uint64_t size = size_of(group);
    const auto     add = [&out](std::string text) { out.said.push_back(std::move(text)); };
    const auto     amount = [&]() { add(aurore::getStr("pulka/shore/amount", library_flow::size_text(live.done), library_flow::size_text(live.total))); };
    if (const auto place = place_of(group)) {
        add(line_text::beside_rank(*place));
    } else if (held && !live.pausing) {
        add(download_flow::held_text(*held));
        if (live.held && live.total) amount();
        else if (size) add(library_flow::size_text(size));
    } else switch (out.state) {
        case State::Running:
            if (live.pausing) add("pulka/downloads/state_pausing"_i18n);
            else if (live.converting) {
                add(download_actions::running_text(live));
            } else if (!live.total) {
                add("pulka/downloads/state_starting"_i18n);
                if (size) add(library_flow::size_text(size));
            } else {
                if (live.later > 0) add(aurore::getStr("pulka/downloads/state_later", download_actions::short_duration(live.later)));
                else if (live.quiet >= download::QUIET_SHOWN) add(aurore::getStr("pulka/downloads/state_quiet", download_actions::short_duration(live.quiet)));
                else if (live.eta) add(aurore::getStr("pulka/downloads/eta", ui::fmt_duration((uint64_t)*live.eta)));
                amount();
                if (live.speed > 0) add(aurore::getStr("pulka/downloads/speed", library_flow::size_text((uint64_t)live.speed)));
            }
            break;
        case State::Failed:
            add(download_actions::cause_text(*failed_of(group)));
            break;
        default:
            add(out.state == State::Paused ? "pulka/downloads/state_paused"_i18n : "pulka/downloads/state_waiting"_i18n);
            add(group.jobs.size() == 1 ? "pulka/downloads/packages_one"_i18n : aurore::getStr("pulka/downloads/packages", group.jobs.size()));
            if (size) add(library_flow::size_text(size));
            break;
    }
    return out;
}

int percent(const Progress& progress)
{
    return (int)std::floor(progress.done * 100);
}

std::string line(const Progress& progress)
{
    std::string out;
    for (const std::string& part : progress.said) out += (out.empty() ? "" : " · ") + part;
    return out;
}

std::string word(const Progress& progress, const download::Group& group)
{
    if (const download::Job* held = progress.pausing ? nullptr : held_of(group)) return download_flow::held_word(*held);
    switch (progress.state) {
        case State::Running: return progress.pausing ? "pulka/downloads/state_pausing"_i18n : "pulka/shore/on_its_way"_i18n;
        case State::Failed: return progress.again ? "pulka/downloads/state_waiting"_i18n : "pulka/shore/failed"_i18n;
        case State::Paused: return "pulka/downloads/state_paused"_i18n;
        case State::Done: return "pulka/downloads/state_done"_i18n;
        case State::Waiting: break;
    }
    return "pulka/downloads/state_waiting"_i18n;
}

const char* ink(const Progress& progress)
{
    if (progress.state == State::Failed) return progress.again ? "cadran/amber" : "cadran/coral";
    if (progress.state == State::Paused || progress.pausing || progress.held) return "cadran/amber";
    return "cadran/teal";
}

std::optional<Way> way_on(const download::Group& group)
{
    const auto& jobs = download_flow::jobs();
    if (const download::Job* failed = download::group_state(group, jobs) == State::Failed ? failed_of(group) : nullptr) {
        if (!only_retry(group))
            return Way{ "retry", "", "hints/options"_i18n, [id = failed->id]() {
                klog::info("downloads", "what to do about a failed package");
                download_actions::open_job(id);
            } };
        std::vector<std::string> ids;
        for (size_t i : group.jobs) ids.push_back(jobs[i].id);
        return Way{ "retry", "refresh", download_flow::retry_in(*failed) >= 0 ? "pulka/downloads/retry_now"_i18n : "pulka/downloads/retry"_i18n, [ids]() {
            klog::info("downloads", "retry for {} package(s)", ids.size());
            for (const std::string& id : ids) download_flow::resume(id);   // the ones that failed
        } };
    }
    const download::Job* held = held_of(group);
    if (!held) return std::nullopt;
    const auto place = download_flow::place_of(*held);
    if (place && waiting_line::can_pass(*place))
        return Way{ "pass", "bolt", kit_text::str("line/pass"), [id = held->id]() {
            klog::info("downloads", "go first");
            download_flow::go_first(id);
        } };
    if (place) return std::nullopt;   // its turn comes by itself
    return Way{ "retry", "refresh", "pulka/downloads/retry"_i18n, [id = held->id]() {
        klog::info("downloads", "the server in maintenance asked again");
        download_flow::try_held(id);
    } };
}

}   // namespace group_progress
