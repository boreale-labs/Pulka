// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/kept_catalogue.hpp"

#include <algorithm>
#include <cstdio>
#include <dirent.h>
#include <limits>
#include <map>
#include <mutex>
#include <utility>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace lantern_app
{
namespace
{
using json = nlohmann::json;

constexpr const char* SUFFIX = ".json";
constexpr int64_t     PERMIT_SCHEMA = 1;   // lantern::KeptPermit's

using Permit = std::shared_ptr<const lantern::KeptPermit>;
std::mutex                    s_permits_lock;
std::map<std::string, Permit> s_permits;   // by server, as last read or written: null for one that has none

void know(const std::string& server_id, Permit permit)
{
    const std::lock_guard g(s_permits_lock);
    s_permits[server_id] = std::move(permit);
}

std::string folder() { return paths::cache_dir() + "/catalogues"; }

// A server's id is made by Pulka (new_server_id); a file name is made of nothing else.
bool plain_id(const std::string& id)
{
    return !id.empty() && id.size() <= 64 && std::ranges::all_of(id, [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_';
    });
}

int64_t schema_of(const json& j)
{
    const auto it = j.find("schema");
    return it != j.end() && it->is_number_integer() ? it->get<int64_t>() : 0;
}

// Read with care: a card's file may be damaged. A key left out has the value the structure starts with.
std::string text(const json& j, const char* key, size_t max = 2048)
{
    const auto it = j.find(key);
    if (it == j.end() || !it->is_string()) return "";
    const std::string& s = it->get_ref<const std::string&>();
    return s.size() > max ? "" : s;
}
template <typename T> T number(const json& j, const char* key)
{
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_unsigned()) return 0;
    const uint64_t n = it->get<uint64_t>();
    return n > (uint64_t)std::numeric_limits<T>::max() ? 0 : (T)n;
}
bool flag(const json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_boolean() && it->get<bool>();
}
std::vector<std::string> texts(const json& j, const char* key)
{
    std::vector<std::string> out;
    if (const auto it = j.find(key); it != j.end() && it->is_array())
        for (const json& s : *it)
            if (s.is_string() && out.size() < 64) out.push_back(s.get<std::string>());
    return out;
}
const json& list(const json& j, const char* key)
{
    static const json none = json::array();
    const auto        it = j.find(key);
    return it != j.end() && it->is_array() ? *it : none;
}

void put(json& j, const char* key, const std::string& s) { if (!s.empty()) j[key] = s; }
void put(json& j, const char* key, uint64_t n) { if (n) j[key] = n; }
void put(json& j, const char* key, const std::vector<std::string>& all) { if (!all.empty()) j[key] = all; }
void flagged(json& j, const char* key, bool on) { if (on) j[key] = true; }

json item_json(const library::Item& it)
{
    json j;
    put(j, "name", it.name);
    put(j, "url", it.url);
    put(j, "size", it.size);
    put(j, "title_id", it.title_id);
    if (it.has_version) j["version"] = it.version;
    put(j, "kind", (uint64_t)it.kind);
    put(j, "sha256", it.sha256);
    put(j, "icon", it.icon_url);
    put(j, "format", it.format);
    put(j, "version_name", it.version_name);
    put(j, "installed_size", it.installed_size);
    put(j, "min_system", it.min_system);
    flagged(j, "min_system_exact", it.min_system_exact);
    if (it.chunks) j["chunks"] = { { "url", it.chunks->url }, { "size", it.chunks->size }, { "sha256", it.chunks->sha256 } };
    return j;
}

library::Item item_from(const json& j)
{
    library::Item it;
    it.name = text(j, "name");
    it.url = text(j, "url");
    it.size = number<uint64_t>(j, "size");
    it.title_id = number<uint64_t>(j, "title_id");
    it.has_version = j.contains("version");
    it.version = number<uint32_t>(j, "version");
    it.kind = (library::Kind)std::min<uint64_t>(number<uint8_t>(j, "kind"), (uint64_t)library::Kind::Dlc);
    it.sha256 = text(j, "sha256", 64);
    it.icon_url = text(j, "icon");
    it.format = text(j, "format", 32);
    it.version_name = text(j, "version_name", 64);
    it.installed_size = number<uint64_t>(j, "installed_size");
    it.min_system = text(j, "min_system", 64);
    it.min_system_exact = flag(j, "min_system_exact");
    if (const auto c = j.find("chunks"); c != j.end() && c->is_object()) {
        library::ChunkList chunks{ text(*c, "url"), number<uint64_t>(*c, "size"), text(*c, "sha256", 64) };
        if (chunks.usable()) it.chunks = std::move(chunks);
    }
    // As when it was read off the server: a server's address or nothing.
    if (!library::web_address(it.url)) it.url.clear();
    if (!library::web_address(it.icon_url)) it.icon_url.clear();
    return it;
}

json facts_json(const ServerTitle& t)
{
    json j;
    put(j, "id", t.base);
    put(j, "name", t.facts.name);
    put(j, "publisher", t.facts.publisher);
    put(j, "developer", t.facts.developer);
    put(j, "released", t.facts.release_date);
    put(j, "genres", t.facts.categories);
    put(j, "languages", t.facts.languages);
    put(j, "rating", t.facts.rating);
    put(j, "players", (uint64_t)std::max(0, t.facts.players));
    flagged(j, "demo", t.facts.demo);
    put(j, "nsu_id", t.facts.nsu_id);
    return j;
}

// An address from the card, a server's or nothing.
std::string address_of(const json& j, const char* key)
{
    std::string url = text(j, key, 4096);
    return library::web_address(url) ? url : std::string();
}

library::Sheet sheet_from(const json& j)
{
    library::Sheet out;
    out.banner_url  = address_of(j, "banner");
    out.summary     = text(j, "summary", 16384);
    out.description = text(j, "description", 16384);
    for (const json& url : list(j, "screenshots"))
        if (out.screenshots.size() < library::MAX_SHOTS && url.is_string() && library::web_address(url.get_ref<const std::string&>()))
            out.screenshots.push_back(url.get<std::string>());
    for (const json& s : list(j, "scores"))
        if (out.scores.size() < library::MAX_SCORES && s.is_object() && number<int>(s, "score") <= 100)
            out.scores.push_back({ text(s, "source"), flag(s, "players"), number<int>(s, "score"), number<uint64_t>(s, "count") });
    if (const auto p = j.find("popularity"); p != j.end() && p->is_object()) {
        const auto trend = p->find("trend");
        out.popularity = library::Popularity{ number<int>(*p, "score"),
                                              trend != p->end() && trend->is_number_integer() ? trend->get<int>() : 0 };
    }
    for (const json& id : list(j, "similar"))
        if (out.similar.size() < library::MAX_SIMILAR && id.is_number_unsigned()) out.similar.push_back(id.get<uint64_t>());
    for (const json& s : list(j, "also_on"))
        if (out.also_on.size() < library::MAX_STORES && s.is_object()) out.also_on.push_back({ text(s, "name"), address_of(s, "url") });
    for (const json& c : list(j, "credits"))
        if (out.credits.size() < library::MAX_CREDITS && c.is_object())
            out.credits.push_back({ text(c, "about"), text(c, "source"), address_of(c, "url"), text(c, "license") });
    return out;
}

ServerTitle facts_from(const json& j)
{
    ServerTitle t;
    t.base = number<uint64_t>(j, "id");
    t.facts.name = text(j, "name");
    t.facts.publisher = text(j, "publisher");
    t.facts.developer = text(j, "developer");
    t.facts.release_date = number<uint32_t>(j, "released");
    t.facts.categories = texts(j, "genres");
    t.facts.languages = texts(j, "languages");
    t.facts.rating = texts(j, "rating");
    t.facts.players = number<int>(j, "players");
    t.facts.demo = flag(j, "demo");
    t.facts.nsu_id = number<uint64_t>(j, "nsu_id");
    return t;
}

json object_of(const std::string& t)
{
    json j = t.empty() ? json::object() : json::parse(t, nullptr, false);
    return j.is_object() ? j : json::object();
}
}   // namespace

