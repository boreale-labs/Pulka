// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "download/queue.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <iterator>
#include <random>
#include <utility>

#include <aurore/extern/nlohmann/json.hpp>

#include "library/catalog.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace download
{
namespace
{
constexpr size_t MAX_SERVED = 16;   // servers.json holds no more servers
using json = nlohmann::json;

const char* const STATES[] = { "waiting", "running", "paused", "done", "failed" };

std::string str(const json& j, const char* key, size_t max = 2048)
{
    const auto it = j.find(key);
    if (it == j.end() || !it->is_string()) return "";
    std::string s = it->get<std::string>();
    if (s.size() > max) s.resize(max);
    return s;
}

uint64_t u64(const json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_number_unsigned() ? it->get<uint64_t>() : 0;
}

bool flag(const json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_boolean() && it->get<bool>();
}

std::string hex(const uint8_t* p, size_t n)
{
    std::string out;
    for (size_t i = 0; i < n; i++) std::format_to(std::back_inserter(out), "{:02x}", p[i]);
    return out;
}

bool unhex(const std::string& s, uint8_t* out, size_t n)
{
    if (s.size() != 2 * n) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned v = 0;
        for (size_t k = 0; k < 2; k++) {
            const char c = s[2 * i + k];
            const int  d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) return false;
            v = v << 4 | (unsigned)d;
        }
        out[i] = (uint8_t)v;
    }
    return true;
}

// The schema of a JSON object: 1 when it has none (files from before it was
// read), 0 when it is not a number.
int64_t schema_of(const json& j)
{
    const auto it = j.find("schema");
    if (it == j.end()) return 1;
    if (it->is_number_unsigned()) return it->get<uint64_t>() > INT32_MAX ? INT32_MAX : (int64_t)it->get<uint64_t>();
    return it->is_number_integer() ? it->get<int64_t>() : 0;
}

json object_of(const std::string& text)
{
    json j = text.empty() ? json::object() : json::parse(text, nullptr, false);
    return j.is_object() ? j : json::object();
}

// `key` set to `value` when `has`, else taken out (one the job had before).
template <typename T> void put(json& j, const char* key, bool has, const T& value)
{
    if (has) j[key] = value;
    else j.erase(key);
}

// `j`: the journal as the file held it, whose other keys are kept.
json journal_to_json(const install::Journal& jn, json j)
{
    if (!j.is_object() || schema_of(j) != JOURNAL_SCHEMA) j = json::object();
    j["schema"] = JOURNAL_SCHEMA;
    json reg = json::array();
    for (const auto& id : jn.registered) reg.push_back(install::content_id_hex(id));
    j["registered"] = reg;
    put(j, "writing", jn.writing.has_value(), jn.writing ? install::content_id_hex(*jn.writing) : "");
    put(j, "offset", jn.at.has_value(), jn.at ? jn.at->offset : 0);
    put(j, "nca_size", jn.at.has_value(), jn.at ? jn.at->nca_size : 0);
    put(j, "sha", jn.at.has_value(), jn.at ? hex(jn.at->sha.data(), jn.at->sha.size()) : "");
    return j;
}

// Nothing when it is not a journal; a checkpoint that does not read is
// dropped (the content then starts again).
std::optional<install::Journal> journal_from_json(const json& j)
{
    if (!j.is_object()) return std::nullopt;
    install::Journal jn;
    const auto       reg = j.find("registered");
    if (reg != j.end() && reg->is_array())
        for (const json& r : *reg) {
            const auto id = r.is_string() ? install::content_id_from_hex(r.get<std::string>()) : std::nullopt;
            if (id && jn.registered.size() < 1024) jn.registered.push_back(*id);
        }
    if (const auto w = install::content_id_from_hex(str(j, "writing", 64))) {
        jn.writing = *w;
        install::ContentStream::Checkpoint at;
        at.offset = u64(j, "offset");
        at.nca_size = u64(j, "nca_size");
        if (unhex(str(j, "sha", 512), at.sha.data(), at.sha.size()) && at.offset && at.offset <= at.nca_size) jn.at = at;
    }
    return jn;
}
}   // namespace

