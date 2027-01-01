// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/services.hpp"
#include "lantern_app/why.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <format>
#include <map>
#include <sys/stat.h>

#include "lantern_app/catalog_map.hpp"
#include "lantern_app/file_sink.hpp"
#include "lantern_kit/platform.hpp"
#include "library/catalog.hpp"
#include "library/server_reason.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
// A maintenance is no failure: the journal says it as the rest of what goes on.
void not_done(const char* what, const std::string& why)
{
    if (library::in_maintenance(why)) klog::info("lantern", "{}: the server is in maintenance", what);
    else klog::warn("lantern", "{}: {}", what, why);
}

constexpr uint64_t MAX_UPLOAD = 256u << 20;   // an archive sent from memory: 256 MiB at most

// A client signed in to the server, with the platform it runs on.
struct Link
{
    explicit Link(const lantern_kit::Server& server) : connected(connect(server, platform.env(), platform.store())) {}
    Platform  platform;
    Connected connected;
    lantern::Client* client() { return connected.client ? &*connected.client : nullptr; }
};

std::unique_ptr<Link> open(const lantern_kit::Server& server, lantern::Family family, std::string* why)
{
    klog::debug("lantern", "service link: open family {}", (int)family);
    auto link = std::make_unique<Link>(server);
    // A suspended access keeps a client for its messages alone: nothing else is asked with it.
    if (link->connected.status != Status::Ok || !link->client()) {
        *why = link->connected.why;
        klog::warn("lantern", "service link: not connected: {}", *why);
        return nullptr;
    }
    if (link->client()->offers(family) == 0) {
        *why = "this server does not offer it";
        klog::warn("lantern", "service link: family {} not offered", (int)family);
        return nullptr;
    }
    return link;
}

std::string hex_id(uint64_t id) { return std::format("{:016X}", id); }

bool parse_id(const std::string& text, uint64_t* out)
{
    if (text.size() != 16) return false;
    uint64_t v = 0;
    for (const char c : text) {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return false;
        v = v << 4 | (uint64_t)d;
    }
    *out = v;
    return true;
}

std::string hex_of(const lantern::Digest& d)
{
    const auto h = lantern::to_hex(d);
    return std::string(h.data(), h.size());
}

uint64_t size_of(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 ? (uint64_t)st.st_size : 0;
}

library::SaveBackup backup_of(const lantern::Save& s)
{
    library::SaveBackup b;
    parse_id(std::string(s.title_id), &b.title_id);
    b.save_id    = std::string(s.save_id);
    b.note       = library::display_text(std::string(s.note), library::MAX_NOTE);
    b.created_at = std::string(s.created);
    b.created    = library::posix_time(b.created_at);
    b.size       = s.size;
    b.sha256     = hex_of(s.sha256);
    if (s.game_version_code) b.game_version = *s.game_version_code;
    b.profile    = library::display_text(std::string(s.profile), 64);
    b.encrypted  = s.encryption.has_value();
    return b;
}

lantern::Save save_of(const library::SaveBackup& b)
{
    lantern::Save s;
    s.platform = "switch";
    s.title_id = hex_id(b.title_id);
    s.save_id  = b.save_id;
    s.size     = b.size;
    if (const auto d = lantern::digest_from_hex(b.sha256)) s.sha256 = *d;
    return s;
}
}   // namespace

bool list_cheats(const lantern_kit::Server& server, uint64_t title_id, std::vector<library::Cheat>* out, std::string* why)
{
    klog::debug("lantern", "cheats: list for {}", title_id ? hex_id(title_id) : std::string("all titles"));
    auto link = open(server, lantern::Family::cheats, why);
    if (!link) return false;
    const std::string id = title_id ? hex_id(title_id) : "";
    lantern::CheatsQuery query;
    query.title_id = id;
    const auto sets = link->client()->cheats(query);
    if (!sets || !*sets) {
        *why = sets ? "the server lists its cheats in a newer version than this one reads" : why_of(sets.error());
        not_done("cheats: list failed", *why);
        return false;
    }
    out->clear();
    size_t skipped = 0;
    for (const lantern::CheatSet& c : (*sets)->cheats) {
        library::Cheat cheat;
        if (!parse_id(std::string(c.title_id), &cheat.title_id)) {
            skipped++;
            continue;
        }
        cheat.build_id = library::normal_build_id(std::string(c.build_id));
        if (cheat.build_id.empty()) {
            skipped++;
            continue;
        }
        cheat.note   = library::display_text(std::string(c.note), 160);
        cheat.id     = std::string(c.id);
        cheat.sha256 = hex_of(c.sha256);
        cheat.size   = c.size;
        out->push_back(std::move(cheat));
        if (out->size() >= 20000) break;
    }
    klog::debug("lantern", "cheats: {} listed, {} skipped (bad id or build)", out->size(), skipped);
    return true;
}

