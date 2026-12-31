// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/launchers.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <sys/stat.h>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace lantern_app
{
namespace
{
constexpr const char* KEY = "dump_dirs=";
// Read by SeedSwap whatever the file says.
constexpr const char* BUILT_IN[] = { "/switch/seedswap/nsp" };

std::string join(const std::string& root, const std::string& path)
{
    std::string r = root;
    while (!r.empty() && r.back() == '/') r.pop_back();
    return r + path;
}

bool is_dir(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool is_file(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

std::string lower(std::string s)
{
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// The card's file system ignores the case, so two folders that differ by it are one.
bool same_folder(const std::string& a, const std::string& b)
{
    return lower(a) == lower(b);
}

struct Line
{
    size_t begin = 0;     // offset of the line's first byte
    size_t end = 0;       // offset of the end of its text (before "\r\n" or "\n")
    size_t next = 0;      // offset of the next line
};

std::vector<Line> lines_of(std::string_view s)
{
    std::vector<Line> out;
    size_t pos = 0;
    while (pos < s.size()) {
        const size_t nl = s.find('\n', pos);
        Line l;
        l.begin = pos;
        l.next = nl == std::string_view::npos ? s.size() : nl + 1;
        size_t end = nl == std::string_view::npos ? s.size() : nl;
        if (end > pos && s[end - 1] == '\r') --end;
        l.end = end;
        out.push_back(l);
        pos = l.next;
    }
    return out;
}

std::vector<std::string> split_dirs(std::string_view value)
{
    std::vector<std::string> out;
    size_t pos = 0;
    while (pos <= value.size()) {
        const size_t comma = value.find(',', pos);
        const std::string_view part = value.substr(pos, comma == std::string_view::npos ? std::string_view::npos : comma - pos);
        if (!part.empty()) out.push_back(seedswap_folder(part));
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    return out;
}

bool covers(const std::vector<std::string>& dirs, const std::string& folder)
{
    for (const std::string& d : dirs)
        if (same_folder(d, folder)) return true;
    for (const char* b : BUILT_IN)
        if (same_folder(b, folder)) return true;
    return false;
}

// The first dump_dirs line, or nullptr.
const Line* find_key(std::string_view file, const std::vector<Line>& lines)
{
    for (const Line& l : lines)
        if (file.substr(l.begin, l.end - l.begin).starts_with(KEY)) return &l;
    return nullptr;
}
}   // namespace

const std::vector<Launcher>& known_launchers()
{
    static const std::vector<Launcher> all = {
        { LauncherId::SeedSwap, "seedswap", "SeedSwap", "/switch/seedswap.nro" },
        { LauncherId::Nx2Flow, "nx2-flow", "nx2-flow", "/switch/nx2-flow/nx2-flow.nro" },
        { LauncherId::NLauncher, "n-launcher", "N Launcher", "/switch/n-launcher/n-launcher.nro" },
        { LauncherId::Nx2BreRun, "nx2-brerun", "NX2 BreRun", "/switch/nx2-brerun/nx2-brerun.nro" },
    };
    return all;
}

std::vector<Launcher> installed_launchers(const std::string& sd_root)
{
    std::vector<Launcher> out;
    for (const Launcher& l : known_launchers()) {
        const bool there = is_file(join(sd_root, l.nro));
        klog::verbose("launchers", "{}: {} {}", l.key, l.nro, there ? "found" : "not on the card");
        if (there) out.push_back(l);
    }
    klog::debug("launchers", "{} launcher(s) on the card", out.size());
    return out;
}

bool launcher_reads(const std::string& sd_root, LauncherId id, std::string_view folder)
{
    const std::string dir = seedswap_folder(folder);
    if (dir.empty()) return false;
    switch (id) {
    case LauncherId::Nx2BreRun: return same_folder(dir, "/games") || same_folder(dir, "/nx2-flow/games");
    case LauncherId::Nx2Flow:
    case LauncherId::NLauncher: return games_folder_check(sd_root, id, dir).edit == GamesEdit::Covered;
    case LauncherId::SeedSwap: return seedswap_reads(sd_root, dir);
    }
    return false;
}

bool launcher_takes(LauncherId id, std::string_view format, bool split, bool folder_parts)
{
    const bool plain = format == "nup" || format == "nsp" || format == "xci";
    switch (id) {
    case LauncherId::Nx2Flow: return plain && !(split && folder_parts);
    case LauncherId::NLauncher: return (plain || format == "nsz") && !(split && !folder_parts);
    case LauncherId::Nx2BreRun: return plain || format == "nsz";
    case LauncherId::SeedSwap: return plain || format == "nsz" || format == "xcz";
    }
    return false;
}

PartsChoice parts_choice(const std::vector<Launcher>& installed, std::string_view chosen)
{
    if (chosen == "nx2-flow") return { false, false };
    if (chosen == "n-launcher") return { true, false };
    const auto has = [&](LauncherId id) { return std::ranges::any_of(installed, [id](const Launcher& l) { return l.id == id; }); };
    const bool flow = has(LauncherId::Nx2Flow), n = has(LauncherId::NLauncher);
    return { n && !flow, n && flow };
}

PlacedForm placed_form(std::string_view path)
{
    const auto name_of = [](std::string_view p) { return p.substr(p.find_last_of('/') + 1); };
    const auto digits = [](std::string_view s) {
        return !s.empty() && std::ranges::all_of(s, [](unsigned char c) { return std::isdigit(c) != 0; });
    };
    PlacedForm       out;
    std::string_view name = name_of(path);
    const size_t     slash = path.find_last_of('/');
    // "game.nsp/00": the folder stands for the file.
    if (name.size() == 2 && digits(name) && slash != std::string_view::npos) {
        name = name_of(path.substr(0, slash));
        out.split = out.folder_parts = true;
    }
    size_t dot = name.find_last_of('.');
    // "game.nsp.001"
    if (!out.folder_parts && dot != std::string_view::npos && name.size() - dot == 4 && digits(name.substr(dot + 1))) {
        name = name.substr(0, dot);
        out.split = true;
        dot = name.find_last_of('.');
    }
    if (dot != std::string_view::npos) out.format = lower(std::string(name.substr(dot + 1)));
    return out;
}

std::vector<std::string> formats_unread(LauncherId id, const std::vector<std::string>& files)
{
    std::vector<std::string> out;
    for (const std::string& file : files) {
        const PlacedForm f = placed_form(file);
        if (!launcher_takes(id, f.format, f.split, f.folder_parts) && std::ranges::find(out, f.format) == out.end())
            out.push_back(f.format);
    }
    return out;
}

std::vector<Launcher> launchers_taking(const std::vector<Launcher>& installed, const std::vector<std::string>& files)
{
    std::vector<Launcher> out;
    for (const Launcher& l : installed)
        if (formats_unread(l.id, files).empty()) out.push_back(l);
    return out;
}

std::string_view own_games_folder(LauncherId id)
{
    switch (id) {
    case LauncherId::Nx2Flow: return "/nx2-flow/games";
    case LauncherId::NLauncher: return "/switch/n-launcher/input";
    case LauncherId::SeedSwap:
    case LauncherId::Nx2BreRun: break;
    }
    return "";
}

std::string menu_cfg_path(const std::string& sd_root, LauncherId id)
{
    const char* dir = id == LauncherId::Nx2Flow     ? "/nx2-flow"
                      : id == LauncherId::NLauncher ? "/switch/n-launcher"
                                                    : nullptr;
    if (!dir || !is_dir(join(sd_root, dir))) return "";
    return join(sd_root, std::string(dir) + "/menu.cfg");
}

GamesResult set_games_folder(std::string_view file, std::string_view folder, std::string_view own)
{
    GamesResult       r;
    const std::string dir = seedswap_folder(folder);
    if (dir.empty()) return r;
    r.before = std::string(own);
    if (file.size() > MENU_CFG_LIMIT) {
        r.edit = GamesEdit::TooLarge;
        return r;
    }
    const auto refuse = [&](const char* why) {
        klog::warn("launchers", "menu.cfg left as it is: {}", why);
        r.edit = GamesEdit::NotUnderstood;
        return r;
    };
    if (file.starts_with("\xEF\xBB\xBF")) return refuse("it starts with a byte order mark");

    const auto trimmed = [](std::string_view s) {
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
        return s;
    };
    const std::vector<Line> lines = lines_of(file);
    const Line*             key = nullptr;
    std::string_view        value;
    for (const Line& l : lines) {
        if (l.next - l.begin > MENU_CFG_MAX_LINE) return refuse("a line is longer than its reader takes");
        const std::string_view text = file.substr(l.begin, l.end - l.begin);
        if (std::ranges::any_of(text, [](unsigned char c) { return (c < 0x20 && c != '\t') || c == 0x7f; }))
            return refuse("a control character");
        const std::string_view t = trimmed(text);
        if (t.empty() || t.front() == '#') continue;
        const size_t eq = t.find('=');
        if (eq == std::string_view::npos || eq == 0) return refuse("a line that is not key=value");
        if (trimmed(t.substr(0, eq)) != "games") continue;
        if (key) return refuse("games= twice");
        key = &l;
        value = trimmed(t.substr(eq + 1));
    }
    // An empty value leaves the launcher on its own folder.
    if (!value.empty()) r.before = std::string(value);
    if (same_folder(seedswap_folder(r.before), dir)) {
        r.edit = GamesEdit::Covered;
        return r;
    }

    const std::string line = "games=" + dir;
    if (line.size() + 2 > MENU_CFG_MAX_LINE) return r;
    if (key) {
        r.content.assign(file.substr(0, key->begin));
        r.content += line;
        r.content.append(file.substr(key->end));
    } else {
        r.content.assign(file);
        const bool  crlf = !lines.empty() && lines.front().next > lines.front().end + 1 && file[lines.front().end] == '\r';
        const char* eol = crlf ? "\r\n" : "\n";
        if (!r.content.empty() && r.content.back() != '\n') r.content += eol;
        r.content += line + eol;
    }
    if (r.content.size() > MENU_CFG_LIMIT) {
        r.content.clear();
        r.edit = GamesEdit::TooLarge;
        return r;
    }
    r.edit = GamesEdit::Changed;
    return r;
}

namespace
{
// menu.cfg as it is ("" when there is none); false when it is there and cannot be read.
bool read_menu_cfg(const std::string& path, std::string& content)
{
    content.clear();
    struct stat st;
    if (::stat(path.c_str(), &st) != 0) return errno == ENOENT;
    // Never read past what would be refused anyway.
    if (!S_ISREG(st.st_mode)) return false;
    if ((size_t)st.st_size > MENU_CFG_LIMIT) {
        content.assign(MENU_CFG_LIMIT + 1, '#');
        return true;
    }
    return paths::read_file(path, content);
}
}   // namespace

GamesResult games_folder_check(const std::string& sd_root, LauncherId id, std::string_view folder)
{
    GamesResult       r;
    const std::string path = menu_cfg_path(sd_root, id);
    if (path.empty()) return r;
    std::string content;
    if (!read_menu_cfg(path, content)) {
        r.edit = GamesEdit::NotUnderstood;
        return r;
    }
    return set_games_folder(content, folder, own_games_folder(id));
}

GamesApplied games_folder_apply(const std::string& sd_root, LauncherId id, const std::string& folder)
{
    GamesApplied      out;
    const std::string path = menu_cfg_path(sd_root, id);
    if (path.empty()) {
        out.why = "no settings folder";
        return out;
    }
    std::string content;
    if (!read_menu_cfg(path, content)) {
        out.edit = GamesEdit::NotUnderstood;
        out.why = "menu.cfg cannot be read";
        return out;
    }
    const GamesResult r = set_games_folder(content, folder, own_games_folder(id));
    out.edit = r.edit;
    if (r.edit == GamesEdit::Covered) return out;
    if (r.edit != GamesEdit::Changed) {
        out.why = r.edit == GamesEdit::TooLarge        ? "menu.cfg is too large"
                  : r.edit == GamesEdit::NotUnderstood ? "menu.cfg is not one Pulka understands"
                                                       : "not a folder to set";
        return out;
    }
    std::string err;
    const std::string bak = path + ".pulka.bak";
    if (is_file(path) && !is_file(bak)) {
        if (!paths::atomic_write(bak, content, &err)) {
            klog::warn("launchers", "the copy {} failed: {}", bak, err);
            out.why = "the copy of menu.cfg failed: " + err;
            return out;
        }
        klog::debug("launchers", "copy kept at {}", bak);
    }
    const std::string games = join(sd_root, seedswap_folder(folder));
    if (!is_dir(games) && ::mkdir(games.c_str(), 0777) != 0) {
        klog::warn("launchers", "{} cannot be made: {}", games, std::strerror(errno));
        out.why = "the games folder cannot be made";
        return out;
    }
    if (!paths::atomic_write(path, r.content, &err)) {
        klog::error("launchers", "{} not written: {}", path, err);
        out.why = "menu.cfg not written: " + err;
        return out;
    }
    out.written = true;
    klog::info("launchers", "games={} set in {} (it was {})", seedswap_folder(folder), path, r.before);
    return out;
}

std::string seedswap_folder(std::string_view folder)
{
    std::string s(folder);
    for (char& c : s) {
        if (c == '\\') c = '/';
        if ((unsigned char)c < 0x20 || c == 0x7f || c == ',') return "";
    }
    // Spaces around a folder are kept by SeedSwap as part of its name: none are accepted here.
    if (s.empty() || s.front() == ' ' || s.back() == ' ') return "";
    for (const char* prefix : { "sdmc:", "sd:" })
        if (lower(s).starts_with(prefix)) { s.erase(0, std::string_view(prefix).size()); break; }
    while (!s.empty() && s.back() == '/') s.pop_back();
    if (s.empty()) return "";
    if (s.front() != '/') s.insert(s.begin(), '/');
    return s;
}

SeedSwapResult seedswap_add_dump_dir(std::string_view file, std::string_view folder)
{
    SeedSwapResult r;
    const std::string dir = seedswap_folder(folder);
    if (dir.empty()) {
        klog::warn("launchers", "seedswap: \"{}\" is not a folder to add", std::string(folder));
        return r;
    }
    if (file.size() > SEEDSWAP_READ_LIMIT) {
        klog::warn("launchers", "seedswap: config.ini is {} bytes, SeedSwap reads {}", file.size(), SEEDSWAP_READ_LIMIT);
        r.edit = SeedSwapEdit::TooLarge;
        return r;
    }

    const std::vector<Line> lines = lines_of(file);
    const Line* key = find_key(file, lines);
    std::vector<std::string> dirs;
    if (key) dirs = split_dirs(file.substr(key->begin + std::string_view(KEY).size(), key->end - key->begin - std::string_view(KEY).size()));
    klog::verbose("launchers", "seedswap: {} line(s), dump_dirs {}, {} folder(s) listed", lines.size(), key ? "present" : "absent", dirs.size());

    if (covers(dirs, dir)) {
        klog::debug("launchers", "seedswap: {} already read", dir);
        r.edit = SeedSwapEdit::Covered;
        return r;
    }

    if (dirs.size() + 1 > SEEDSWAP_MAX_DIRS) {
        klog::warn("launchers", "seedswap: {} folders listed, {} is the most", dirs.size(), SEEDSWAP_MAX_DIRS);
        r.edit = SeedSwapEdit::TooManyDirs;
        return r;
    }

    // The value as it stands (not the normalised one: the user's own text stays) plus the new folder.
    std::string value;
    if (key) value = std::string(file.substr(key->begin + std::string_view(KEY).size(), key->end - key->begin - std::string_view(KEY).size()));
    while (!value.empty() && (value.back() == ',' )) value.pop_back();
    value += (value.empty() ? "" : ",") + dir;
    if (value.size() > SEEDSWAP_MAX_VALUE) {
        klog::warn("launchers", "seedswap: the value would be {} bytes, SeedSwap keeps {}", value.size(), SEEDSWAP_MAX_VALUE);
        r.edit = SeedSwapEdit::ValueTooLong;
        return r;
    }

    std::string out;
    if (key) {
        out.append(file.substr(0, key->begin));
        out += KEY + value;
        out.append(file.substr(key->end));
    } else {
        out.assign(file);
        // Ended as the file's own lines are: CRLF when its first line ends so.
        const bool crlf = !lines.empty() && lines.front().next > lines.front().end + 1 && file[lines.front().end] == '\r';
        const char* eol = crlf ? "\r\n" : "\n";
        if (!out.empty() && out.back() != '\n') out += eol;
        out += KEY + value + eol;
    }
    if (out.size() > SEEDSWAP_READ_LIMIT) {
        klog::warn("launchers", "seedswap: the result would be {} bytes, SeedSwap reads {}", out.size(), SEEDSWAP_READ_LIMIT);
        r.edit = SeedSwapEdit::TooLarge;
        return r;
    }
    r.edit = SeedSwapEdit::Added;
    r.content = std::move(out);
    klog::debug("launchers", "seedswap: {} added to dump_dirs ({} byte(s))", dir, r.content.size());
    return r;
}

std::string seedswap_config_path(const std::string& sd_root)
{
    if (is_dir(join(sd_root, "/config/seedswap"))) return join(sd_root, "/config/seedswap/config.ini");
    if (is_dir(join(sd_root, "/seedswap"))) return join(sd_root, "/seedswap/config.ini");
    return "";
}

bool seedswap_reads(const std::string& sd_root, const std::string& folder)
{
    const std::string dir = seedswap_folder(folder);
    if (dir.empty()) return false;
    std::string content;
    const std::string path = seedswap_config_path(sd_root);
    if (!path.empty() && is_file(path)) paths::read_file(path, content);
    return seedswap_add_dump_dir(content, dir).edit == SeedSwapEdit::Covered;
}

SeedSwapApplied seedswap_apply(const std::string& sd_root, const std::string& folder)
{
    SeedSwapApplied out;
    const std::string path = seedswap_config_path(sd_root);
    if (path.empty()) {
        klog::info("launchers", "seedswap: no config folder on the card, nothing written");
        out.why = "no config folder";
        return out;
    }
    std::string content;
    if (is_file(path)) {
        struct stat st;
        if (::stat(path.c_str(), &st) == 0 && (size_t)st.st_size > SEEDSWAP_READ_LIMIT) {
            klog::warn("launchers", "seedswap: {} is {} bytes, not touched", path, (long long)st.st_size);
            out.edit = SeedSwapEdit::TooLarge;
            out.why = "config.ini is larger than SeedSwap reads";
            return out;
        }
        if (!paths::read_file(path, content)) {
            klog::warn("launchers", "seedswap: {} cannot be read", path);
            out.why = "config.ini cannot be read";
            return out;
        }
    }
    const SeedSwapResult r = seedswap_add_dump_dir(content, folder);
    out.edit = r.edit;
    if (r.edit == SeedSwapEdit::Covered) return out;
    if (r.edit != SeedSwapEdit::Added) {
        out.why = r.edit == SeedSwapEdit::TooLarge       ? "the file would pass what SeedSwap reads"
                  : r.edit == SeedSwapEdit::ValueTooLong ? "dump_dirs would be too long"
                  : r.edit == SeedSwapEdit::TooManyDirs  ? "dump_dirs would list too many folders"
                                                         : "not a folder to add";
        return out;
    }
    const std::string bak = path + ".pulka.bak";
    if (is_file(path) && !is_file(bak)) {
        std::string err;
        if (!paths::atomic_write(bak, content, &err)) {
            klog::warn("launchers", "seedswap: the copy {} failed: {}", bak, err);
            out.why = "the copy of config.ini failed: " + err;
            return out;
        }
        klog::debug("launchers", "seedswap: copy kept at {}", bak);
    }
    std::string err;
    if (!paths::atomic_write(path, r.content, &err)) {
        klog::error("launchers", "seedswap: {} not written: {}", path, err);
        out.why = "config.ini not written: " + err;
        return out;
    }
    out.written = true;
    klog::info("launchers", "seedswap: {} added to dump_dirs in {}", folder, path);
    return out;
}

}   // namespace lantern_app
