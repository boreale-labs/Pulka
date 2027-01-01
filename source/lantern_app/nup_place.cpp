// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/nup_place.hpp"
#include "lantern_app/why.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <dirent.h>
#include <set>
#include <sys/stat.h>
#include <unistd.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "lantern_app/file_sink.hpp"
#include "lantern_kit/session.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
constexpr const char* PART = ".part";

std::string absolute(const std::string& root, const std::string& path)
{
    std::string r = root;
    while (!r.empty() && r.back() == '/') r.pop_back();
    return r + (path.empty() || path[0] != '/' ? "/" : "") + path;
}

uint64_t size_of(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 ? (uint64_t)st.st_size : 0;
}

bool exists(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0;
}

std::string parent_of(const std::string& path)
{
    const size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? "" : path.substr(0, slash);
}

std::string s_deposit = DEFAULT_DEPOSIT;

std::string lower(std::string s)
{
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

std::string leaf_of(const std::string& path)
{
    return path.substr(path.find_last_of('/') + 1);
}

bool is_dir(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// A part of a parts folder: `00`, `01`...
bool part_leaf(const std::string& leaf)
{
    return leaf.size() >= 2 && std::ranges::all_of(leaf, [](unsigned char c) { return std::isdigit(c) != 0; });
}

// Writes the plan's parts one after the other, `.part` files, from byte `at`
// of the whole.
class PartSink final : public lantern::DownloadSink
{
  public:
    PartSink(const std::vector<PlaceFile>& plan, const std::string& root, const std::atomic<bool>* stop_,
             std::function<void(uint64_t)> progress_, uint64_t at)
        : parts(plan), sd(root), stop(stop_), progress(std::move(progress_)), written(at)
    {
        for (cur = 0; cur < parts.size() && at >= parts[cur].size && parts[cur].size > 0; cur++) at -= parts[cur].size;
        pos = at;
    }
    ~PartSink() override { close(); }
    PartSink(const PartSink&) = delete;
    PartSink& operator=(const PartSink&) = delete;

    lantern::Result<void> write(std::span<const std::byte> bytes) override
    {
        if (stop && stop->load()) return lantern::fail(lantern::Category::usage, "stopped");
        while (!bytes.empty()) {
            if (cur >= parts.size()) return lantern::fail(lantern::Category::integrity, "the server sent more than the package's size");
            if (!file) {
                const std::string path = absolute(sd, part_path(parts[cur]));
                file = open_private(path, pos > 0);
                if (!file) {
                    klog::warn("place", "part {} cannot be opened for writing (errno {})", cur + 1, errno);
                    return lantern::fail(lantern::Category::storage, "the file could not be written (is the SD card full?)");
                }
                klog::debug("place", "part {} of {} open at byte {}", cur + 1, parts.size(), pos);
            }
            const uint64_t room = parts[cur].size - pos;
            const size_t   n = (size_t)std::min<uint64_t>(room, bytes.size());
            if (std::fwrite(bytes.data(), 1, n, file) != n)
                return lantern::fail(lantern::Category::storage, "the file could not be written (is the SD card full?)");
            bytes = bytes.subspan(n);
            pos += n;
            written += n;
            if (pos == parts[cur].size) {
                const bool flushed = std::fclose(file) == 0;
                file = nullptr;
                klog::debug("place", "part {} of {} complete ({} bytes)", cur + 1, parts.size(), parts[cur].size);
                if (!flushed) return lantern::fail(lantern::Category::storage, "the file could not be written (is the SD card full?)");
                cur++;
                pos = 0;
            }
        }
        if (progress) progress(written);
        return {};
    }

    lantern::Result<void> restart() override
    {
        close();
        drop_parts(parts, sd);
        cur = 0;
        pos = 0;
        written = 0;
        if (progress) progress(0);
        klog::info("place", "the server sent the file again from its start: parts emptied");
        return {};
    }

    void close()
    {
        if (file) {
            std::fclose(file);
            file = nullptr;
        }
    }

  private:
    std::vector<PlaceFile>      parts;
    std::string                 sd;
    const std::atomic<bool>*    stop;
    std::function<void(uint64_t)> progress;
    uint64_t                    written;
    size_t                      cur = 0;
    uint64_t                    pos = 0;
    FILE*                       file = nullptr;
};

// The SHA-256 state after the first `have` bytes of the plan's files, each
// read at `where` says.
bool hash_prefix(const std::vector<PlaceFile>& plan, const std::function<std::string(const PlaceFile&)>& where,
                 uint64_t have, lantern::Sha256::State* out, const std::atomic<bool>* stop = nullptr,
                 const std::function<void()>& tick = {})
{
    uint64_t chunks = 0;
    lantern::Sha256                   sha;
    std::array<std::byte, 64 * 1024> buf;
    uint64_t                          left = have;
    for (const PlaceFile& p : plan) {
        if (left == 0) break;
        FILE* f = std::fopen(where(p).c_str(), "rb");
        if (!f) return false;
        uint64_t in_part = std::min(left, p.size);
        left -= in_part;
        while (in_part > 0) {
            // A read-back of gigabytes: the caller looks now and then whether to stop.
            if (tick && ++chunks % 64 == 0) tick();
            const size_t n = stop && stop->load() ? 0 : std::fread(buf.data(), 1, (size_t)std::min<uint64_t>(in_part, buf.size()), f);
            if (n == 0) {
                std::fclose(f);
                return false;
            }
            sha.update(std::span<const std::byte>(buf.data(), n));
            in_part -= n;
        }
        std::fclose(f);
    }
    *out = sha.state();
    return left == 0;
}

bool matches(const lantern::Sha256::State& state, const lantern::Digest& digest)
{
    lantern::Sha256 sha(state);
    return sha.finish() == digest;
}

// The package from `state` on, as `ranges` brings it. An error of the sink's,
// or bytes that are not what the server listed: what the network did not bring
// is left to ask for otherwise.
lantern::Result<void> write_ranges(install::Source& ranges, lantern::DownloadState& state, PartSink& sink, bool& wrong)
{
    lantern::Sha256       sha(state.hash);
    lantern::Result<void> written;
    const auto            got = ranges.stream(state.received, ranges.size() - state.received, [&](const uint8_t* data, size_t n) {
        const std::span<const std::byte> bytes = std::as_bytes(std::span(data, n));
        written = sink.write(bytes);
        if (!written) return false;
        sha.update(bytes);
        state.received += n;
        return true;
    });
    state.hash = sha.state();
    wrong = !got && got.error() == install::Source::WRONG_BYTES;
    if (wrong) return lantern::fail(lantern::Category::integrity, "a chunk that does not match");
    if (!got && written)
        klog::warn("place", "several connections ended at {} of {} bytes: {}", state.received, ranges.size(), got.error());
    return written;
}
// A folder whose every entry is a file of `ours` (an empty one is too).
bool folder_is_ours(const std::string& sd_root, const std::string& folder, const std::set<std::string>& ours)
{
    DIR* dir = ::opendir(absolute(sd_root, folder).c_str());
    if (!dir) return false;
    bool all = true;
    while (const dirent* e = ::readdir(dir)) {
        const std::string name = e->d_name;
        if (name != "." && name != ".." && !ours.contains(lower(folder + "/" + name))) all = false;
    }
    ::closedir(dir);
    return all;
}

// The names the plan ends at: its files, or the folder of its parts.
std::vector<std::string> final_names(const std::vector<PlaceFile>& plan)
{
    std::vector<std::string> out;
    if (plan.front().in_folder) return { parent_of(plan.front().path) };
    for (const PlaceFile& p : plan) out.push_back(p.path);
    return out;
}

// Makes a name of ours free for what comes: a folder of parts where a file
// goes, or the folder an earlier placement left under the same name.
bool clear_folder(const std::string& at)
{
    DIR* dir = ::opendir(at.c_str());
    if (!dir) return false;
    std::vector<std::string> inside;
    while (const dirent* e = ::readdir(dir))
        if (const std::string name = e->d_name; name != "." && name != "..") inside.push_back(at + "/" + name);
    ::closedir(dir);
    for (const std::string& f : inside) std::remove(f.c_str());
    return ::rmdir(at.c_str()) == 0;
}

// The package is on the card already, under its final names (or some of them,
// after a cut between two renames): kept when its bytes are these.
bool already_there(const std::vector<PlaceFile>& plan, const std::string& sd_root, const lantern::Digest& digest, uint64_t size,
                   const std::atomic<bool>* stop)
{
    const auto where = [&](const PlaceFile& p) {
        const std::string final_path = absolute(sd_root, p.path);
        return exists(final_path) ? final_path : absolute(sd_root, part_path(p));
    };
    for (const PlaceFile& p : plan)
        if (size_of(where(p)) != p.size) return false;
    lantern::Sha256::State state;
    return hash_prefix(plan, where, size, &state, stop) && matches(state, digest);
}

}   // namespace

bool staged_whole(const std::vector<PlaceFile>& plan, const std::string& sd_root, const std::string& sha256, uint64_t size,
                  const std::atomic<bool>* stop)
{
    const auto digest = lantern::digest_from_hex(sha256);
    if (!digest || size == 0 || plan.empty()) return false;
    uint64_t total = 0;
    for (const PlaceFile& p : plan) {
        if (!safe_path(p.path) || size_of(absolute(sd_root, part_path(p))) != p.size) return false;
        total += p.size;
    }
    if (total != size) return false;
    const auto             parts = [&](const PlaceFile& p) { return absolute(sd_root, part_path(p)); };
    lantern::Sha256::State state;
    return hash_prefix(plan, parts, size, &state, stop) && matches(state, *digest);
}

// A path the placement may write or delete: under the deposit folder (or the
// default ones, /Games/ and /games/, where an earlier setting may have placed files), no `..`, no
// control character. What placed.json says is read from a card anyone can edit.
bool safe_path(const std::string& path)
{
    if (!(path.starts_with(s_deposit) || path.starts_with(DEFAULT_DEPOSIT) || path.starts_with(LAUNCHER_DEPOSIT) ||
          path.starts_with(NX2FLOW_DEPOSIT)) ||
        path.size() > 1024)
        return false;
    for (const unsigned char c : path)
        if (c < 0x20 || c == 0x7f) return false;
    size_t at = 0;
    while (at <= path.size()) {
        size_t end = path.find('/', at);
        if (end == std::string::npos) end = path.size();
        if (path.compare(at, end - at, "..") == 0) return false;
        at = end + 1;
    }
    return true;
}

// Whether one of the plan's names holds something Pulka did not put there.
bool taken(const std::vector<PlaceFile>& plan, const std::string& sd_root, const std::set<std::string>& ours)
{
    for (const std::string& name : final_names(plan)) {
        const std::string at = absolute(sd_root, name);
        if (!exists(at)) continue;
        if (is_dir(at) ? !folder_is_ours(sd_root, name, ours) : !ours.contains(lower(name))) return true;
    }
    return false;
}

// Gives the checked parts their final names.
bool name_parts(const std::vector<PlaceFile>& plan, const std::string& sd_root, std::string* why)
{
    if (plan.front().in_folder) {
        const std::string folder = parent_of(plan.front().path);
        const std::string to = absolute(sd_root, folder), from = absolute(sd_root, parent_of(part_path(plan.front())));
        if (!exists(from)) return true;
        const bool cleared = !exists(to) || (is_dir(to) ? clear_folder(to) : std::remove(to.c_str()) == 0);
        if (!cleared || std::rename(from.c_str(), to.c_str()) != 0) {
            *why = "could not write " + folder;
            return false;
        }
        klog::verbose("place", "placed {}", folder);
        return true;
    }
    for (const PlaceFile& p : plan) {
        const std::string final_path = absolute(sd_root, p.path), part = absolute(sd_root, part_path(p));
        if (!exists(part)) continue;
        std::string e;
        if ((is_dir(final_path) && !clear_folder(final_path)) || !paths::replace_file(final_path, part, "", &e)) {
            *why = "could not write " + p.path + (e.empty() ? "" : ": " + e);
            return false;
        }
        klog::verbose("place", "placed {}", p.path);
    }
    return true;
}

std::string normalize_deposit(std::string_view folder)
{
    std::string out(folder);
    if (out.empty() || out.size() > 200 || out.front() != '/') return "";
    if (out.back() != '/') out += '/';
    if (out == "/") return "";
    for (const unsigned char c : out)
        if (c < 0x20 || c == 0x7f || c == '\\' || c == ':') return "";
    size_t at = 1;
    while (at < out.size()) {
        const size_t end = out.find('/', at);
        const std::string_view part(out.data() + at, end - at);
        if (part.empty() || part == "." || part == "..") return "";
        at = end + 1;
    }
    return out;
}

std::string resolve_deposit(std::string_view configured, bool can_install)
{
    if (const std::string chosen = normalize_deposit(configured); !chosen.empty()) return chosen;
    if (!configured.empty()) klog::warn("place", "deposit folder \"{}\" refused, the console's default used", configured);
    const std::string& def = can_install ? DEFAULT_DEPOSIT : LAUNCHER_DEPOSIT;
    klog::debug("place", "no deposit folder chosen: {} ({})", def, can_install ? "installing platform" : "launcher-only platform");
    return def;
}

std::vector<std::string> deposit_choices(bool can_install)
{
    return { can_install ? DEFAULT_DEPOSIT : LAUNCHER_DEPOSIT, NX2FLOW_DEPOSIT };
}

void set_deposit(std::string_view folder)
{
    std::string next = normalize_deposit(folder);
    if (next.empty()) {
        klog::warn("place", "deposit folder \"{}\" refused, {} kept", folder, s_deposit);
        return;
    }
    if (next != s_deposit) klog::info("place", "deposit folder: {} -> {}", s_deposit, next);
    s_deposit = std::move(next);
}

const std::string& deposit() { return s_deposit; }

std::string part_path(const PlaceFile& file)
{
    if (!file.in_folder) return file.path + PART;
    return parent_of(file.path) + PART + "/" + leaf_of(file.path);
}

std::vector<PlaceFile> place_files(const Placement& what)
{
    std::vector<PlaceFile> out;
    const auto             form = what.folder_parts ? lantern::PartsForm::folder : lantern::PartsForm::numbered;
    const auto             add = [&](const auto& files, bool nup) {
        for (const auto& f : files) {
            std::string path(f.path);
            // The library names a nup's files under /Games/; the setting moves them to another folder of the card.
            if (nup && s_deposit != DEFAULT_DEPOSIT && path.starts_with(DEFAULT_DEPOSIT)) path = s_deposit + path.substr(DEFAULT_DEPOSIT.size());
            out.push_back({ std::move(path), (uint64_t)f.size, false });
        }
    };
    if (what.format == "nup")
        add(lantern::nup_files(what.title, what.app_id, what.version_code, what.size, what.split, form), true);
    else
        add(lantern::launcher_files({ .folder = s_deposit, .title = what.title, .app_id = what.app_id,
                                      .version_code = what.version_code, .format = what.format, .size = what.size,
                                      .fat32 = what.split, .form = form }),
            false);
    if (what.folder_parts && out.size() > 1)
        for (PlaceFile& f : out) f.in_folder = true;
    klog::debug("place", "plan: {} {} file(s) under {}{}", out.size(), what.format, s_deposit,
                out.size() > 1 ? (what.folder_parts ? ", parts in a folder" : ", numbered parts") : "");
    return out;
}

void drop_parts(const std::vector<PlaceFile>& plan, const std::string& sd_root)
{
    for (const PlaceFile& p : plan) {
        const std::string part = absolute(sd_root, part_path(p));
        if (std::remove(part.c_str()) == 0) klog::debug("place", "part deleted: {}", p.path);
    }
    if (!plan.empty() && plan.front().in_folder) ::rmdir(absolute(sd_root, parent_of(part_path(plan.front()))).c_str());
}

uint64_t resumable(const std::vector<PlaceFile>& plan, const std::string& sd_root)
{
    uint64_t have = 0;
    bool     short_seen = false;
    bool     fits = true;
    for (const PlaceFile& p : plan) {
        const std::string part = absolute(sd_root, part_path(p));
        const bool        there = exists(part);
        const uint64_t    n = size_of(part);
        if (!there) {
            short_seen = true;
            continue;
        }
        if (short_seen || n > p.size) {   // a part after a missing or short one, or too large
            fits = false;
            break;
        }
        have += n;
        if (n < p.size) short_seen = true;
    }
    if (!fits) {
        klog::warn("place", "the parts on the card do not fit the plan: deleted, started over");
        drop_parts(plan, sd_root);
        return 0;
    }
    return have;
}

PlaceResult place_nup(lantern::Client& client, const PackageRequest& request, const std::vector<PlaceFile>& plan,
                      const std::string& sd_root, const std::atomic<bool>* stop,
                      const std::function<void(uint64_t)>& progress, install::Source* ranges, const LineWatch* watch,
                      const std::set<std::string>& ours, bool staged)
{
    PlaceResult out;
    const auto  t0 = std::chrono::steady_clock::now();
    const auto  took = [&]() {
        return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    };
    uint64_t total = 0;
    for (const PlaceFile& p : plan) total += p.size;
    klog::info("place", "placing {} bytes in {} file(s) from {}", request.size, plan.size(), klog::url_label(request.url));
    const auto digest = lantern::digest_from_hex(request.sha256);
    if (!digest || request.size == 0 || plan.empty() || total != request.size) {
        out.why = "the catalogue gave no usable size or checksum for this package: read it again";
        klog::warn("place", "{} (size {}, plan {} bytes, checksum {})", out.why, request.size, total,
                   digest ? "ok" : "missing");
        return out;
    }
    for (const PlaceFile& p : plan)
        if (!safe_path(p.path)) {
            out.why = "this package's name cannot be placed";
            klog::warn("place", "refused a path outside {}", s_deposit);
            return out;
        }
    if (!staged && taken(plan, sd_root, ours)) {
        if (!already_there(plan, sd_root, *digest, request.size, stop) || !name_parts(plan, sd_root, &out.why)) {
            if (stop && stop->load()) {
                out.stopped = true;
                return out;
            }
            out.why = "a file of this name is already in the folder and Pulka did not put it there: move or rename it, then try again";
            klog::warn("place", "{}", out.why);
            return out;
        }
        drop_parts(plan, sd_root);
        klog::info("place", "the card holds this very package already: kept");
        if (progress) progress(request.size);
        out.ok = true;
        out.files = plan;
        return out;
    }
    if (!paths::ensure_dir(absolute(sd_root, parent_of(part_path(plan.front()))))) {
        out.why = "the deposit folder could not be made on the SD card";
        klog::warn("place", "{}", out.why);
        return out;
    }

    // What an earlier try left: taken up when it is a prefix of this package.
    lantern::DownloadState state;
    uint64_t               have = resumable(plan, sd_root);
    const auto parts = [&](const PlaceFile& p) { return absolute(sd_root, part_path(p)); };
    if (have > 0 && !hash_prefix(plan, parts, have, &state.hash)) {
        klog::warn("place", "resume: the parts could not be read back, started over");
        drop_parts(plan, sd_root);
        have = 0;
    }
    if (have == 0) state.reset();
    else state.received = have;
    klog::debug("place", "{} of {} bytes already on the card", have, request.size);

    const lantern::DownloadTarget target{ request.url, request.size, *digest };
    // A staged file already whole and checked by an earlier try (what was made of it was cut): nothing to ask for.
    if (staged && have == request.size && matches(state.hash, *digest)) {
        klog::info("place", "the file is on the card whole and matches: kept");
        if (progress) progress(request.size);
        out.ok = true;
        out.files = plan;
        return out;
    }
    PartSink                      sink(plan, sd_root, stop, progress, have);
    lantern::Result<void>         done;
    bool                          wrong = false;
    if (ranges) done = write_ranges(*ranges, state, sink, wrong);
    if (done && stop && stop->load() && state.received < request.size)
        done = lantern::fail(lantern::Category::usage, "stopped");
    // What is still missing in one request, then the SHA-256 of the whole.
    if (done) done = client.download(target, state, sink, watch ? watch->ended() : nullptr);
    sink.close();
    if (!done) {
        if (stop && stop->load()) {
            out.stopped = true;
            klog::info("place", "stopped after {} ms: the parts are kept", took());
            return out;
        }
        if (watch && watch->in_line()) {
            out.why = IN_LINE;
            klog::info("place", "waits for its turn after {} ms: the parts are kept", took());
            return out;
        }
        if (wrong) {
            out.why = install::Source::WRONG_BYTES;
            klog::warn("place", "a chunk is not what the server listed, after {} ms: the {} bytes before it are kept", took(), state.received);
            return out;
        }
        out.why = why_of(done.error());
        klog::warn("place", "failed after {} ms: {}", took(), out.why);
        if (done.error().category() == lantern::Category::integrity) {
            klog::warn("place", "checksum mismatch: the parts are deleted");
            drop_parts(plan, sd_root);
        }
        return out;
    }
    // The whole file matched: each part is the size planned, read back from
    // the card and checked again, then renamed.
    for (const PlaceFile& p : plan)
        if (size_of(parts(p)) != p.size) {
            out.why = "the file is not the size the server announced";
            klog::warn("place", "{}: {}", out.why, p.path);
            drop_parts(plan, sd_root);
            return out;
        }
    lantern::Sha256::State back;
    const auto tick = [&]() {
        if (progress) progress(request.size);
    };
    if (!hash_prefix(plan, parts, request.size, &back, stop, tick) || !matches(back, *digest)) {
        if (stop && stop->load()) {
            out.stopped = true;
            klog::info("place", "stopped while reading back: the parts are kept");
            return out;
        }
        out.why = "what was read back from the SD card is not what was downloaded";
        klog::warn("place", "{}: the parts are deleted", out.why);
        drop_parts(plan, sd_root);
        return out;
    }
    klog::debug("place", "read back from the card: SHA-256 matches");
    if (staged) {
        out.ok = true;
        out.files = plan;
        klog::info("place", "fetched and checked in {} ms, kept as parts", took());
        return out;
    }
    // Looked at again: the download may have taken hours.
    if (taken(plan, sd_root, ours)) {
        out.why = "a file of this name is already in the folder and Pulka did not put it there: move or rename it, then try again";
        klog::warn("place", "{}", out.why);
        return out;
    }
    if (!name_parts(plan, sd_root, &out.why)) {
        klog::warn("place", "{}", out.why);
        return out;
    }
    out.ok = true;
    out.files = plan;
    klog::info("place", "placed {} file(s) in {} ms, SHA-256 checked", plan.size(), took());
    return out;
}

bool PlacedBook::load(const std::string& path)
{
    records.clear();
    kept.clear();
    newer = false;
    std::string text;
    if (!paths::read_file(path, text)) {
        klog::debug("place", "book: none yet");
        return true;
    }
    const auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("schema") || !doc["schema"].is_number_integer()) {
        klog::warn("place", "book: placed.json unreadable ({} bytes)", text.size());
        return false;
    }
    if (doc["schema"].get<int>() > SCHEMA) {
        klog::warn("place", "book: schema {} is newer than {}, left alone", doc["schema"].get<int>(), SCHEMA);
        newer = true;
        return true;
    }
    nlohmann::json extra = nlohmann::json::object();
    for (const auto& [k, v] : doc.items())
        if (k != "schema" && k != "placed") extra[k] = v;
    if (!extra.empty()) kept = extra.dump();
    if (!doc.contains("placed") || !doc["placed"].is_array()) return true;
    for (const auto& r : doc["placed"]) {
        if (!r.is_object() || !r.contains("app_id") || !r["app_id"].is_string() || records.size() >= MAX_RECORDS) continue;
        PlacedRecord rec;
        rec.app_id = r["app_id"].get<std::string>();
        rec.version_code = r.value("version_code", int64_t(0));
        rec.name = r.value("name", std::string());
        rec.server_uid = r.value("server", std::string());
        rec.size = r.value("size", uint64_t(0));
        if (r.contains("files") && r["files"].is_array())
            for (const auto& f : r["files"])
                if (f.is_string() && rec.files.size() < MAX_FILES) rec.files.push_back(f.get<std::string>());
        nlohmann::json other = nlohmann::json::object();
        for (const auto& [k, v] : r.items())
            if (k != "app_id" && k != "version_code" && k != "name" && k != "server" && k != "size" && k != "files") other[k] = v;
        if (!other.empty()) rec.kept = other.dump();
        klog::verbose("place", "book: {} v{} ({} files)", rec.app_id, rec.version_code, rec.files.size());
        if (!rec.app_id.empty()) records[rec.app_id] = std::move(rec);
    }
    klog::debug("place", "book: {} placed record(s) read", records.size());
    return true;
}