std::string kept_file(const std::string& server_id) { return folder() + "/" + server_id + SUFFIX; }

std::string kept_to_json(const Fetched& f, const std::string& previous)
{
    json j = object_of(previous);
    if (schema_of(j) != KEPT_SCHEMA) j = json::object();
    j["schema"] = KEPT_SCHEMA;
    j["uid"] = f.uid;
    j["name"] = f.name;
    j["endpoint"] = f.endpoint;
    j["motd"] = f.catalog.motd;
    j["skipped"] = f.catalog.skipped;
    j["truncated"] = f.catalog.truncated;
    j["on_lan"] = f.on_lan;
    j["cheats"] = f.cheats;
    j["saves"] = f.saves;
    j["requests"] = f.requests;
    j["account"] = f.account;
    j["app_backups"] = (int)f.app_backups;
    if (f.rankings) j["rankings"] = *f.rankings;
    else j.erase("rankings");
    // One of a newer form than this build reads is left as it is.
    if (const auto old = j.find("permit"); old == j.end() || !old->is_object() || schema_of(*old) <= PERMIT_SCHEMA) {
        lantern::String permit;
        if (f.permit) f.permit->write(permit);
        json its = json::parse(permit.begin(), permit.end(), nullptr, false);
        if (its.is_object()) j["permit"] = std::move(its);
        else j.erase("permit");
    }
    json items = json::array(), sections = json::array(), sheets = json::array(), titles = json::array();
    for (const library::Item& it : f.catalog.items) items.push_back(item_json(it));
    for (const library::Section& s : f.catalog.sections) {
        json one{ { "id", s.id }, { "title", s.title }, { "items", s.items } };
        put(one, "kind", s.kind);
        put(one, "calculated", s.calculated);
        sections.push_back(std::move(one));
    }
    for (const auto& [id, sheet] : f.catalog.sheets) {
        json one{ { "id", id } };
        put(one, "banner", sheet.banner_url);
        put(one, "summary", sheet.summary);
        put(one, "description", sheet.description);
        if (!sheet.screenshots.empty()) one["screenshots"] = sheet.screenshots;
        for (const library::Score& s : sheet.scores) {
            json score{ { "source", s.source }, { "players", s.players }, { "score", s.score } };
            if (s.count) score["count"] = s.count;
            one["scores"].push_back(std::move(score));
        }
        if (sheet.popularity) one["popularity"] = json{ { "score", sheet.popularity->score }, { "trend", sheet.popularity->trend } };
        if (!sheet.similar.empty()) one["similar"] = sheet.similar;
        for (const library::Shop& s : sheet.also_on) {
            json store{ { "name", s.name } };
            put(store, "url", s.url);
            one["also_on"].push_back(std::move(store));
        }
        for (const library::Credit& c : sheet.credits) {
            json credit{ { "about", c.about }, { "source", c.source } };
            put(credit, "url", c.url);
            put(credit, "license", c.license);
            one["credits"].push_back(std::move(credit));
        }
        sheets.push_back(std::move(one));
    }
    for (const ServerTitle& t : f.titles) titles.push_back(facts_json(t));
    j["items"] = std::move(items);
    j["sections"] = std::move(sections);
    j["sheets"] = std::move(sheets);
    j["titles"] = std::move(titles);
    return j.dump(-1, ' ', false, json::error_handler_t::replace);
}