const char* const NEWER_JOURNAL = "started by a newer Pulka";

std::string queue_to_json(const std::vector<Job>& jobs, const std::string& previous)
{
    json list = json::array();
    for (const Job& job : jobs) {
        json j = object_of(job.kept);   // the keys this build does not know, kept
        j["id"] = job.id;
        j["name"] = job.name;
        put(j, "game", !job.game.empty(), job.game);
        put(j, "label", !job.label.empty(), job.label);
        put(j, "game_id", job.game_id != 0, job.game_id);
        put(j, "icon", !job.icon_url.empty(), job.icon_url);
        j["url"] = job.url;
        j["server"] = job.server_id;
        j["title_id"] = job.title_id;
        put(j, "version", job.version.has_value(), job.version.value_or(0));
        j["size"] = job.size;
        put(j, "sha256", !job.sha256.empty(), job.sha256);
        const library::ChunkList chunks = job.chunks.value_or(library::ChunkList{});
        put(j, "chunks", job.chunks.has_value(), json{ { "url", chunks.url }, { "size", chunks.size }, { "sha256", chunks.sha256 } });
        j["state"] = STATES[std::to_underlying(job.state)];
        put(j, "error", !job.error.empty(), job.error);
        put(j, "unsigned", job.unsigned_content, true);
        put(j, "compressed", job.compressed_content, true);
        put(j, "accept_unsigned", job.accept_unsigned, true);
        put(j, "force", job.force, true);
        put(j, "internal", job.internal, true);
        put(j, "place", job.place, true);
        put(j, "place_split", job.place && !job.place_split, false);
        put(j, "place_folder", job.place && job.place_folder, true);
        if (job.place && job.place_format != "nup") j["place_format"] = job.place_format;
        put(j, "place_convert", job.place && job.place_convert, true);
        if (job.place && job.place_convert && job.unpacked_size) j["unpacked_size"] = job.unpacked_size;
        else j.erase("unpacked_size");
        j["done"] = job.done;
        j["total"] = job.total;
        json served = json::array();
        for (const Served& by : job.served) {
            json one = { { "server", by.server_id }, { "name", by.server }, { "bytes", by.bytes } };
            if (by.wrong) one["wrong"] = true;
            if (by.mirrors) one["mirrors"] = by.mirrors;
            served.push_back(std::move(one));
        }
        put(j, "served", !served.empty(), served);
        // A newer build's journal stays until this one writes its own.
        const auto old = j.find("journal");
        const bool newer = old != j.end() && old->is_object() && schema_of(*old) > JOURNAL_SCHEMA;
        if (job.journal) j["journal"] = journal_to_json(*job.journal, old != j.end() ? *old : json());
        else if (!newer) j.erase("journal");
        list.push_back(j);
    }
    json root = object_of(previous);
    root["schema"] = QUEUE_SCHEMA;
    root["jobs"] = list;
    return root.dump(2) + "\n";
}

