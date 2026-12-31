// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "saves/pending.hpp"

#include <charconv>
#include <cstdio>
#include <dirent.h>
#include <format>

#include "saves/local_backups.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace save_pending
{
namespace
{
enum class Found { None, Mine, Newer, Unreadable };

std::string text_of(const nlohmann::json& j, const char* key)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool hex_of(const std::string& text, uint64_t* out)
{
    const auto end = text.data() + text.size();
    return text.size() == 16 && std::from_chars(text.data(), end, *out, 16).ptr == end;
}

Found read(const std::string& path, Note* out)
{
    std::string text;
    if (!paths::read_file(path, text)) return Found::None;
    nlohmann::json j;
    if (!json_util::parse(text, &j) || !j.is_object()) return Found::Unreadable;
    if (json_util::newer_schema(j, SCHEMA)) return Found::Newer;
    Note note;
    if (!hex_of(text_of(j, "title_id"), &note.title_id) || !hex_of(text_of(j, "uid0"), &note.uid0) ||
        !hex_of(text_of(j, "uid1"), &note.uid1))
        return Found::Unreadable;
    note.kept = text_of(j, "kept");
    // A file beside the note, never a path.
    if (note.kept.empty() || note.kept.find_first_of("/\\") != std::string::npos) return Found::Unreadable;
    note.target_sha = text_of(j, "target_sha256");
    note.game = text_of(j, "game");
    note.date = text_of(j, "date");
    note.time = text_of(j, "time");
    if (out) *out = std::move(note);
    return Found::Mine;
}
}   // namespace

std::string path_of(const std::string& data_dir, const Note& note)
{
    return local_backups::dir_of(data_dir, note.title_id) + "/pending_" + local_backups::user_tag(note.uid0, note.uid1) + ".json";
}

save_restore::Mark add(const std::string& data_dir, const Note& note)
{
    const std::string path = path_of(data_dir, note);
    const Found       there = read(path, nullptr);
    if (there == Found::Newer) return save_restore::Mark::Failed;
    if (there == Found::Mine) return save_restore::Mark::Already;
    const nlohmann::json j = { { "schema", SCHEMA },
                               { "title_id", std::format("{:016X}", note.title_id) },
                               { "uid0", std::format("{:016x}", note.uid0) },
                               { "uid1", std::format("{:016x}", note.uid1) },
                               { "kept", note.kept },
                               { "target_sha256", note.target_sha },
                               { "game", note.game },
                               { "date", note.date },
                               { "time", note.time } };
    std::string why;
    if (!paths::atomic_write(path, j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n", &why)) {
        klog::warn("saves", "pending restore: not noted: {}", why);
        return save_restore::Mark::Failed;
    }
    return save_restore::Mark::Made;
}

void remove(const std::string& data_dir, const Note& note)
{
    const std::string path = path_of(data_dir, note);
    if (read(path, nullptr) == Found::Newer) return;
    std::remove(path.c_str());
    std::remove((path + ".tmp").c_str());   // atomic_write's, which read_file would take back
}

std::vector<Note> list(const std::string& data_dir)
{
    std::vector<Note> out;
    const std::string root = data_dir + "/saves";
    DIR*              d = ::opendir(root.c_str());
    if (!d) return out;
    while (const dirent* e = ::readdir(d)) {
        uint64_t id = 0;
        if (!hex_of(e->d_name, &id)) continue;
        const std::string dir = root + "/" + e->d_name;
        for (std::string name : paths::list_files(dir, ".json")) {
            if (!name.starts_with("pending_")) continue;
            Note note;
            if (read(dir + "/" + name, &note) == Found::Mine && note.title_id == id) out.push_back(std::move(note));
            else klog::warn("saves", "pending restore: a note is left alone (newer or unreadable)");
        }
    }
    ::closedir(d);
    return out;
}

bool has(const std::string& data_dir, uint64_t title_id, uint64_t uid0, uint64_t uid1)
{
    const Found there = read(path_of(data_dir, Note{ .title_id = title_id, .uid0 = uid0, .uid1 = uid1 }), nullptr);
    return there == Found::Mine || there == Found::Newer;
}

}   // namespace save_pending
