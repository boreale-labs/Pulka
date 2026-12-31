// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "saves/history.hpp"

#include <algorithm>
#include <charconv>
#include <dirent.h>
#include <format>
#include <random>
#include <set>
#include <sys/stat.h>

#include "saves/local_backups.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace save_history
{

namespace
{
constexpr const char* COPIES = "copies";

std::string text_of(const nlohmann::json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

nlohmann::json& copies_of(Index& index)
{
    if (!index.doc.is_object()) index.doc = nlohmann::json::object();
    nlohmann::json& list = index.doc[COPIES];
    if (!list.is_array()) list = nlohmann::json::array();
    return list;
}
}   // namespace

Index read(const std::string& dir)
{
    Index       out;
    std::string text;
    out.doc = nlohmann::json::object();
    if (!paths::read_file(dir + "/" + NAME, text)) return out;
    nlohmann::json j;
    if (!json_util::parse(text, &j) || !j.is_object()) {
        klog::warn("saves", "history: unreadable, made again from the copies");
        return out;
    }
    if (json_util::newer_schema(j, SCHEMA)) {
        klog::warn("saves", "history: written by a newer version, left alone");
        out.newer = true;
        return out;
    }
    out.doc = std::move(j);
    return out;
}

bool write(const std::string& dir, Index& index, uint64_t title_id, const std::string& game)
{
    if (index.newer) return false;
    copies_of(index);
    index.doc["schema"] = SCHEMA;
    index.doc["title_id"] = std::format("{:016X}", title_id);
    if (!game.empty()) index.doc["game"] = game;
    std::string why;
    if (!paths::atomic_write(dir + "/" + NAME, index.doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n", &why)) {
        klog::warn("saves", "history: not written: {}", why);
        return false;
    }
    return true;
}

void add(Index& index, const Entry& e)
{
    nlohmann::json& list = copies_of(index);
    for (auto it = list.begin(); it != list.end();)
        it = it->is_object() && text_of(*it, "file") == e.file ? list.erase(it) : it + 1;
    nlohmann::json entry = { { "file", e.file }, { "date", e.date }, { "time", e.time }, { "user", e.tag }, { "kind", e.kind },
                     { "person", e.person }, { "game_version", e.version }, { "content_sha256", e.content_sha256 }, { "size", e.size } };
    if (!e.source.empty()) entry["source"] = e.source;
    if (!e.id.empty()) entry["id"] = e.id;
    if (!e.parents.empty()) entry["parents"] = e.parents;
    list.push_back(std::move(entry));
}

void prune(Index& index, const std::vector<std::string>& files)
{
    const std::set<std::string> there(files.begin(), files.end());
    nlohmann::json&             list = copies_of(index);
    for (auto it = list.begin(); it != list.end();)
        it = it->is_object() && !there.count(text_of(*it, "file")) ? list.erase(it) : it + 1;
}

bool holds(const Index& index, const std::string& tag, const std::string& content)
{
    const nlohmann::json* list = json_util::array_at(index.doc, COPIES);
    return list && std::ranges::any_of(*list, [&](const nlohmann::json& c) {
        return c.is_object() && text_of(c, "user") == tag && text_of(c, "content_sha256") == content;
    });
}

bool knows(const Index& index, const std::string& file)
{
    const nlohmann::json* list = json_util::array_at(index.doc, COPIES);
    return list && std::ranges::any_of(*list, [&](const nlohmann::json& c) { return c.is_object() && text_of(c, "file") == file; });
}

namespace
{
// The newest copy of `tag` made here (not one kept before a restore, nor one taken from another app).
const nlohmann::json* newest_of(const Index& index, const std::string& tag)
{
    const nlohmann::json* list = json_util::array_at(index.doc, COPIES);
    const nlohmann::json* found = nullptr;
    std::string           at;
    if (!list) return found;
    for (const nlohmann::json& c : *list) {
        if (!c.is_object() || text_of(c, "user") != tag || !local_backups::is_ours(text_of(c, "file"))) continue;
        const std::string when = text_of(c, "file");   // the date and time come first in the name
        if (when < at) continue;
        at = when;
        found = &c;
    }
    return found;
}
}   // namespace

std::string new_id()
{
    static constexpr char HEX[] = "0123456789abcdef";
    std::random_device    random;
    std::string           out;
    for (int i = 0; i < 8; i++) {
        const uint32_t word = random();
        for (int shift = 28; shift >= 16; shift -= 4) out += HEX[(word >> shift) & 15];
        for (int shift = 12; shift >= 0; shift -= 4) out += HEX[(word >> shift) & 15];
    }
    return out.substr(0, 32);
}

namespace
{
Entry entry_from(const nlohmann::json& c)
{
    Entry e{ .file = text_of(c, "file"), .date = text_of(c, "date"), .time = text_of(c, "time"), .tag = text_of(c, "user"),
             .kind = text_of(c, "kind"), .person = text_of(c, "person"), .content_sha256 = text_of(c, "content_sha256"),
             .source = text_of(c, "source"), .id = text_of(c, "id") };
    if (const auto v = c.find("game_version"); v != c.end() && v->is_number_unsigned()) e.version = v->get<uint32_t>();
    if (const auto v = c.find("size"); v != c.end() && v->is_number_unsigned()) e.size = v->get<uint64_t>();
    if (const nlohmann::json* parents = json_util::array_at(c, "parents"))
        for (const nlohmann::json& p : *parents)
            if (p.is_string()) e.parents.push_back(p.get<std::string>());
    return e;
}
}   // namespace

bool newest(const Index& index, const std::string& tag, Entry* out)
{
    const nlohmann::json* c = newest_of(index, tag);
    if (c) *out = entry_from(*c);
    return c != nullptr;
}

Entry entry_of(const Index& index, const std::string& file)
{
    if (const nlohmann::json* list = json_util::array_at(index.doc, COPIES))
        for (const nlohmann::json& c : *list)
            if (c.is_object() && text_of(c, "file") == file) return entry_from(c);
    return {};
}

std::string latest(const Index& index, const std::string& tag)
{
    const nlohmann::json* c = newest_of(index, tag);
    return c ? text_of(*c, "content_sha256") : std::string();
}

std::string latest_id(const Index& index, const std::string& tag)
{
    const nlohmann::json* c = newest_of(index, tag);
    return c ? text_of(*c, "id") : std::string();
}

std::vector<std::string> users(const Index& index)
{
    std::set<std::string> tags;
    if (const nlohmann::json* list = json_util::array_at(index.doc, COPIES))
        for (const nlohmann::json& c : *list)
            if (c.is_object() && local_backups::is_ours(text_of(c, "file"))) tags.insert(text_of(c, "user"));
    return { tags.begin(), tags.end() };
}

std::string game_of(const Index& index)
{
    return index.doc.is_object() ? text_of(index.doc, "game") : std::string();
}

std::vector<Title> titles(const std::string& data_dir)
{
    std::vector<Title> out;
    const std::string  root = data_dir + "/saves";
    DIR*               d = ::opendir(root.c_str());
    if (!d) return out;
    while (const dirent* e = ::readdir(d)) {
        const std::string name = e->d_name;
        Title             t;
        const auto        end = name.data() + name.size();
        if (name.size() != 16 || std::from_chars(name.data(), end, t.id, 16).ptr != end || !t.id) continue;
        const std::string dir = root + "/" + name;
        for (const std::string& f : paths::list_files(dir, ".zip")) {
            struct stat st;
            if (::stat((dir + "/" + f).c_str(), &st) == 0) t.bytes += (uint64_t)st.st_size;
            t.copies++;
        }
        if (!t.copies) continue;
        t.game = game_of(read(dir));
        out.push_back(std::move(t));
    }
    ::closedir(d);
    std::sort(out.begin(), out.end(), [](const Title& a, const Title& b) { return a.game != b.game ? a.game < b.game : a.id < b.id; });
    klog::debug("saves", "history: {} game(s) with copies", out.size());
    return out;
}

}   // namespace save_history
