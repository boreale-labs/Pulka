// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "saves/foreign.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <format>
#include <sys/stat.h>
#include <unistd.h>

#include "saves/archive.hpp"
#include "saves/history.hpp"
#include "saves/local_backups.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace save_foreign
{

namespace
{
constexpr const char* JKSV = "jksv";
constexpr const char* CHECKPOINT = "checkpoint";
constexpr const char* META = ".nx_save_meta.bin";

// What JKSV writes at the head of a copy (its include/fs/SaveMetaData.hpp, packed, little-endian).
constexpr uint32_t META_MAGIC = 0x56534B4A;
constexpr size_t   META_APP = 5, META_UID = 13, META_TYPE = 37, META_END = 38;
constexpr int      TYPE_ACCOUNT = 1, TYPE_DEVICE = 3;

// One copy of theirs.
struct Found
{
    const char* app = JKSV;
    std::string path;            // the folder or the zip
    std::string name;            // the copy's, without ".zip"
    std::string game_folder;     // the folder of its game
    bool        zip = false;
    bool        device = false;  // Checkpoint's device/
};

bool is_dir(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

// The names in `dir`, sorted, the hidden ones left out.
std::vector<std::string> names_in(const std::string& dir)
{
    std::vector<std::string> out;
    DIR*                     d = ::opendir(dir.c_str());
    if (!d) return out;
    while (const dirent* e = ::readdir(d))
        if (e->d_name[0] != '.') out.emplace_back(e->d_name);
    ::closedir(d);
    std::sort(out.begin(), out.end());
    return out;
}

bool hex16(const std::string& s, uint64_t* out)
{
    if (s.size() != 16) return false;
    const char* end = s.data() + s.size();
    return std::from_chars(s.data(), end, *out, 16).ptr == end && *out != 0;
}

// What the computers that handle SD cards leave in a folder, and JKSV's own note: not the save's.
bool of_the_save(const std::string& rel)
{
    const std::string name = rel.substr(rel.find_last_of('/') + 1);
    return name != META && name != ".DS_Store" && name != "Thumbs.db" && name != "desktop.ini" && !name.starts_with("._");
}

// The files of the save under `dir`: their bytes, their number and the newest of their times.
struct Sum
{
    uint64_t bytes = 0;
    size_t   files = 0;
    time_t   newest = 0;
};
bool sum_of(const std::string& dir, Sum& sum, int depth = 0)
{
    DIR* d = ::opendir(dir.c_str());
    if (!d || depth > 32) {
        if (d) ::closedir(d);
        return false;
    }
    bool ok = true;
    while (const dirent* e = ::readdir(d)) {
        const std::string n = e->d_name;
        if (n == "." || n == "..") continue;
        struct stat st;
        if (::stat((dir + "/" + n).c_str(), &st) != 0) ok = false;
        else if (S_ISDIR(st.st_mode)) ok = sum_of(dir + "/" + n, sum, depth + 1) && ok;
        else if (of_the_save(n)) {
            sum.bytes += (uint64_t)st.st_size;
            sum.files++;
            sum.newest = std::max(sum.newest, st.st_mtime);
        }
    }
    ::closedir(d);
    return ok;
}

struct Meta
{
    uint64_t title_id = 0, uid0 = 0, uid1 = 0;
    int      type = 0;
};
bool read_meta(const std::string& path, Meta& out)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    unsigned char b[META_END];
    const bool    read = std::fread(b, 1, sizeof b, f) == sizeof b;
    std::fclose(f);
    const auto le = [&](size_t at, int n) {
        uint64_t v = 0;
        for (int i = n - 1; i >= 0; i--) v = v << 8 | b[at + (size_t)i];
        return v;
    };
    if (!read || le(0, 4) != META_MAGIC || b[4] != 1) return false;
    out = { le(META_APP, 8), le(META_UID, 8), le(META_UID + 8, 8), b[META_TYPE] };
    return out.title_id != 0;
}

// `date` and `time` from the first "2026-11-14_11-12-54" (JKSV's) or "20261114-111254"
// (Checkpoint's) in a copy's name.
bool named_moment(const std::string& name, const char* app, std::string& date, std::string& time)
{
    const char* shape = std::strcmp(app, JKSV) == 0 ? "dddd-dd-dd_dd-dd-dd" : "dddddddd-dddddd";
    const size_t len = std::strlen(shape);
    for (size_t at = 0; at + len <= name.size(); at++) {
        std::string digits;
        size_t      i = 0;
        for (; i < len; i++) {
            const char c = name[at + i];
            if (shape[i] == 'd' && std::isdigit((unsigned char)c)) digits += c;
            else if (shape[i] == 'd' || c != shape[i]) break;
        }
        if (i < len) continue;
        const auto two = [&](size_t from) { return (digits[from] - '0') * 10 + (digits[from + 1] - '0'); };
        if (two(4) < 1 || two(4) > 12 || two(6) < 1 || two(6) > 31 || two(8) > 23 || two(10) > 59 || two(12) > 60) continue;
        date = std::format("{}-{}-{}", digits.substr(0, 4), digits.substr(4, 2), digits.substr(6, 2));
        time = std::format("{}:{}:{}", digits.substr(8, 2), digits.substr(10, 2), digits.substr(12, 2));
        return true;
    }
    return false;
}

void file_moment(time_t at, std::string& date, std::string& time)
{
    std::tm tm = {};
    localtime_r(&at, &tm);
    char d[32], t[32];
    std::strftime(d, sizeof d, "%Y-%m-%d", &tm);
    std::strftime(t, sizeof t, "%H:%M:%S", &tm);
    date = d;
    time = t;
}

// The nickname as Checkpoint writes it after a copy's date: nothing when it is not plain ASCII.
std::string checkpoint_safe(std::string name)
{
    for (char& c : name) {
        if ((unsigned char)c >= 0x80) return {};
        if (std::strchr(".,!\\/:?*\"<>|", c)) c = ' ';
    }
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return name;
}

// The one user `fits` says, nullptr when none or more than one.
template <typename Fits>
const User* only(const std::vector<User>& users, const Fits& fits)
{
    const User* found = nullptr;
    for (const User& u : users) {
        if (!fits(u)) continue;
        if (found) return nullptr;
        found = &u;
    }
    return found;
}

const User* device_of(const Env& env)
{
    return only(env.users, [](const User& u) { return u.device; });
}

std::vector<Found> jksv_copies(const std::string& root)
{
    std::vector<Found> out;
    for (const std::string& game : names_in(root)) {
        const std::string dir = root + "/" + game;
        if (!is_dir(dir)) continue;
        for (const std::string& name : names_in(dir)) {
            const std::string path = dir + "/" + name;
            const bool        folder = is_dir(path);
            const bool        zip = !folder && name.size() > 4 && name.ends_with(".zip");
            if (!folder && !zip) continue;
            out.push_back({ JKSV, path, zip ? name.substr(0, name.size() - 4) : name, game, zip, false });
        }
    }
    return out;
}

std::vector<Found> checkpoint_copies(const std::string& root, bool device)
{
    std::vector<Found> out;
    for (const std::string& game : names_in(root)) {
        const std::string dir = root + "/" + game;
        for (const std::string& name : names_in(dir))
            if (is_dir(dir + "/" + name)) out.push_back({ CHECKPOINT, dir + "/" + name, name, game, false, device });
    }
    return out;
}

// JKSV's folder of copies: its setting, else sd:/JKSV.
std::string jksv_root(const std::string& sd)
{
    std::string    text;
    nlohmann::json j;
    if (paths::read_file(sd + "/config/JKSV/JKSV.json", text) && json_util::parse(text, &j) && j.is_object()) {
        const auto it = j.find("WorkingDirectory");
        if (it != j.end() && it->is_string()) {
            std::string at = it->get<std::string>();
            if (at.starts_with("sdmc:")) at.erase(0, 5);
            while (!at.empty() && at.back() == '/') at.pop_back();
            if (at.size() > 1 && at[0] == '/' && at.find("..") == std::string::npos) return sd + at;
        }
    }
    return sd + "/JKSV";
}

// The folders JKSV was told to use for some games (config/JKSV/Paths.json: title id -> folder).
std::map<std::string, uint64_t> jksv_paths(const std::string& sd)
{
    std::map<std::string, uint64_t> out;
    std::string                     text;
    nlohmann::json                  j;
    if (!paths::read_file(sd + "/config/JKSV/Paths.json", text) || !json_util::parse(text, &j) || !j.is_object()) return out;
    for (const auto& [key, value] : j.items()) {
        uint64_t id = 0;
        if (value.is_string() && hex16(key, &id)) out[value.get<std::string>()] = id;
    }
    return out;
}

// The game a JKSV folder is for, when its copy does not say: 0 when it cannot be told.
uint64_t jksv_game(const Env& env, const std::map<std::string, uint64_t>& told, const std::string& folder)
{
    uint64_t id = 0;
    if (hex16(folder, &id)) return id;
    if (const auto it = told.find(folder); it != told.end()) return it->second;
    size_t fits = 0;
    for (const auto& [game, name] : env.games)
        if (!name.empty() && jksv_safe(name) == folder) {
            id = game;
            fits++;
        }
    return fits == 1 ? id : 0;
}

struct Run
{
    const Env&  env;
    Report      report;
    std::string work;   // where a copy is opened before it is packed

    void skip(const Found& f, Why why, const std::string& detail = {})
    {
        std::string path = f.path.substr(env.sd.size());
        klog::warn("saves", "import: {} left out, reason {}{}{}", path, (int)why, detail.empty() ? "" : ": ", detail);
        report.skipped.push_back({ std::move(path), why });
    }

    void clear_work()
    {
        std::string why;
        if (is_dir(work) && !save_archive::clear_dir(work, &why)) klog::warn("saves", "import: work folder not emptied: {}", why);
        ::rmdir(work.c_str());
    }

    void one(const Found& f, const std::map<std::string, uint64_t>& told)
    {
        clear_work();
        std::string source = f.path, why;
        if (f.zip) {
            std::vector<save_archive::Entry> entries;
            if (!save_archive::read_entries(f.path, &entries, &why)) return skip(f, Why::Unreadable, why);
            uint64_t bytes = 0;
            for (const save_archive::Entry& e : entries) bytes += e.size;
            // Opened, then packed again: room for both.
            if (env.room && !env.room(bytes * 2)) return skip(f, Why::NoRoom);
            source = work + "/files";
            if (!paths::ensure_dir(work) || !paths::ensure_dir(source)) return skip(f, Why::NotWritten);
            if (!save_archive::unzip_to(f.path, source, {}, {}, &why)) return skip(f, Why::Unreadable, why);
        }

        Sum sum;
        if (!sum_of(source, sum)) return skip(f, Why::Unreadable);

        Meta        meta;
        const bool  has_meta = std::strcmp(f.app, JKSV) == 0 && read_meta(source + "/" + META, meta);
        uint64_t    title = 0;
        std::string game;
        const User* owner = nullptr;
        if (has_meta) {
            if (meta.type != TYPE_ACCOUNT && meta.type != TYPE_DEVICE) {
                klog::debug("saves", "import: {} is no game save (type {})", f.name, meta.type);
                return;
            }
            title = meta.title_id;
            game = f.game_folder;
            owner = meta.type == TYPE_DEVICE ? device_of(env)
                                             : only(env.users, [&](const User& u) { return !u.device && u.uid0 == meta.uid0 && u.uid1 == meta.uid1; });
            if (!owner) return skip(f, Why::OtherProfile);
        } else if (std::strcmp(f.app, JKSV) == 0) {
            // The system's downloads and the games' caches: never taken.
            if (f.name.starts_with("BCAT - ") || f.name.starts_with("Cache - ")) return;
            title = jksv_game(env, told, f.game_folder);
            game = f.game_folder;
            if (!title) return skip(f, Why::UnknownGame);
            if (f.name.starts_with("Device - ")) owner = device_of(env);
            else
                owner = only(env.users, [&](const User& u) {
                    const std::string safe = jksv_safe(u.name);
                    return !u.device && !safe.empty() && f.name.starts_with(safe + " - ");
                });
        } else {
            // "0x0100… Name"
            const std::string& g = f.game_folder;
            if (!g.starts_with("0x") || g.size() < 18 || !hex16(g.substr(2, 16), &title)) return skip(f, Why::UnknownGame);
            game = g.size() > 19 ? g.substr(19) : std::string();
            if (f.device) owner = device_of(env);
            else {
                std::string date, time;
                if (named_moment(f.name, f.app, date, time) && f.name.size() > 16 && f.name[15] == ' ') {
                    const std::string who = f.name.substr(16);
                    owner = only(env.users, [&](const User& u) { return !u.device && checkpoint_safe(u.name) == who; });
                }
            }
        }
        if (!owner) return skip(f, Why::UnknownOwner);
        if (sum.files == 0) return skip(f, Why::Empty);
        if (const auto it = env.games.find(title); it != env.games.end() && !it->second.empty()) game = it->second;
        if (game.size() == 16 && game.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos) game.clear();

        std::string date, time;
        if (!named_moment(f.name, f.app, date, time)) file_moment(sum.newest, date, time);
        keep(f, source, sum, title, game, *owner, date, time);
    }

    void keep(const Found& f, const std::string& source, const Sum& sum, uint64_t title, const std::string& game, const User& owner,
              const std::string& date, const std::string& time)
    {
        static std::mutex     alone;
        const std::lock_guard writer(env.writing ? *env.writing : alone);
        const std::string     dir = local_backups::dir_of(env.data, title);
        if (!paths::ensure_dir(env.data + "/saves") || !paths::ensure_dir(dir)) return skip(f, Why::NotWritten);
        save_history::Index index = save_history::read(dir);
        if (index.newer) return skip(f, Why::NewerHistory);
        save_history::prune(index, paths::list_files(dir, ".zip"));
        if (env.room && !env.room(sum.bytes)) return skip(f, Why::NoRoom);

        const std::string     part = dir + "/import.part";
        std::string           why;
        save_archive::Content content;
        if (!save_archive::zip_dir(source, part, nullptr, &why, of_the_save) || !save_archive::content_of_zip(part, &content, &why) ||
            content.bytes != sum.bytes) {
            std::remove(part.c_str());
            return skip(f, Why::Unreadable, why);
        }
        const std::string tag = local_backups::user_tag(owner.uid0, owner.uid1);
        if (save_history::holds(index, tag, content.sha256)) {
            std::remove(part.c_str());
            report.already++;
            return;
        }
        std::string name;
        bool        there = false;
        for (int n = 1; name.empty(); n++) {
            const std::string candidate = local_backups::imported_name(f.app, date, time, tag, n);
            struct stat       st;
            if (::stat((dir + "/" + candidate).c_str(), &st) != 0) name = candidate;
            else {
                // A run cut before the history was written left it: entered now.
                save_archive::Content kept;
                if (save_archive::content_of_zip(dir + "/" + candidate, &kept, &why) && kept.sha256 == content.sha256) {
                    name = candidate;
                    there = true;
                }
            }
        }
        const std::string path = dir + "/" + name;
        if (there) std::remove(part.c_str());
        else if (std::rename(part.c_str(), path.c_str()) != 0) {
            std::remove(part.c_str());
            return skip(f, Why::NotWritten);
        }
        struct stat st;
        save_history::add(index, { .file = name, .date = date, .time = time, .tag = tag, .kind = owner.device ? "device" : "account",
                                   .person = owner.device ? std::string() : owner.name, .content_sha256 = content.sha256,
                                   .size = ::stat(path.c_str(), &st) == 0 ? (uint64_t)st.st_size : 0, .source = f.app });
        if (!save_history::write(dir, index, title, game.empty() ? save_history::game_of(index) : game)) return skip(f, Why::NotWritten);
        there ? report.already++ : report.imported++;
        klog::debug("saves", "import: {} kept as {}", f.name, name);
    }
};
}   // namespace

std::string jksv_safe(const std::string& name)
{
    // Latin-1 accented letters (U+00C0 to U+00FF) as JKSV folds them; '\0': it cannot write the name.
    static constexpr const char* FOLD[64] = {
        "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
        nullptr, "N", "O", "O", "O", "O", "O", "x", "O", "U", "U", "U", "U", "Y", nullptr, "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        nullptr, "n", "o", "o", "o", "o", "o", nullptr, "o", "u", "u", "u", "u", "y", nullptr, "y" };
    std::string out;
    for (size_t i = 0; i < name.size();) {
        const unsigned char c = (unsigned char)name[i];
        const int           len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (!len || i + (size_t)len > name.size()) return {};
        uint32_t cp = len == 1 ? c : c & (0x7F >> len);
        for (int k = 1; k < len; k++) cp = cp << 6 | ((unsigned char)name[i + (size_t)k] & 0x3F);
        i += (size_t)len;
        if (cp < 0x80 && std::strchr(",/\\<>:\"|?*", (int)cp)) continue;
        if (cp == 0x2122 || cp == 0xA9 || cp == 0xAE) continue;   // ™ © ®
        if (cp >= 0x20 && cp < 0x7F) out += (char)cp;
        else if (cp >= 0xC0 && cp <= 0xFF && FOLD[cp - 0xC0]) out += FOLD[cp - 0xC0];
        else if (cp == 0x2018 || cp == 0x2019) out += '\'';
        else if (cp >= 0x2010 && cp <= 0x2015) out += '-';
        else if (cp == 0xA0) out += ' ';
        else return {};
    }
    while (out.size() > 1 && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out;
}

Report run(const Env& env)
{
    Run r{ .env = env, .report = {}, .work = env.data + "/saves/.import" };
    if (!paths::ensure_dir(env.data + "/saves")) klog::warn("saves", "import: saves folder not created");

    std::vector<Found> found = jksv_copies(jksv_root(env.sd));
    for (bool device : { false, true }) {
        const std::vector<Found> more = checkpoint_copies(env.sd + "/switch/Checkpoint/" + (device ? "device" : "saves"), device);
        found.insert(found.end(), more.begin(), more.end());
    }
    klog::info("saves", "import: {} cop(ies) of other apps found", found.size());
    const std::map<std::string, uint64_t> told = jksv_paths(env.sd);
    for (size_t i = 0; i < found.size(); i++) {
        if (env.stop && env.stop()) break;
        if (env.progress) env.progress(i, found.size());
        r.one(found[i], told);
    }
    r.clear_work();
    klog::info("saves", "import: {} imported, {} already there, {} left out", r.report.imported, r.report.already, r.report.skipped.size());
    return r.report;
}

}   // namespace save_foreign
