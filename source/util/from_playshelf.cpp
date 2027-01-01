// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/from_playshelf.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "app_id.h"
#include "core/device_key.h"
#include "lantern_app/launchers.hpp"
#include "util/json_util.hpp"
#include "util/paths.hpp"
#include "util/secret_box.hpp"

namespace from_playshelf
{
namespace
{
using nlohmann::ordered_json;
using app_rename::Item;
using app_rename::Kind;

constexpr const char* FORMER_ID   = "playshelf";
constexpr const char* FORMER_NAME = "PlayShelf";
constexpr const char* AUTHOR      = "JigSawFr";
// The files with secrets, and the schema of those that have one.
constexpr const char* SEALED[]      = { "lantern.json", "peers.json", "github_token" };
constexpr int         SEALED_SCHEMA = 1;

void say(Lines* lines, char level, std::string line)
{
    if (lines) lines->emplace_back(level, std::move(line));
}

std::string join(const std::string& root, const std::string& path)
{
    return !root.empty() && root.back() == '/' ? root.substr(0, root.size() - 1) + path : root + path;
}

std::string lower(std::string s)
{
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// A JSON object with at least one of `keys`: a key of the file's own rather
// than "schema", which the oldest ones do not have.
app_rename::Check json_with_any(std::initializer_list<const char*> keys)
{
    return [keys = std::vector<const char*>(keys)](const std::string& path) {
        std::string text;
        if (!paths::read_file(path, text)) return false;
        const auto j = nlohmann::json::parse(text, nullptr, false);
        return j.is_object() && std::ranges::any_of(keys, [&j](const char* k) { return j.contains(k); });
    };
}

bool hex16(std::string_view s)
{
    return s.size() == 16 && s.find_first_not_of("0123456789abcdefABCDEF") == std::string_view::npos;
}

// A list of title ids, one a line, "schema=" first (none in the oldest ones).
bool title_ids(const std::string& path)
{
    std::string text;
    if (!paths::read_file(path, text)) return false;
    std::string_view rest = text;
    while (!rest.empty()) {
        const size_t     end  = rest.find('\n');
        std::string_view line = rest.substr(0, end);
        rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (line.starts_with("schema=")) return true;   // a newer one too, whatever its lines are
        if (!line.empty() && !hex16(line)) return false;
    }
    return true;
}

// `edit` changes `text`: written back when it says so.
template <typename Edit> size_t rewrite(const std::string& path, const std::string& name, Lines* lines, Edit edit)
{
    std::string text, why;
    if (!paths::read_file(path, text) || !edit(text)) return 0;
    if (!paths::atomic_write(path, text, &why)) {
        say(lines, 'W', name + ": the earlier name stays in it (" + why + ")");
        return 0;
    }
    say(lines, 'I', name + ": the earlier name replaced");
    return 1;
}

// A JSON file, its keys left in their order and those not known kept.
template <typename Edit> size_t rewrite_json(const std::string& path, const std::string& name, Lines* lines, Edit edit)
{
    return rewrite(path, name, lines, [&edit](std::string& text) {
        ordered_json j = ordered_json::parse(text, nullptr, false);
        if (!j.is_object() || !edit(j)) return false;
        text = j.dump(2, ' ', false, ordered_json::error_handler_t::replace) + "\n";
        return true;
    });
}

size_t remove_file(const std::string& path, const std::string& name, Lines* lines)
{
    if (std::remove(path.c_str()) != 0) {
        say(lines, 'W', name + ": not removed (" + std::strerror(errno) + ")");
        return 0;
    }
    say(lines, 'I', name + ": removed");
    return 1;
}

// The theme file chosen is kept with its whole path.
size_t theme_choice(const std::string& data_dir, Lines* lines)
{
    const std::string from = paths::earlier_data_dir_of(FORMER_ID) + "/";
    return rewrite_json(data_dir + "/config.json", "config.json", lines, [&](ordered_json& j) {
        const auto file = j.find("theme_file");
        if (file == j.end() || !file->is_string()) return false;
        const std::string path = file->get<std::string>();
        if (!path.starts_with(from)) return false;
        *file = data_dir + "/" + path.substr(from.size());
        return true;
    });
}

// "PlayShelf K7QM", the name the app makes for the console; one the user
// typed stays.
size_t console_name(const std::string& data_dir, Lines* lines)
{
    return rewrite_json(data_dir + "/servers.json", "servers.json", lines, [](ordered_json& j) {
        const auto device = j.find("device");
        if (device == j.end() || !device->is_string()) return false;
        const std::string name = device->get<std::string>(), made = std::string(FORMER_NAME) + " ";
        if (name.size() != made.size() + 4 || !name.starts_with(made) ||
            name.find_first_not_of("23456789ABCDEFGHJKLMNPQRSTUVWXYZ", made.size()) != std::string::npos)
            return false;
        *device = APP_NAME " " + name.substr(made.size());
        return true;
    });
}

// The keys of a theme file that are the app's: "playshelf/dial/teal = …",
// "image.playshelf/cover/placeholder = …". Only a line's key is looked at.
bool rename_theme_keys(std::string& text)
{
    static const std::string OLD = std::string(FORMER_ID) + "/";
    std::string out;
    bool        changed = false;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size() - 1) + 1;
        size_t       key = text.find_first_not_of(" \t", at);
        if (key < end && text.compare(key, 6, "image.") == 0) key += 6;
        if (key < end && text.compare(key, OLD.size(), OLD) == 0) {
            out.append(text, at, key - at).append(APP_ID "/");
            at      = key + OLD.size();
            changed = true;
        }
        out.append(text, at, end - at);
        at = end;
    }
    if (changed) text = std::move(out);
    return changed;
}

// Aurore opens a theme file by its own path: one a cut left as its ".tmp"
// (paths::atomic_write) is put back first.
size_t theme_folder(const std::string& dir, const std::string& name, Lines* lines)
{
    for (const std::string& f : paths::list_files(dir, ".theme.tmp")) {
        const std::string file = dir + "/" + f.substr(0, f.size() - 4);
        if (!paths::file_exists(file)) std::rename((dir + "/" + f).c_str(), file.c_str());
    }
    size_t done = 0;
    for (const std::string& f : paths::list_files(dir, ".theme")) done += rewrite(dir + "/" + f, name + "/" + f, lines, rename_theme_keys);
    return done;
}

size_t theme_files(const std::string& data_dir, Lines* lines)
{
    const std::string dir  = data_dir + "/themes";
    size_t            done = theme_folder(dir, "themes", lines);
    for (const std::string& d : paths::list_dirs(dir)) done += theme_folder(dir + "/" + d, "themes/" + d, lines);
    return done;
}

// `from` under the name `to`, or gone when `to` is there already.
size_t move_or_drop(const std::string& from, const std::string& to, const std::string& name, Lines* lines)
{
    if (!paths::file_exists(from)) return 0;
    if (paths::exists_or_pending(to)) return remove_file(from, name, lines);
    if (std::rename(from.c_str(), to.c_str()) != 0) {
        say(lines, 'W', name + ": not renamed (" + std::strerror(errno) + ")");
        return 0;
    }
    say(lines, 'I', name + ": renamed");
    return 1;
}

// The registry's entry keeps what the user or another version put in it, and
// registry_flow::write() puts the new name in; the bell is written whole again at
// each start.
size_t boreale_files(const std::string& sd_root, Lines* lines)
{
    const std::string dir = join(sd_root, "/config/boreale");
    size_t done = move_or_drop(dir + "/apps/playshelf.conf", dir + "/apps/" APP_ID ".conf", "boreale/apps/playshelf.conf", lines);
    const std::string bell = dir + "/notices/playshelf.json";
    if (paths::file_exists(bell)) done += remove_file(bell, "boreale/notices/playshelf.json", lines);
    return done;
}

// Only when it is about our repository: the other app may have one too.
size_t sphaira_file(const std::string& sd_root, Lines* lines)
{
    const std::string path = join(sd_root, "/config/sphaira/github/playshelf.json"), name = "sphaira/github/playshelf.json";
    std::string text;
    if (!paths::file_exists(path) || !paths::read_file(path, text)) return 0;
    const auto j = nlohmann::json::parse(text, nullptr, false);
    std::string url = j.is_object() && j.contains("url") && j["url"].is_string() ? lower(j["url"].get<std::string>()) : "";
    while (url.ends_with('/')) url.pop_back();
    if (url != "https://github.com/boreale-labs/playshelf" && url != "https://github.com/jigsawfr/playshelf") {
        say(lines, 'I', name + ": not our repository's, left as it is");
        return 0;
    }
    return remove_file(path, name, lines);
}

std::optional<secret_box::Key> key_of(const char* app)
{
    secret_box::Key key;
    if (device_key_of(app, key.data()) != 0) return std::nullopt;
    return key;
}

// The end of the box that starts at `at` ("v1:" and base64).
size_t box_end(const std::string& text, size_t at)
{
    const size_t end = text.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=", at + 3);
    return end == std::string::npos ? text.size() : end;
}

uint32_t word(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

bool read_at(FILE* f, long at, unsigned char* out, size_t size)
{
    return std::fseek(f, at, SEEK_SET) == 0 && std::fread(out, 1, size, f) == size;
}
}   // namespace

app_rename::Plan plan()
{
    app_rename::Plan p;
    p.from  = FORMER_ID;
    p.items = app_rename::kit_items();
    // notices_read.txt's step may have made a config.json of its keys alone.
    p.items.push_back({ "config.json", Kind::File, true, json_with_any({ "language", "theme", "notices_read" }) });
    p.items.push_back({ "servers.json", Kind::File, true, json_with_any({ "servers", "device" }) });
    p.items.push_back({ "lantern.json", Kind::File, true, json_with_any({ "servers" }) });
    p.items.push_back({ "peers.json", Kind::File, true, json_with_any({ "uid", "servers", "held", "tls_key" }) });
    p.items.push_back({ "queue.json", Kind::File, true, json_with_any({ "jobs" }) });
    p.items.push_back({ "homebrew.json", Kind::File, true, json_with_any({ "installed" }) });
    p.items.push_back({ "placed.json", Kind::File, true, json_with_any({ "placed" }) });
    p.items.push_back({ "seen.json", Kind::File, false, json_with_any({ "servers" }) });
    p.items.push_back({ "news.json", Kind::File, false, json_with_any({ "new", "trend" }) });
    for (const char* list : { "wishlist.txt", "not_interested.txt", "rebuilt.txt" })
        p.items.push_back({ list, Kind::File, true, title_ids });
    p.items.push_back({ "notices_read.txt", Kind::File });
    // An install cut short is put right from it at the next start.
    p.items.push_back({ "compress.journal", Kind::File, true });
    p.items.push_back({ "homebrew.pkg", Kind::File });
    for (const char* folder : { "homebrew-staging", "nlib", "titledb", "saves" }) p.items.push_back({ folder, Kind::Folder });
#ifndef __SWITCH__
    p.items.push_back({ "sim_console", Kind::Folder });   // the simulated console's memory
#endif
    // Plan::sealed stays empty: reseal() below does it, with the key of the earlier name.
    return p;
}

std::optional<std::string> open(const std::string& box)
{
    const auto key = key_of(FORMER_NAME);
    return key ? secret_box::open_as(FORMER_ID, box, *key) : std::nullopt;
}

Secrets reseal(const std::string& data_dir, Lines* lines)
{
    Secrets r;
    for (const std::string name : SEALED) {
        const std::string file = data_dir + "/" + name;
        std::string       text;
        if (!paths::exists_or_pending(file)) continue;
        if (!paths::read_file(file, text)) {
            say(lines, 'W', name + ": cannot be read, its secrets not looked at");
            r.all = false;
            continue;
        }
        if (text.find("v1:") == std::string::npos) continue;
        if (json_util::newer_schema(nlohmann::json::parse(text, nullptr, false), SEALED_SCHEMA)) {
            say(lines, 'I', name + ": of a newer version, left as it is");
            continue;
        }
        const auto now = key_of(APP_NAME), before = key_of(FORMER_NAME);
        if (!now || !before) {
            say(lines, 'W', name + ": the console's key cannot be had, its secrets left as they are");
            r.all = false;
            continue;
        }
        std::string out;
        size_t      from = 0, current = 0, done = 0, unreadable = 0;
        for (size_t at = text.find("v1:"), end; at != std::string::npos; at = text.find("v1:", end)) {
            end = box_end(text, at);
            if (at > 0 && std::isalnum((unsigned char)text[at - 1])) continue;   // inside a word ("rev1:…")
            const std::string box = text.substr(at, end - at);
            if (secret_box::open(box, *now)) {
                current++;
                continue;
            }
            const auto secret = secret_box::open_as(FORMER_ID, box, *before);
            const auto again  = secret ? secret_box::seal(*secret) : std::nullopt;
            if (!again) {
                unreadable++;
                continue;
            }
            out.append(text, from, at - from).append(*again);
            from = end;
            done++;
        }
        out.append(text, from);
        r.unreadable += unreadable;
        say(lines, 'V', name + ": " + std::to_string(current) + " secrets of this app, " + std::to_string(done) + " of the earlier name, " +
                            std::to_string(unreadable) + " unreadable");
        if (unreadable) say(lines, 'W', name + ": " + std::to_string(unreadable) + " secrets this console cannot open, left as they are");
        if (!done) continue;
        std::string why;
        if (!paths::atomic_write(file, out, &why)) {
            say(lines, 'W', name + ": secrets not sealed again (" + why + "), left as they are; tried again at the next start");
            r.all = false;
            continue;
        }
        r.resealed += done;
        say(lines, 'I', name + ": " + std::to_string(done) + " secrets sealed again under the new name");
    }
    return r;
}

size_t tidy(const std::string& data_dir, const std::string& sd_root, Lines* lines)
{
    size_t done = theme_choice(data_dir, lines);
    done += console_name(data_dir, lines);
    done += theme_files(data_dir, lines);
    done += boreale_files(sd_root, lines);
    done += sphaira_file(sd_root, lines);
    if (const std::string ini = lantern_app::dump_dirs_config_path(sd_root, lantern_app::LauncherId::SeedSwap); !ini.empty())
        done += move_or_drop(ini + ".playshelf.bak", ini + "." APP_ID ".bak", "seedswap's config.ini.playshelf.bak", lines);
    return done;
}

bool is_our_nro(const std::string& path)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    // The NRO header ("NRO0" at 0x10, the program's size at 0x18), then the
    // assets ("ASET"; the NACP's place at 0x18 of them, its size at 0x20). A
    // NACP starts with 16 languages of a name (0x200) and an author (0x100).
    unsigned char header[0x20], assets[0x28];
    std::vector<unsigned char> titles(0x3000);
    bool ok = read_at(f, 0, header, sizeof(header)) && std::memcmp(header + 0x10, "NRO0", 4) == 0;
    const uint32_t program = ok ? word(header + 0x18) : 0;
    ok = ok && program < 0x10000000 && read_at(f, (long)program, assets, sizeof(assets)) && std::memcmp(assets, "ASET", 4) == 0;
    const uint32_t nacp = ok ? word(assets + 0x18) : 0, size = ok ? word(assets + 0x20) : 0;
    ok = ok && nacp < 0x10000000 && size >= titles.size() && read_at(f, (long)(program + nacp), titles.data(), titles.size());
    std::fclose(f);
    if (!ok) return false;
    // The first language with a name; a build fills them all.
    for (size_t at = 0; at < titles.size(); at += 0x300) {
        const char* name   = (const char*)titles.data() + at;
        const char* author = name + 0x200;
        if (!*name) continue;
        return std::string(name, strnlen(name, 0x200)) == FORMER_NAME && std::string(author, strnlen(author, 0x100)) == AUTHOR;
    }
    return false;
}