bool PlacedBook::save(const std::string& path) const
{
    if (newer) {
        klog::warn("place", "book: save refused, the file is from a newer schema");
        return false;
    }
    nlohmann::json list = nlohmann::json::array();
    for (const auto& [id, r] : records) {
        nlohmann::json j = nlohmann::json::object();
        if (!r.kept.empty()) {
            const auto other = nlohmann::json::parse(r.kept, nullptr, false);
            if (other.is_object()) j = other;
        }
        j["app_id"] = r.app_id;
        j["version_code"] = r.version_code;
        j["name"] = r.name;
        j["server"] = r.server_uid;
        j["size"] = r.size;
        j["files"] = r.files;
        list.push_back(std::move(j));
    }
    nlohmann::json doc = nlohmann::json::object();
    if (!kept.empty()) {
        const auto other = nlohmann::json::parse(kept, nullptr, false);
        if (other.is_object()) doc = other;
    }
    doc["schema"] = SCHEMA;
    doc["placed"] = list;
    const bool ok = paths::atomic_write(path, doc.dump(1));
    if (ok) klog::debug("place", "book: saved {} record(s)", records.size());
    else klog::warn("place", "book: save failed");
    return ok;
}

const PlacedRecord* PlacedBook::find(const std::string& app_id) const
{
    const auto it = records.find(app_id);
    return it == records.end() ? nullptr : &it->second;
}