std::optional<Fetched> kept_from_json(const std::string& all)
{
    const json j = json::parse(all, nullptr, false);
    if (!j.is_object() || schema_of(j) != KEPT_SCHEMA) return std::nullopt;
    Fetched f;
    f.uid = text(j, "uid");
    f.name = text(j, "name");
    f.endpoint = text(j, "endpoint");
    f.catalog.motd = text(j, "motd");
    f.catalog.skipped = number<size_t>(j, "skipped");
    f.catalog.truncated = flag(j, "truncated");
    f.on_lan = flag(j, "on_lan");
    f.cheats = flag(j, "cheats");
    f.saves = flag(j, "saves");
    f.requests = flag(j, "requests");
    f.account = flag(j, "account");
    const int backups = number<int>(j, "app_backups");
    f.app_backups = backups <= (int)app_backup::Offer::OLD_ACCESS ? (app_backup::Offer)backups : app_backup::Offer::NONE;
    if (j.contains("rankings") && j["rankings"].is_number_unsigned()) f.rankings = j["rankings"].get<uint64_t>();
    // An item that does not read keeps its place: the sections count by it.
    for (const json& it : list(j, "items")) {
        if (f.catalog.items.size() >= library::MAX_ITEMS) break;
        f.catalog.items.push_back(it.is_object() ? item_from(it) : library::Item{});
    }
    for (const json& s : list(j, "sections")) {
        if (!s.is_object()) continue;
        library::Section one;
        one.id = text(s, "id");
        one.title = text(s, "title");
        one.kind = text(s, "kind");
        one.calculated = text(s, "calculated");
        for (const json& at : list(s, "items"))
            if (at.is_number_unsigned() && at.get<uint64_t>() < f.catalog.items.size()) one.items.push_back((size_t)at.get<uint64_t>());
        f.catalog.sections.push_back(std::move(one));
    }
    for (const json& s : list(j, "sheets")) {
        const uint64_t id = s.is_object() ? number<uint64_t>(s, "id") : 0;
        if (!id) continue;
        f.catalog.sheets[id] = sheet_from(s);
    }
    for (const json& t : list(j, "titles"))
        if (t.is_object() && number<uint64_t>(t, "id")) f.titles.push_back(facts_from(t));
    if (const auto permit = j.find("permit"); permit != j.end() && permit->is_object()) {
        auto read = lantern::KeptPermit::read(permit->dump());
        if (read && std::string_view(read->uid) == f.uid) f.permit = std::make_shared<const lantern::KeptPermit>(std::move(*read));
        else klog::warn("library", "kept catalogue: its permit is {}, not used", read ? "another server's" : "not readable by this version");
    }
    f.status = lantern_kit::Status::Ok;
    return f;
}