bool fetch_cheat(const lantern_kit::Server& server, const library::Cheat& cheat, std::string* text, std::string* why)
{
    klog::debug("lantern", "cheat: fetch {} for {:016X} ({} bytes)", cheat.id, cheat.title_id, cheat.size);
    auto link = open(server, lantern::Family::cheats, why);
    if (!link) return false;
    if (cheat.size > library::MAX_CHEAT_BYTES) {
        *why = "this cheat file is too big";
        klog::warn("lantern", "cheat: refused, {} bytes over the {} limit", cheat.size, library::MAX_CHEAT_BYTES);
        return false;
    }
    lantern::CheatSet set;
    set.id       = cheat.id;
    set.platform = "switch";
    set.title_id = hex_id(cheat.title_id);
    set.build_id = cheat.build_id;
    set.size     = cheat.size;
    if (const auto d = lantern::digest_from_hex(cheat.sha256)) set.sha256 = *d;
    const auto got = link->client()->cheat_text(set);
    if (!got) {
        *why = why_of(got.error());
        not_done("cheat: fetch failed", *why);
        return false;
    }
    text->assign(got->data(), got->size());
    klog::debug("lantern", "cheat: {} bytes received", text->size());
    return true;
}

bool list_saves(const lantern_kit::Server& server, std::vector<library::SaveBackup>* out, std::string* why)
{
    klog::debug("lantern", "saves: list");
    auto link = open(server, lantern::Family::saves, why);
    if (!link) return false;
    const auto saves = link->client()->saves();
    if (!saves || !*saves) {
        *why = saves ? "the server lists its saves in a newer version than this one reads" : why_of(saves.error());
        not_done("saves: list failed", *why);
        return false;
    }
    out->clear();
    for (const lantern::Save& s : (*saves)->saves) {
        library::SaveBackup b = backup_of(s);
        if (!b.title_id) continue;
        out->push_back(std::move(b));
        if (out->size() >= 20000) break;
    }
    // The newest backup of each game is the latest.
    std::map<uint64_t, size_t> newest;
    for (size_t i = 0; i < out->size(); i++) {
        const auto it = newest.find((*out)[i].title_id);
        if (it == newest.end() || (*out)[i].created > (*out)[it->second].created) newest[(*out)[i].title_id] = i;
    }
    for (const auto& [id, i] : newest) (*out)[i].latest = true;
    klog::debug("lantern", "saves: {} backups for {} games", out->size(), newest.size());
    return true;
}