void PlacedBook::put(const PlacedRecord& record)
{
    if (records.size() < MAX_RECORDS || records.count(record.app_id)) {
        PlacedRecord copy = record;
        if (const auto old = records.find(record.app_id); old != records.end() && copy.kept.empty()) copy.kept = old->second.kept;
        records[record.app_id] = std::move(copy);
    } else {
        klog::warn("place", "book: record dropped, {} entries is the limit", MAX_RECORDS);
    }
}

void PlacedBook::erase(const std::string& app_id)
{
    records.erase(app_id);
}

std::set<std::string> PlacedBook::files() const
{
    std::set<std::string> out;
    for (const auto& [id, r] : records)
        for (const std::string& f : r.files) out.insert(lower(f));
    return out;
}

std::map<std::string, int64_t> PlacedBook::versions() const
{
    std::map<std::string, int64_t> out;
    for (const auto& [id, r] : records) out[id] = r.version_code;
    return out;
}

namespace
{
// Whether a path reads as a package Pulka placed (`x.nup`, `x.nsp.001`, `x.nup/00`), whatever its folder.
bool package_path(const std::string& path)
{
    const std::string p = lower(path);
    if (p.find("/../") != std::string::npos) return false;
    for (const char* ext : { ".nup", ".nsp", ".nsz", ".xci", ".xcz" }) {
        const size_t at = p.rfind(ext);
        if (at == std::string::npos) continue;
        const std::string rest = p.substr(at + 4);
        if (rest.empty() || (rest.size() > 1 && (rest[0] == '.' || rest[0] == '/') && part_leaf(rest.substr(1)))) return true;
    }
    return false;
}

// The files of `old` that are not in `keep`, deleted; the paths that stay.
std::vector<std::string> delete_files(const std::vector<std::string>& files, const std::set<std::string>& keep,
                                      const std::string& sd_root)
{
    std::vector<std::string> left;
    for (const std::string& f : files) {
        // The card takes no notice of case: a name kept under another spelling is the same file.
        if (keep.count(lower(f))) continue;
        if (!safe_path(f)) {
            // Placed under a folder chosen before: still listed, and said, rather than forgotten.
            klog::warn("place", "a path of the book is outside {}: not touched", s_deposit);
            if (package_path(f) && exists(absolute(sd_root, f))) left.push_back(f);
            continue;
        }
        const std::string abs = absolute(sd_root, f);
        if (std::remove(abs.c_str()) != 0 && exists(abs)) {
            klog::warn("place", "{} could not be deleted", f);
            left.push_back(f);
        } else {
            klog::debug("place", "deleted {}", f);
        }
        std::remove((abs + PART).c_str());
        // The folder of a file's parts goes with its last one (rmdir leaves one that is not empty).
        if (part_leaf(leaf_of(f))) ::rmdir(parent_of(abs).c_str());
    }
    return left;
}
}   // namespace