std::vector<Job> queue_from_json(const std::string& text)
{
    std::vector<Job> out;
    const json       root = json::parse(text, nullptr, false);
    if (root.is_discarded() || !root.is_object() || schema_of(root) != QUEUE_SCHEMA) {
        klog::warn("download", "queue: unreadable or of another schema ({} bytes)", text.size());
        return out;
    }
    const auto list = root.find("jobs");
    if (list == root.end() || !list->is_array()) {
        klog::debug("download", "queue: no jobs list");
        return out;
    }
    size_t dropped = 0, resumed = 0;
    for (const json& j : *list) {
        if (!j.is_object() || out.size() >= MAX_JOBS) {
            dropped++;
            continue;
        }
        Job job;
        job.id = str(j, "id", 64);
        job.name = str(j, "name", 256);
        job.game = str(j, "game", 256);
        job.label = str(j, "label", 256);
        job.game_id = u64(j, "game_id");
        job.icon_url = str(j, "icon");
        if (!library::web_address(job.icon_url)) job.icon_url.clear();
        job.url = str(j, "url");
        job.server_id = str(j, "server", 64);
        job.title_id = u64(j, "title_id");
        if (const auto v = j.find("version"); v != j.end() && v->is_number_unsigned() && v->get<uint64_t>() <= UINT32_MAX)
            job.version = (uint32_t)v->get<uint64_t>();
        job.size = u64(j, "size");
        job.sha256 = str(j, "sha256", 64);
        if (job.sha256.size() != 64) job.sha256.clear();
        if (const auto c = j.find("chunks"); c != j.end() && c->is_object()) {
            library::ChunkList chunks{ str(*c, "url"), u64(*c, "size"), str(*c, "sha256", 64) };
            if (chunks.usable()) job.chunks = std::move(chunks);
        }
        const std::string state = str(j, "state", 16);
        for (int i = 0; i < 5; i++)
            if (state == STATES[i]) job.state = (State)i;
        // Running when Pulka stopped: cut short, to be taken up again.
        if (job.state == State::Running) {
            job.state = State::Paused;
            resumed++;
        }
        job.error = str(j, "error", 512);
        job.unsigned_content = flag(j, "unsigned");
        job.compressed_content = flag(j, "compressed");
        job.accept_unsigned = flag(j, "accept_unsigned");
        job.force = flag(j, "force");
        job.internal = flag(j, "internal");
        job.place = flag(j, "place");
        job.place_split = !j.contains("place_split") || flag(j, "place_split");
        job.place_folder = flag(j, "place_folder");
        if (const auto f = j.find("place_format"); f != j.end() && f->is_string()) {
            const std::string format = f->get<std::string>();
            if (format == "nsp" || format == "nsz" || format == "xci" || format == "xcz") job.place_format = format;
        }
        job.place_convert = job.place && (job.place_format == "nsz" || job.place_format == "xcz") && flag(j, "place_convert");
        job.unpacked_size = u64(j, "unpacked_size");
        job.done = u64(j, "done");
        job.total = u64(j, "total");
        if (const auto served = j.find("served"); served != j.end() && served->is_array())
            for (const json& by : *served) {
                if (!by.is_object() || job.served.size() >= MAX_SERVED) continue;
                Served one{ str(by, "server", 64), str(by, "name", 64), u64(by, "bytes"), flag(by, "wrong"), u64(by, "mirrors") };
                if (!one.server_id.empty()) job.served.push_back(std::move(one));
            }
        const auto jn = j.find("journal");
        if (jn != j.end() && jn->is_object() && schema_of(*jn) > JOURNAL_SCHEMA) {
            // Another build's install, which this one cannot take up.
            if (job.state != State::Done) {
                job.state = State::Failed;
                job.error = NEWER_JOURNAL;
                klog::warn("download", "queue: a job was started by a newer Pulka, marked failed");
            }
        } else if (jn != j.end())
            job.journal = journal_from_json(*jn);
        job.kept = j.dump();
        // Only a server's address is kept (a file edited by hand); what may be sent there in
        // http:// is decided at the connection.
        if (job.id.empty() || !library::web_address(job.url)) {
            klog::warn("download", "queue: a job without id or server address dropped");
            dropped++;
            continue;
        }
        klog::verbose("download", "queue: job {} {:016X} state {} {}/{} bytes", out.size() + 1, job.title_id,
                      STATES[std::to_underlying(job.state)], job.done, job.total);
        out.push_back(std::move(job));
    }
    klog::debug("download", "queue read: {} jobs, {} dropped, {} running ones set to paused", out.size(), dropped, resumed);
    return out;
}

std::string queue_file() { return paths::data_dir() + "/queue.json"; }

std::vector<Job> load_queue()
{
    std::string text;
    if (!paths::read_file(queue_file(), text)) {
        klog::debug("download", "queue: no queue.json yet");
        return {};
    }
    return queue_from_json(text);
}

