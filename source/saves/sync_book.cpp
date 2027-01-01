// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "saves/sync_book.hpp"

#include <algorithm>
#include <format>

#include "saves/local_backups.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace sync_book
{

namespace
{
using nlohmann::json;

std::string path_of(const std::string& data_dir) { return data_dir + "/saves/" + NAME; }

std::string text_of(const json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

uint64_t number_of(const json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_number_unsigned() ? it->get<uint64_t>() : 0;
}

// The object at `key` of `parent`, made when it is missing or not one.
json& object_in(json& parent, const std::string& key)
{
    if (!parent.is_object()) parent = json::object();
    json& out = parent[key];
    if (!out.is_object()) out = json::object();
    return out;
}

// The object at `key` of `parent`; nullptr when there is none.
const json* object_at(const json* parent, const std::string& key)
{
    if (!parent || !parent->is_object()) return nullptr;
    const auto it = parent->find(key);
    return it != parent->end() && it->is_object() ? &*it : nullptr;
}

std::string line_key(uint64_t title_id, const std::string& tag) { return std::format("{:016X}/{}", title_id, tag); }

const json* line_at(const Book& book, const std::string& uid, uint64_t title_id, const std::string& tag)
{
    return object_at(object_at(object_at(object_at(&book.doc, "servers"), uid), "lines"), line_key(title_id, tag));
}
}   // namespace

Book read(const std::string& data_dir)
{
    Book        out;
    std::string text;
    out.doc = json::object();
    if (!paths::read_file(path_of(data_dir), text)) return out;
    json j;
    if (!json_util::parse(text, &j) || !j.is_object()) {
        klog::warn("saves", "sync: book unreadable, started again");
        return out;
    }
    if (json_util::newer_schema(j, SCHEMA)) {
        klog::warn("saves", "sync: book written by a newer version, left alone");
        out.newer = true;
        return out;
    }
    out.doc = std::move(j);
    return out;
}

bool write(const std::string& data_dir, Book& book)
{
    if (book.newer) return false;
    book.doc["schema"] = SCHEMA;
    std::string why;
    if (!paths::ensure_dir(data_dir + "/saves")
        || !paths::atomic_write(path_of(data_dir), book.doc.dump(2, ' ', false, json::error_handler_t::replace) + "\n", &why)) {
        klog::warn("saves", "sync: book not written: {}", why);
        return false;
    }
    return true;
}

std::string server(const Book& book) { return book.doc.is_object() ? text_of(book.doc, "server") : std::string(); }

void choose(Book& book, const std::string& uid)
{
    if (!book.doc.is_object()) book.doc = json::object();
    if (uid.empty()) book.doc.erase("server");
    else book.doc["server"] = uid;
}

bool consent_to_carry(const Book& book)
{
    return !book.newer && !server(book).empty() && !book.doc.contains("saves_asked");
}

void consent_recorded(Book& book) { book.doc["saves_asked"] = true; }

std::string person(const Book& book, const std::string& tag)
{
    const json* people = object_at(&book.doc, "people");
    return people ? text_of(*people, tag.c_str()) : std::string();
}

void set_person(Book& book, const std::string& tag, const std::string& person)
{
    object_in(book.doc, "people")[tag] = person;
}

Line line(const Book& book, const std::string& uid, uint64_t title_id, const std::string& tag)
{
    const json* at = line_at(book, uid, title_id, tag);
    return at ? Line{ text_of(*at, "base"), text_of(*at, "content") } : Line{};
}

void sent(Book& book, const std::string& uid, uint64_t title_id, const std::string& tag, const std::string& file,
          const std::string& content, const std::string& save_id)
{
    json& at = object_in(object_in(object_in(object_in(book.doc, "servers"), uid), "lines"), line_key(title_id, tag));
    at["base"] = save_id;
    at["content"] = content;
    object_in(at, "sent")[file] = save_id;
}

void restored(Book& book, uint64_t title_id, const std::string& tag, const std::string& file)
{
    if (!object_at(&book.doc, "servers")) return;
    for (auto& [uid, one] : book.doc["servers"].items()) {
        if (!line_at(book, uid, title_id, tag)) continue;
        json&             at = one["lines"][line_key(title_id, tag)];
        const json* const went = object_at(&at, "sent");
        const std::string save_id = went ? text_of(*went, file.c_str()) : std::string();
        if (save_id.empty()) at.erase("base");
        else at["base"] = save_id;
        at.erase("content");
    }
}

bool pending(const Book& book, const std::string& uid, Pending* out)
{
    const json* at = object_at(object_at(object_at(&book.doc, "servers"), uid), "pending");
    if (!at) return false;
    Pending p{ .title_id = 0, .tag = text_of(*at, "user"), .file = text_of(*at, "file"), .header = text_of(*at, "header"),
               .url = text_of(*at, "url"), .offset = number_of(*at, "offset"), .chunk = number_of(*at, "chunk"),
               .sha256 = text_of(*at, "sha256"), .content = text_of(*at, "content_sha256") };
    p.title_id = std::strtoull(text_of(*at, "title_id").c_str(), nullptr, 16);
    // The name of a copy and nothing else: it is opened from the game's folder.
    if (!p.title_id || !local_backups::is_ours(p.file) || p.header.empty()) return false;
    *out = std::move(p);
    return true;
}

void set_pending(Book& book, const std::string& uid, const Pending& p)
{
    object_in(object_in(book.doc, "servers"), uid)["pending"] = {
        { "title_id", std::format("{:016X}", p.title_id) }, { "user", p.tag }, { "file", p.file }, { "header", p.header }, { "url", p.url },
        { "offset", p.offset }, { "chunk", p.chunk }, { "sha256", p.sha256 }, { "content_sha256", p.content },
    };
}

void clear_pending(Book& book, const std::string& uid)
{
    if (object_at(object_at(&book.doc, "servers"), uid)) book.doc["servers"][uid].erase("pending");
}

std::vector<Due> due(const std::string& data_dir, const Book& book, const std::string& uid)
{
    std::vector<Due> out;
    if (book.newer || uid.empty()) return out;
    for (const save_history::Title& title : save_history::titles(data_dir)) {
        const std::string         dir = local_backups::dir_of(data_dir, title.id);
        const save_history::Index index = save_history::read(dir);
        if (index.newer) continue;
        for (const std::string& tag : save_history::users(index)) {
            save_history::Entry copy;
            if (!save_history::newest(index, tag, &copy) || copy.kind == "bcat" || copy.content_sha256.empty()) continue;
            if (copy.content_sha256 == line(book, uid, title.id, tag).content) continue;
            out.push_back({ title.id, title.game, dir, std::move(copy) });
        }
    }
    std::sort(out.begin(), out.end(), [](const Due& a, const Due& b) { return a.copy.file < b.copy.file; });
    return out;
}

}   // namespace sync_book