std::string keep_catalogue(const std::string& server_id, const Fetched& f)
{
    if (!plain_id(server_id) || f.uid.empty()) return "no server to keep it for";
    know(server_id, f.permit);
    std::string before;
    (void)paths::read_file(kept_file(server_id), before);
    if (const json old = object_of(before); schema_of(old) > KEPT_SCHEMA) {
        klog::info("library", "kept catalogue: the file is a newer version's, left as it is");
        return "the file is a newer version's";
    }
    const std::string now = kept_to_json(f, before);
    if (now == before) {
        klog::verbose("library", "kept catalogue: as it was");
        return "";
    }
    std::string why;
    paths::ensure_dir(folder());
    if (!paths::atomic_write(kept_file(server_id), now, &why)) {
        klog::warn("library", "kept catalogue: not written: {}", why);
        return why.empty() ? "not written" : why;
    }
    klog::debug("library", "kept catalogue: {} item(s), {} KiB", f.catalog.items.size(), now.size() >> 10);
    return "";
}

std::optional<Fetched> kept_catalogue(const std::string& server_id, const std::string& uid)
{
    std::string all;
    if (!plain_id(server_id) || uid.empty() || !paths::read_file(kept_file(server_id), all)) {
        klog::debug("library", "kept catalogue: none");
        return std::nullopt;
    }
    auto f = kept_from_json(all);
    if (!f || f->uid != uid) {
        klog::warn("library", "kept catalogue: {}", f ? "another server's, not used" : "not readable by this version");
        return std::nullopt;
    }
    klog::info("library", "kept catalogue: {} item(s) read from the SD card{}", f->catalog.items.size(), f->permit ? ", with its permit" : "");
    return f;
}

Permit known_permit(const std::string& server_id)
{
    const std::lock_guard g(s_permits_lock);
    const auto            it = s_permits.find(server_id);
    return it == s_permits.end() ? nullptr : it->second;
}

Permit kept_permit(const std::string& server_id, const std::string& uid)
{
    {
        const std::lock_guard g(s_permits_lock);
        if (const auto it = s_permits.find(server_id); it != s_permits.end())
            return it->second && std::string_view(it->second->uid) == uid ? it->second : nullptr;
    }
    const auto   f = kept_catalogue(server_id, uid);
    const Permit read = f ? f->permit : nullptr;
    const std::lock_guard g(s_permits_lock);
    return s_permits.try_emplace(server_id, read).first->second;   // the one written meanwhile, if one was
}

void drop_permit(const std::string& server_id)
{
    know(server_id, nullptr);
    std::string before;
    if (!plain_id(server_id) || !paths::read_file(kept_file(server_id), before)) return;
    json j = object_of(before);
    if (schema_of(j) != KEPT_SCHEMA || !j.erase("permit")) return;
    std::string why;
    if (paths::atomic_write(kept_file(server_id), j.dump(-1, ' ', false, json::error_handler_t::replace), &why)) klog::info("library", "kept catalogue: its permit erased, the server took it back");
    else klog::warn("library", "kept catalogue: its permit not erased: {}", why);
}

void drop_catalogue(const std::string& server_id)
{
    know(server_id, nullptr);
    if (plain_id(server_id) && std::remove(kept_file(server_id).c_str()) == 0) klog::info("library", "kept catalogue: deleted");
}

void drop_other_catalogues(const std::vector<std::string>& server_ids)
{
    std::vector<std::string> gone;
    if (DIR* d = ::opendir(folder().c_str())) {
        while (const dirent* e = ::readdir(d)) {
            const std::string name = e->d_name;
            if (!name.ends_with(SUFFIX)) continue;
            const std::string id = name.substr(0, name.size() - std::string_view(SUFFIX).size());
            if (!std::ranges::contains(server_ids, id)) gone.push_back(id);
        }
        ::closedir(d);
    }
    for (const std::string& id : gone) drop_catalogue(id);
}

}   // namespace lantern_app