bool upload_save(const lantern_kit::Server& server, uint64_t title_id, const std::string& zip_path, const std::string& note,
                 uint32_t game_version, const std::string& profile, const std::function<void(uint64_t, uint64_t)>& progress, const std::atomic<bool>* cancel, std::string* why,
                 const std::function<bool(const lantern::Client&)>& may_send)
{
    const uint64_t total = size_of(zip_path);
    klog::info("lantern", "save upload: {:016X}, {} bytes, game version {}", title_id, total, game_version);
    if (total == 0 || total > MAX_UPLOAD) {
        *why = "the archive is empty or too big to send";
        klog::warn("lantern", "save upload: {} ({} bytes)", *why, total);
        return false;
    }
    std::vector<std::byte> bytes((size_t)total);
    FILE* f = std::fopen(zip_path.c_str(), "rb");
    if (!f || std::fread(bytes.data(), 1, bytes.size(), f) != bytes.size()) {
        if (f) std::fclose(f);
        *why = "the archive could not be read";
        klog::warn("lantern", "save upload: {}", *why);
        return false;
    }
    std::fclose(f);
    if (cancel && cancel->load()) {
        klog::info("lantern", "save upload: cancelled before sending");
        return false;
    }
    auto link = open(server, lantern::Family::saves, why);
    if (!link) return false;
    // Agreed to before this, and asked before every save sent (L-5.12-3).
    if (!may_send(*link->client())) {
        *why = library::SAVES_CLOSED;
        klog::info("lantern", "save upload: the server takes no new saves");
        return false;
    }
    progress(0, total);
    lantern::SaveInfo info;
    info.kind = "account";
    info.note = note;
    if (game_version != 0) info.game_version_code = game_version;
    const std::string shown = library::display_text(profile, 64);   // 64 bytes at most (§ 9.1)
    info.profile = shown;
    const std::string id = hex_id(title_id);
    const auto t0   = std::chrono::steady_clock::now();
    const auto sent = link->client()->upload_save(id, bytes, info);
    if (!sent) {
        *why = why_of(sent.error());
        not_done("save upload: failed", *why);
        return false;
    }
    progress(total, total);
    klog::info("lantern", "save upload: done, {} bytes in {} ms", total,
               (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return true;
}

bool download_save(const lantern_kit::Server& server, const library::SaveBackup& backup, const std::string& zip_path,
                   const std::function<void(uint64_t, uint64_t)>& progress, const std::atomic<bool>* cancel, std::string* why)
{
    klog::info("lantern", "save download: {:016X}, {} bytes", backup.title_id, backup.size);
    auto link = open(server, lantern::Family::saves, why);
    if (!link) return false;
    FILE* f = open_private(zip_path, false);
    if (!f) {
        *why = "the file could not be written";
        klog::warn("lantern", "save download: {}", *why);
        return false;
    }
    const uint64_t total = backup.size;
    FileSink       sink(f, cancel, [&](uint64_t n) { progress(n, total); }, 0);
    lantern::DownloadState state;
    const auto done = link->client()->download_save(save_of(backup), state, sink);
    std::fclose(f);
    if (!done) {
        std::remove(zip_path.c_str());
        *why = why_of(done.error());
        not_done("save download: failed", *why);
        return false;
    }
    klog::info("lantern", "save download: done");
    return true;
}

bool delete_save(const lantern_kit::Server& server, const library::SaveBackup& backup, std::string* why)
{
    klog::info("lantern", "save delete: {:016X}", backup.title_id);
    auto link = open(server, lantern::Family::saves, why);
    if (!link) return false;
    const auto gone = link->client()->delete_save(save_of(backup));
    if (!gone) {
        *why = why_of(gone.error());
        not_done("save delete: failed", *why);
        return false;
    }
    klog::debug("lantern", "save delete: done");
    return true;
}

bool list_requests(const lantern_kit::Server& server, std::vector<library::TitleRequest>* out, std::string* why)
{
    klog::debug("lantern", "requests: list");
    auto link = open(server, lantern::Family::requests, why);
    if (!link) return false;
    const auto list = link->client()->requests();
    if (!list || !*list) {
        *why = list ? "the server lists its requests in a newer version than this one reads" : why_of(list.error());
        not_done("requests: list failed", *why);
        return false;
    }
    out->clear();
    for (const lantern::TitleRequest& r : (*list)->requests) {
        out->push_back(title_request(r));
        klog::verbose("lantern", "requests: {:016X} is {}, {} byte(s) of reason", out->back().title_id, out->back().status,
                      out->back().reason.size());
        if (out->size() >= 20000) break;
    }
    klog::debug("lantern", "requests: {} listed", out->size());
    return true;
}

bool request_title(const lantern_kit::Server& server, uint64_t title_id, std::string* message, std::string* why)
{
    klog::info("lantern", "request title: {:016X}", title_id);
    auto link = open(server, lantern::Family::requests, why);
    if (!link) return false;
    lantern::RequestCreate request;
    request.platform = "switch";
    request.title_id = hex_id(title_id);
    const auto made = link->client()->request_title(request);
    if (!made) {
        *why = why_of(made.error());
        not_done("request title: failed", *why);
        return false;
    }
    klog::debug("lantern", "request title: accepted");
    message->clear();
    return true;
}

}   // namespace lantern_app