size_t remove_app(const std::string& sd_root, const std::string& self, Lines* lines)
{
    const std::string dir = "/switch/playshelf";
    if (self.empty() || !paths::file_exists(join(sd_root, self))) return 0;
    size_t gone = 0, in_folder = 0;
    // In its folder or alone in /switch/, with what the updates left beside it (util/rollback).
    for (const std::string& nro : { dir + "/playshelf.nro", std::string("/switch/playshelf.nro") })
        for (const char* suffix : { "", ".previous", ".old" }) {
            const std::string file = nro + suffix;
            if (lower(self) == file || !paths::file_exists(join(sd_root, file))) continue;
            if (is_our_nro(join(sd_root, file))) {
                const size_t one = remove_file(join(sd_root, file), file, lines);
                gone += one;
                if (file.starts_with(dir + "/")) in_folder += one;
            } else {
                say(lines, 'D', file + ": not ours, left as it is");
            }
        }
    if (!in_folder) return gone;
    // The licence our zip put beside it goes when nothing else is there.
    const std::string folder = join(sd_root, dir), licence = folder + "/LICENSE.txt";
    auto files = paths::list_files(folder, "");   // "." and ".." with them
    std::erase_if(files, [](const std::string& f) { return f == "." || f == ".."; });
    if (files.size() == 1 && lower(files[0]) == "license.txt") gone += remove_file(licence, dir + "/LICENSE.txt", lines);
    if (rmdir(folder.c_str()) == 0) say(lines, 'I', dir + ": removed, nothing left in it");
    return gone;
}

}   // namespace from_playshelf