bool queue_newer(const std::string& text)
{
    const json root = json::parse(text, nullptr, false);
    return root.is_object() && schema_of(root) > QUEUE_SCHEMA;
}

bool save_queue(const std::vector<Job>& jobs, std::string* why)
{
    // A newer build's file is left as it is: this one would lose its jobs.
    std::string old;
    if (paths::read_file(queue_file(), old) && queue_newer(old)) {
        if (why) *why = "queue.json is from a newer Pulka";
        klog::warn("download", "queue: save refused, queue.json is from a newer Pulka");
        return false;
    }
    if (!paths::ensure_dir(paths::data_dir())) {
        if (why) *why = "cannot create " + paths::data_dir();
        klog::warn("download", "queue: save failed, cannot create the data folder");
        return false;
    }
    const bool ok = paths::atomic_write(queue_file(), queue_to_json(jobs, old), why);
    if (ok) klog::verbose("download", "queue saved: {} jobs", jobs.size());
    else klog::warn("download", "queue: write failed ({} jobs)", jobs.size());
    return ok;
}

std::string new_job_id()
{
    static const char  HEX[] = "0123456789abcdef";
    std::random_device rd;
    std::string        id;
    for (int i = 0; i < 16; i++)
        id += HEX[rd() & 15];
    return id;
}

long next_job(const std::vector<Job>& jobs, const std::string& server_id)
{
    for (size_t i = 0; i < jobs.size(); i++) {
        if (jobs[i].state != State::Waiting || jobs[i].held || (!server_id.empty() && jobs[i].server_id != server_id)) continue;
        // An update or an add-on goes over its game: when the game waits too, it goes first, whatever
        // order they were added in.
        const uint64_t id = jobs[i].title_id;
        if (id != 0 && library::kind_of(id) != library::Kind::Base) {
            const uint64_t game = library::base_of(id);
            const auto     its = std::ranges::find_if(jobs, [game](const Job& j) { return j.state == State::Waiting && j.title_id == game; });
            if (its != jobs.end() && its->held) {
                klog::debug("download", "next job: #{} waits with its game, held", i + 1);
                continue;
            }
            if (its != jobs.end()) {
                klog::debug("download", "next job: #{} goes before #{}, its game waits too", its - jobs.begin() + 1, i + 1);
                return its - jobs.begin();
            }
        }
        klog::debug("download", "next job: #{} of {}", i + 1, jobs.size());
        return (long)i;
    }
    klog::verbose("download", "next job: none waiting among {}", jobs.size());
    return -1;
}

size_t pending(const std::vector<Job>& jobs)
{
    return (size_t)std::count_if(jobs.begin(), jobs.end(), [](const Job& j) {
        return j.state == State::Waiting || j.state == State::Running || j.state == State::Paused;
    });
}

std::vector<size_t> ahead_jobs(const std::vector<Job>& jobs, const std::string& running_id, int count)
{
    std::vector<size_t> out;
    for (size_t i = 0; i < jobs.size() && (int)out.size() < count; i++)
        if (jobs[i].state == State::Waiting && !jobs[i].held && jobs[i].id != running_id && !jobs[i].place) out.push_back(i);   // a placed package is written where it stays
    return out;
}

bool room_ahead(uint64_t free, uint64_t left, uint64_t size, uint64_t reserve)
{
    const uint64_t spare = 1ull << 30;
    const uint64_t need = left + size + reserve + spare;
    const bool     ok = need >= left && free >= need;   // no wrap around
    klog::debug("download", "room ahead: need {} (left {} + size {} + reserve {} + spare), free {} -> {}", need, left, size,
                reserve, free, ok ? "enough" : "not enough");
    return ok;
}

bool queued(const std::vector<Job>& jobs, const Job& asked)
{
    return std::ranges::any_of(jobs, [&asked](const Job& j) {
        if (j.state == State::Done || j.state == State::Failed) return false;
        if (j.url == asked.url) return true;
        if (!asked.sha256.empty() && j.sha256 == asked.sha256 && j.size == asked.size) return true;
        return asked.title_id && j.title_id == asked.title_id && asked.version && j.version == asked.version && j.place == asked.place;
    });
}

