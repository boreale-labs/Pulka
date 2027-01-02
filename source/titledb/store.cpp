// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "titledb/store.hpp"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "titledb/list.hpp"
#include "titledb/manifest.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace titledb
{
namespace
{
constexpr size_t MAX_MANIFEST = 64u << 10;

uint64_t size_of(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) ? (uint64_t)st.st_size : 0;
}

std::string hash_of(const std::string& path)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return "";
    Sha256               h;
    std::vector<uint8_t> buf(1u << 20);
    size_t               n = 0;
    while ((n = std::fread(buf.data(), 1, buf.size(), f)) > 0) h.update(std::span(buf).first(n));
    const bool failed = std::ferror(f) != 0;
    std::fclose(f);
    return failed ? "" : h.hex();
}

// A pack's file name: what it is and its hash.
std::string file_name(const char* kind, const PackFile& p)
{
    return std::string(kind) + "-" + p.sha256.substr(0, 16) + ".pack";
}

// The pack fetched into `dir` unless it is there; false (why set) when it
// does not arrive whole and as its hash says.
bool fetch(const char* kind, const PackFile& p, const std::string& dir, const Net& net,
           const std::function<void(uint64_t)>& moved, std::string* why)
{
    const std::string path = dir + "/" + file_name(kind, p);
    if (size_of(path) == p.size) {
        klog::debug("titledb", "{} pack: already on disk ({} bytes)", kind, p.size);
        return true;
    }
    const auto t0 = std::chrono::steady_clock::now();
    const std::string part = path + ".part";
    uint64_t          have = size_of(part);
    if (have >= p.size) {
        std::remove(part.c_str());
        have = 0;
    }
    klog::info("titledb", "{} pack: fetching {} bytes from {} ({} already there)", kind, p.size, klog::url_label(p.url), have);
    std::string w;
    if (!net.file(p.url, part, p.size, have, moved, &w)) {
        if (why) *why = std::string(kind) + " pack: " + (w.empty() ? "not fetched" : w);
        klog::warn("titledb", "{} pack: fetch failed after {} ms: {}", kind, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(), w.empty() ? "not fetched" : w);
        return false;
    }
    if (size_of(part) != p.size || hash_of(part) != p.sha256) {
        klog::warn("titledb", "{} pack: checksum or size differs from the manifest ({} of {} bytes), discarded", kind, size_of(part),
                   p.size);
        std::remove(part.c_str());
        if (why) *why = std::string(kind) + " pack: its SHA-256 differs from the manifest's";
        return false;
    }
    std::remove(path.c_str());
    if (std::rename(part.c_str(), path.c_str()) != 0) {
        klog::warn("titledb", "{} pack: rename failed (errno {})", kind, errno);
        if (why) *why = std::string(kind) + " pack: cannot be put in place";
        return false;
    }
    klog::info("titledb", "{} pack: fetched and verified, {} bytes in {} ms", kind, p.size, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return true;
}

bool write_state(const std::string& dir, const State& st, std::string* why)
{
    nlohmann::json j;
    j["schema"] = STATE_SCHEMA;
    j["url"] = st.url;
    j["version"] = st.version;
    j["titles"] = st.titles;
    j["icons"] = st.icons;
    j["count"] = st.count;
    j["list"] = st.list;
    const bool ok = paths::atomic_write(dir + "/state.json", j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n", why);
    klog::debug("titledb", "state written: ok={}, version {}, {} titles", ok, st.version.substr(0, 16), st.count);
    return ok;
}

// A title list's source: its titles pack written from it, named after the
// list's hash (the same list: nothing written again).
Outcome from_list(const std::string& url, const std::string& dir, const std::string& hash16,
                  const std::vector<ListEntry>& entries, std::string* why)
{
    if (!paths::ensure_dir(dir)) {
        if (why) *why = "its folder cannot be made";
        klog::warn("titledb", "list source: its folder cannot be made");
        return Outcome::Failed;
    }
    State next;
    next.url = url;
    next.version = hash16;
    next.titles = "titles-" + next.version + ".pack";
    next.list = true;
    next.count = entries.size();
    State now;
    if (read_state(dir, &now) && now.version == next.version && now.titles == next.titles && size_of(dir + "/" + now.titles) > 0) {
        klog::info("titledb", "list source: already current ({} titles)", entries.size());
        return Outcome::Current;
    }
    std::string w;
    if (!paths::atomic_write(dir + "/" + next.titles, titles_pack_of(entries), &w)) {
        if (why) *why = "titles pack: " + w;
        klog::warn("titledb", "list source: pack not written: {}", w);
        return Outcome::Failed;
    }
    if (!write_state(dir, next, &w)) {
        if (why) *why = "state: " + w;
        klog::warn("titledb", "list source: state not written: {}", w);
        return Outcome::Failed;
    }
    prune(dir, true);
    klog::info("titledb", "list source: updated, {} titles", entries.size());
    return Outcome::Updated;
}
}   // namespace

bool read_state(const std::string& dir, State* out)
{
    std::string text;
    if (!paths::read_file(dir + "/state.json", text)) {
        klog::verbose("titledb", "state: none in the source folder");
        return false;
    }
    nlohmann::json j;
    if (!json_util::parse(text, &j) || !j.is_object()) {
        klog::warn("titledb", "state: state.json unreadable ({} bytes)", text.size());
        return false;
    }
    if (json_util::integer_or(j, "schema", 1) != STATE_SCHEMA) {
        klog::warn("titledb", "state: schema {} not read (this build reads {})", json_util::integer_or(j, "schema", 1),
                   (long long)STATE_SCHEMA);
        return false;
    }
    *out = {};
    out->url = json_util::string_at(j, "url");
    out->version = json_util::string_at(j, "version");
    out->titles = json_util::string_at(j, "titles");
    out->icons = json_util::string_at(j, "icons");
    out->count = (size_t)json_util::integer_or(j, "count");
    out->list = json_util::flag_at(j, "list");
    // Names in the folder only.
    for (const std::string* n : { &out->titles, &out->icons })
        if (n->find('/') != std::string::npos || n->find("..") != std::string::npos) return false;
    return !out->titles.empty();
}

std::string source_dir(const std::string& root, const std::string& url)
{
    Sha256 h;
    h.update(url);
    return root + "/" + h.hex().substr(0, 16);
}

Outcome update(const std::string& url, const std::string& dir, const Net& net,
               const std::function<void(uint64_t, uint64_t)>& progress, std::string* why)
{
    const auto t0 = std::chrono::steady_clock::now();
    klog::info("titledb", "update: source {}", klog::url_label(url));
    // The source to a file first: a title list is tens of MB, never held whole.
    if (!paths::ensure_dir(dir)) {
        if (why) *why = "its folder cannot be made";
        klog::warn("titledb", "update: its folder cannot be made");
        return Outcome::Failed;
    }
    const std::string got = dir + "/source.part";
    std::string       w;
    const bool        fetched = net.save(url, got, MAX_TEXT, progress, &w);
    const uint64_t    got_size = size_of(got);
    klog::debug("titledb", "update: source fetched={} {} bytes in {} ms", fetched, got_size, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    std::string       text;
    if (!fetched || !got_size || (got_size <= MAX_MANIFEST && !paths::read_file(got, text))) {
        std::remove(got.c_str());
        if (why) *why = "manifest: " + (w.empty() ? "not fetched" : w);
        klog::warn("titledb", "update: source not fetched: {}", w.empty() ? "not fetched" : w);
        return Outcome::Failed;
    }
    Manifest m;
    if (got_size > MAX_MANIFEST || !parse_manifest(text, url, &m, &w)) {
        // Not a manifest: a title list, perhaps, read as it streams.
        klog::debug("titledb", "update: not a manifest ({}), trying a title list", got_size > MAX_MANIFEST ? "too large" : w);
        std::string            list_why;
        std::vector<ListEntry> entries;
        std::ifstream          in(got, std::ios::binary);
        const bool             listed = parse_title_list(in, &entries, &list_why);
        in.close();
        const std::string hash = listed ? hash_of(got) : "";
        std::remove(got.c_str());
        if (listed && !hash.empty()) return from_list(url, dir, hash.substr(0, 16), entries, why);
        if (why) *why = "manifest: " + (got_size > MAX_MANIFEST ? std::string("too large") : w);
        klog::warn("titledb", "update: neither a manifest nor a title list ({})", list_why);
        return Outcome::Failed;
    }
    std::remove(got.c_str());
    if (!paths::ensure_dir(dir)) {
        if (why) *why = "its folder cannot be made";
        klog::warn("titledb", "update: its folder cannot be made");
        return Outcome::Failed;
    }
    State next;
    next.url = url;
    next.version = m.version;
    next.titles = file_name("titles", m.titles);
    next.icons = m.icons.known() ? file_name("icons", m.icons) : "";
    State      now;
    const bool had = read_state(dir, &now);
    if (had && now.version == next.version && now.titles == next.titles && now.icons == next.icons &&
        size_of(dir + "/" + now.titles) == m.titles.size && (!m.icons.known() || size_of(dir + "/" + now.icons) == m.icons.size)) {
        klog::info("titledb", "update: already current (version {})", m.version);
        return Outcome::Current;
    }
    klog::debug("titledb", "update: version {} -> {}", had ? now.version : std::string("none"), m.version);

    // What is left to fetch, and room for it.
    uint64_t total = 0;
    for (const auto& [kind, p] : { std::pair<const char*, const PackFile*>{ "titles", &m.titles }, { "icons", &m.icons } })
        if (p->known() && size_of(dir + "/" + file_name(kind, *p)) != p->size) {
            const uint64_t part = size_of(dir + "/" + file_name(kind, *p) + ".part");
            total += p->size - (part < p->size ? part : 0);
        }
    klog::debug("titledb", "update: {} bytes to fetch", total);
    if (net.free_space && total && net.free_space() < total + (8u << 20)) {
        if (why) *why = "not enough free space";
        klog::warn("titledb", "update: not enough free space for {} bytes", total);
        return Outcome::Failed;
    }
    uint64_t done = 0, base = 0;
    auto     moved = [&](uint64_t at) {
        done = base + at;
        if (progress) progress(done < total ? done : total, total);
    };
    for (const auto& [kind, p] : { std::pair<const char*, const PackFile*>{ "titles", &m.titles }, { "icons", &m.icons } }) {
        if (!p->known()) continue;
        if (!fetch(kind, *p, dir, net, moved, why)) return Outcome::Failed;
        base = done;
    }
    // The titles pack read, to be sure it is one, and its count kept.
    TitlePack t;
    if (!t.open(dir + "/" + next.titles, &w)) {
        if (why) *why = "titles pack: " + w;
        klog::warn("titledb", "update: the fetched titles pack does not open: {}", w);
        std::remove((dir + "/" + next.titles).c_str());
        return Outcome::Failed;
    }
    next.count = t.count();
    // The icons pack too, before the state names it and the old one goes.
    IconPack icons;
    if (!next.icons.empty() && !icons.open(dir + "/" + next.icons, &w)) {
        if (why) *why = "icons pack: " + w;
        klog::warn("titledb", "update: the fetched icons pack does not open: {}", w);
        std::remove((dir + "/" + next.icons).c_str());
        return Outcome::Failed;
    }
    if (!write_state(dir, next, &w)) {
        if (why) *why = "state: " + w;
        klog::warn("titledb", "update: state not written: {}", w);
        return Outcome::Failed;
    }
    prune(dir, true);
    klog::info("titledb", "update: done, version {}, {} titles in {} ms", next.version, next.count, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return Outcome::Updated;
}

void prune(const std::string& dir, bool parts)
{
    State s;
    const bool has = read_state(dir, &s);
    for (const std::string& name : paths::list_files(dir, "")) {
        if (!name.ends_with(".pack") && !name.ends_with(".pack.part")) continue;
        if (name.ends_with(".pack.part") && !parts) continue;
        if (has && (name == s.titles || name == s.icons)) continue;
        klog::debug("titledb", "prune: {} removed", name);
        std::remove((dir + "/" + name).c_str());
    }
}

bool remove_source(const std::string& dir)
{
    for (const std::string& name : paths::list_files(dir, ""))
        if (name[0] != '.') std::remove((dir + "/" + name).c_str());
    const bool gone = ::rmdir(dir.c_str()) == 0;
    klog::info("titledb", "source folder removed: {}", gone);
    return gone;
}

void Database::open(const std::vector<std::string>& dirs)
{
    const auto t0 = std::chrono::steady_clock::now();
    this->list.clear();
    this->skipped.clear();
    {
        const std::lock_guard<std::mutex> g(this->titles_lock);
        this->titles.clear();
    }
    for (const std::string& dir : dirs) {
        Source s;
        if (!read_state(dir, &s.state)) {
            klog::debug("titledb", "database: a source folder has no readable state, passed");
            continue;
        }
        std::string why;
        s.titles = std::make_unique<TitlePack>();
        if (!s.titles->open(dir + "/" + s.state.titles, &why)) {
            this->skipped.push_back(s.state.url + ": " + why);
            klog::warn("titledb", "database: source {} skipped: {}", klog::url_label(s.state.url), why);
            continue;
        }
        if (!s.state.icons.empty()) {
            s.icons = std::make_unique<IconPack>();
            if (!s.icons->open(dir + "/" + s.state.icons, &why)) {
                klog::warn("titledb", "database: icons of {} dropped: {}", klog::url_label(s.state.url), why);
                s.icons.reset();
            }
        }
        this->list.push_back(std::move(s));
    }
    klog::info("titledb", "database opened: {} of {} sources, {} skipped, {} ms", this->list.size(), dirs.size(),
               this->skipped.size(), (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
}

size_t Database::kept() const
{
    const std::lock_guard<std::mutex> g(this->titles_lock);
    return this->titles.size();
}

std::optional<Title> Database::title(uint64_t id) const
{
    {
        const std::lock_guard<std::mutex> g(this->titles_lock);
        if (const auto it = this->titles.find(id); it != this->titles.end()) return it->second;
    }
    std::optional<Title>              t = this->read_title(id);
    const std::lock_guard<std::mutex> g(this->titles_lock);
    if (this->titles.size() < KEPT) this->titles.emplace(id, t);
    return t;
}

std::optional<Title> Database::read_title(uint64_t id) const
{
    std::optional<Title> other;
    for (const Source& s : this->list) {
        auto t = s.titles->find(id);
        if (!t) continue;
        if (!t->name.empty()) return t;
        if (!other) other = std::move(t);
    }
    return other;
}

std::vector<uint64_t> Database::released(uint32_t from, uint32_t to, size_t max) const
{
    std::vector<uint64_t> out;
    for (const Source& s : this->list) s.titles->released(from, to, max, &out);
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    if (out.size() > max) out.resize(max);
    klog::debug("titledb", "database released {}..{}: {} games from {} sources", from, to, out.size(), this->list.size());
    return out;
}

bool Database::icon(uint64_t id, std::vector<uint8_t>* bytes, std::string* ext) const
{
    for (const Source& s : this->list)
        if (s.icons && s.icons->find(id, bytes, ext)) return true;
    return false;
}

}   // namespace titledb