std::string commit_placed(const std::string& book_path, const std::string& sd_root, const PlacedRecord& fresh)
{
    PlacedBook book;
    if (!book.load(book_path)) {
        // Unreadable: the file is set aside rather than overwritten by a guess.
        paths::put_aside(book_path);
        klog::warn("place", "placed.json was unreadable and is set aside");
        book = PlacedBook();
    }
    if (book.newer) return "placed.json was written by a newer Pulka and is left alone";
    const PlacedRecord* old = book.find(fresh.app_id);
    PlacedRecord        both = fresh;
    std::vector<std::string> older;
    if (old) {
        older = old->files;
        for (const std::string& f : old->files)
            if (std::ranges::none_of(both.files, [&](const std::string& b) { return lower(b) == lower(f); }))
                both.files.push_back(f);
    }
    // Both listed first, so a cut between the two writes leaves nothing unlisted.
    book.put(both);
    if (!book.save(book_path)) return "placed.json could not be written";
    std::set<std::string> keep;
    for (const std::string& f : fresh.files) keep.insert(lower(f));
    std::vector<std::string>    left = delete_files(older, keep, sd_root);
    PlacedRecord                final_rec = fresh;
    final_rec.files.insert(final_rec.files.end(), left.begin(), left.end());   // what stays is still listed
    book.put(final_rec);
    if (!book.save(book_path)) return "placed.json could not be written";
    if (old) klog::info("place", "an older version replaced: {} file(s) deleted, {} left", older.size() - left.size(), left.size());
    return {};
}

std::vector<std::string> remove_placed(const std::string& book_path, const std::string& sd_root, const std::string& app_id,
                                       std::string* why)
{
    PlacedBook book;
    if (!book.load(book_path) || book.newer) {
        *why = book.newer ? "placed.json was written by a newer Pulka and is left alone" : "placed.json could not be read";
        return {};
    }
    const PlacedRecord* r = book.find(app_id);
    if (!r) {
        klog::debug("place", "remove: {} is not in the book", app_id);
        return {};
    }
    klog::info("place", "remove {}: {} file(s)", app_id, r->files.size());
    PlacedRecord copy = *r;
    auto         left = delete_files(copy.files, {}, sd_root);
    if (left.empty()) book.erase(app_id);
    else {
        copy.files = left;
        book.put(copy);
    }
    if (!book.save(book_path)) *why = "placed.json could not be written";
    return left;
}

}   // namespace lantern_app