std::vector<install::ContentId> orphans(const std::vector<install::ContentId>& present, const std::vector<Job>& jobs)
{
    std::vector<install::ContentId> out;
    for (const auto& id : present) {
        const bool kept = std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) {
            return j.state != State::Done && j.journal && j.journal->writing == id;
        });
        if (!kept) out.push_back(id);
    }
    klog::debug("download", "orphans: {} of {} contents present belong to no job", out.size(), present.size());
    return out;
}

std::vector<Group> groups(const std::vector<Job>& jobs)
{
    std::vector<Group> out;
    for (size_t i = 0; i < jobs.size(); i++) {
        const Job& j = jobs[i];
        Group*     g = nullptr;
        if (j.game_id)
            for (Group& o : out) {
                const Job& first = jobs[o.jobs.front()];
                if (first.game_id == j.game_id) g = &o;
            }
        if (!g) {
            out.emplace_back();
            g = &out.back();
            g->game = j.game.empty() ? j.name : j.game;
        }
        if (g->icon_url.empty()) g->icon_url = j.icon_url;
        g->jobs.push_back(i);
    }
    return out;
}

std::vector<Segment> timeline(const Group& g, const std::vector<Job>& jobs, const std::string& running_id,
                              uint64_t running_done, uint64_t running_total)
{
    std::vector<Segment> out;
    double               sum = 0;
    for (size_t i : g.jobs) {
        const Job& j = jobs[i];
        Segment    s;
        // A package of unknown size counts as the smallest known one's.
        s.weight = (double)(j.size ? j.size : j.total);
        s.state = j.state;
        if (j.state == State::Done) s.filled = 1;
        else if (j.id == running_id && running_total) s.filled = std::min(1.0, (double)running_done / (double)running_total);
        else if (j.total) s.filled = std::min(1.0, (double)j.done / (double)j.total);
        out.push_back(s);
    }
    double smallest = 0;
    for (const Segment& s : out)
        if (s.weight > 0 && (smallest == 0 || s.weight < smallest)) smallest = s.weight;
    for (Segment& s : out) {
        if (s.weight <= 0) s.weight = smallest > 0 ? smallest : 1;
        sum += s.weight;
    }
    for (Segment& s : out) s.weight /= sum;
    return out;
}

State group_state(const Group& g, const std::vector<Job>& jobs)
{
    auto any = [&](State st) {
        return std::any_of(g.jobs.begin(), g.jobs.end(), [&](size_t i) { return jobs[i].state == st; });
    };
    if (any(State::Running)) return State::Running;
    if (any(State::Failed)) return State::Failed;
    if (any(State::Waiting)) return State::Waiting;
    if (any(State::Paused)) return State::Paused;
    return State::Done;
}

const Job* held_job(const Group& g, const std::vector<Job>& jobs)
{
    if (group_state(g, jobs) != State::Waiting) return nullptr;
    const Job* held = nullptr;
    for (size_t i : g.jobs) {
        if (jobs[i].state != State::Waiting) continue;
        if (!jobs[i].held) return nullptr;
        if (!held) held = &jobs[i];
    }
    return held;
}

void Rate::add(uint64_t bytes, double seconds)
{
    // A count that went back (another job, a restart of the content): anew.
    if (!samples.empty() && (bytes < samples.back().second || seconds < samples.back().first)) samples.clear();
    samples.emplace_back(seconds, bytes);
    while (samples.size() > 2 && seconds - samples[1].first >= WINDOW) samples.pop_front();
}

double Rate::bytes_per_second() const
{
    if (samples.size() < 2) return 0;
    const double span = samples.back().first - samples.front().first;
    if (span < 1.0) return 0;
    return (double)(samples.back().second - samples.front().second) / span;
}

std::optional<double> Rate::eta(uint64_t left) const
{
    const double speed = bytes_per_second();
    if (speed <= 0) return std::nullopt;
    return (double)left / speed;
}

}   // namespace download
