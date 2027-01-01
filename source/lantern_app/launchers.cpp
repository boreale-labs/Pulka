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
// Where a launcher of the `dump_dirs` kind keeps its config.ini, and the folder
// it reads whatever the file says.
struct DumpDirs
{
    const char* config;    // its settings folder
    const char* older;     // one it still reads, or nullptr
    const char* built_in;
};

const DumpDirs* dump_dirs_of(LauncherId id)
{
    static const DumpDirs seedswap = { "/config/seedswap", "/seedswap", "/switch/seedswap/nsp" };
    static const DumpDirs kgi = { "/config/kgi", nullptr, "/switch/kgi/nsp" };
    if (id == LauncherId::SeedSwap) return &seedswap;
    if (id == LauncherId::Kgi) return &kgi;
    return nullptr;
}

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
        if (!part.empty()) out.push_back(card_folder(part));
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    return out;
}

bool covers(const std::vector<std::string>& dirs, const std::string& built_in, const std::string& folder)
{
    for (const std::string& d : dirs)
        if (same_folder(d, folder)) return true;
    return same_folder(built_in, folder);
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
        { LauncherId::Kgi, "kgi", "KaiHEN Game Installer", "/switch/kgi/kgi.nro" },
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
    const std::string dir = card_folder(folder);
    if (dir.empty()) return false;
    switch (id) {
    case LauncherId::Nx2BreRun: return same_folder(dir, "/games") || same_folder(dir, "/nx2-flow/games");
    case LauncherId::Nx2Flow:
    case LauncherId::NLauncher: return games_folder_check(sd_root, id, dir).edit == GamesEdit::Covered;
    case LauncherId::SeedSwap:
    case LauncherId::Kgi: return dump_dirs_reads(sd_root, id, dir);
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
    case LauncherId::SeedSwap:
    case LauncherId::Kgi: return plain || format == "nsz" || format == "xcz";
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
    case LauncherId::Kgi:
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
    const std::string dir = card_folder(folder);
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
    if (same_folder(card_folder(r.before), dir)) {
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
    const std::string games = join(sd_root, card_folder(folder));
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
    klog::info("launchers", "games={} set in {} (it was {})", card_folder(folder), path, r.before);
    return out;
}

std::string card_folder(std::string_view folder)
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

DumpDirsResult add_dump_dir(LauncherId id, std::string_view file, std::string_view folder)
{
    DumpDirsResult r;
    const DumpDirs* of = dump_dirs_of(id);
    const std::string dir = card_folder(folder);
    if (!of || dir.empty()) {
        klog::warn("launchers", "dump_dirs: \"{}\" is not a folder to add", std::string(folder));
        return r;
    }
    if (file.size() > DUMP_DIRS_READ_LIMIT) {
        klog::warn("launchers", "dump_dirs: config.ini is {} bytes, the launcher reads {}", file.size(), DUMP_DIRS_READ_LIMIT);
        r.edit = DumpDirsEdit::TooLarge;
        return r;
    }

    const std::vector<Line> lines = lines_of(file);
    const Line* key = find_key(file, lines);
    std::vector<std::string> dirs;
    if (key) dirs = split_dirs(file.substr(key->begin + std::string_view(KEY).size(), key->end - key->begin - std::string_view(KEY).size()));
    klog::verbose("launchers", "dump_dirs: {} line(s), dump_dirs {}, {} folder(s) listed", lines.size(), key ? "present" : "absent", dirs.size());

    if (covers(dirs, of->built_in, dir)) {
        klog::debug("launchers", "dump_dirs: {} already read", dir);
        r.edit = DumpDirsEdit::Covered;
        return r;
    }

    if (dirs.size() + 1 > DUMP_DIRS_MAX_DIRS) {
        klog::warn("launchers", "dump_dirs: {} folders listed, {} is the most", dirs.size(), DUMP_DIRS_MAX_DIRS);
        r.edit = DumpDirsEdit::TooManyDirs;
        return r;
    }

    // The value as it stands (not the normalised one: the user's own text stays) plus the new folder.
    std::string value;
    if (key) value = std::string(file.substr(key->begin + std::string_view(KEY).size(), key->end - key->begin - std::string_view(KEY).size()));
    while (!value.empty() && (value.back() == ',' )) value.pop_back();
    value += (value.empty() ? "" : ",") + dir;
    if (value.size() > DUMP_DIRS_MAX_VALUE) {
        klog::warn("launchers", "dump_dirs: the value would be {} bytes, the launcher keeps {}", value.size(), DUMP_DIRS_MAX_VALUE);
        r.edit = DumpDirsEdit::ValueTooLong;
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
    if (out.size() > DUMP_DIRS_READ_LIMIT) {
        klog::warn("launchers", "dump_dirs: the result would be {} bytes, SeedSwap reads {}", out.size(), DUMP_DIRS_READ_LIMIT);
        r.edit = DumpDirsEdit::TooLarge;
        return r;
    }
    r.edit = DumpDirsEdit::Added;
    r.content = std::move(out);
    klog::debug("launchers", "dump_dirs: {} added to dump_dirs ({} byte(s))", dir, r.content.size());
    return r;
}

std::string dump_dirs_config_path(const std::string& sd_root, LauncherId id)
{
    const DumpDirs* of = dump_dirs_of(id);
    if (!of) return "";
    for (const char* dir : { of->config, of->older })
        if (dir && is_dir(join(sd_root, dir))) return join(sd_root, std::string(dir) + "/config.ini");
    return "";
}

bool dump_dirs_reads(const std::string& sd_root, LauncherId id, const std::string& folder)
{
    const std::string dir = card_folder(folder);
    if (dir.empty()) return false;
    std::string content;
    const std::string path = dump_dirs_config_path(sd_root, id);
    if (!path.empty() && is_file(path)) paths::read_file(path, content);
    return add_dump_dir(id, content, dir).edit == DumpDirsEdit::Covered;
}

DumpDirsApplied dump_dirs_apply(const std::string& sd_root, LauncherId id, const std::string& folder)
{
    DumpDirsApplied out;
    const std::string path = dump_dirs_config_path(sd_root, id);
    if (path.empty()) {
        klog::info("launchers", "dump_dirs: no config folder on the card, nothing written");
        out.why = "no config folder";
        return out;
    }
    std::string content;
    if (is_file(path)) {
        struct stat st;
        if (::stat(path.c_str(), &st) == 0 && (size_t)st.st_size > DUMP_DIRS_READ_LIMIT) {
            klog::warn("launchers", "dump_dirs: {} is {} bytes, not touched", path, (long long)st.st_size);
            out.edit = DumpDirsEdit::TooLarge;
            out.why = "config.ini is larger than the launcher reads";
            return out;
        }
        if (!paths::read_file(path, content)) {
            klog::warn("launchers", "dump_dirs: {} cannot be read", path);
            out.why = "config.ini cannot be read";
            return out;
        }
    }
    const DumpDirsResult r = add_dump_dir(id, content, folder);
    out.edit = r.edit;
    if (r.edit == DumpDirsEdit::Covered) return out;
    if (r.edit != DumpDirsEdit::Added) {
        out.why = r.edit == DumpDirsEdit::TooLarge       ? "the file would pass what the launcher reads"
                  : r.edit == DumpDirsEdit::ValueTooLong ? "dump_dirs would be too long"
                  : r.edit == DumpDirsEdit::TooManyDirs  ? "dump_dirs would list too many folders"
                                                         : "not a folder to add";
        return out;
    }
    const std::string bak = path + ".pulka.bak";
    if (is_file(path) && !is_file(bak)) {
        std::string err;
        if (!paths::atomic_write(bak, content, &err)) {
            klog::warn("launchers", "dump_dirs: the copy {} failed: {}", bak, err);
            out.why = "the copy of config.ini failed: " + err;
            return out;
        }
        klog::debug("launchers", "dump_dirs: copy kept at {}", bak);
    }
    std::string err;
    if (!paths::atomic_write(path, r.content, &err)) {
        klog::error("launchers", "dump_dirs: {} not written: {}", path, err);
        out.why = "config.ini not written: " + err;
        return out;
    }
    out.written = true;
    klog::info("launchers", "dump_dirs: {} added to dump_dirs in {}", folder, path);
    return out;
}

}   // namespace lantern_app
