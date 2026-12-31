// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_server_saves.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <initializer_list>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <zlib.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "core/local_time.h"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace sim_server_saves
{
namespace
{
// The demo's games (tools/web_demo_games.json, their ids by their order there).
constexpr const char* COPPER_CANYON = "0100DE0000020000";
constexpr const char* LANTERNS      = "0100DE0000030000";
constexpr const char* MOSS_MORTAR   = "0100DE0000050000";
constexpr const char* ORBIT_KITCHEN = "0100DE0000070000";
constexpr const char* PLAYER        = "Noor";   // the demo's account
constexpr const char* PLAYER_UID    = "00000000000000010000000000000001";
constexpr int         HOUR = 3600, DAY = 24 * HOUR;

struct Kept
{
    std::string title_id, id, created, note, bytes;
    // What its upload's document said, for one sent that way.
    std::string asked{};
};

struct Shelf
{
    std::mutex        lock;
    bool              started = false;
    int               sent = 0;
    std::vector<Kept> saves;
    // The uploads under way, by their id: what each was opened with, and its title.
    std::map<std::string, Kept> uploads;
};

std::string utc(std::time_t t)
{
    char out[32];
    std::strftime(out, sizeof out, "%Y-%m-%dT%H:%M:00Z", std::gmtime(&t));
    return out;
}

std::time_t console_now()
{
    u64 clock = 0;   // the simulated console's (PULKA_SIM_NOW)
    time_local_now(&clock, nullptr);
    return (std::time_t)clock;
}

// A made-up save's file: bytes that do not compress, the same at every run.
std::string made_up(size_t size, uint32_t seed)
{
    std::string out(size, '\0');
    for (char& c : out) {
        seed = seed * 1664525u + 1013904223u;
        c = (char)(seed >> 24);
    }
    return out;
}

// The archive of a save made of one such file, stored as it is (nothing in it
// compresses). Made in memory: in a browser, each read or write of a file waits
// for the page's thread, and packing the five saves in files took 20 s on a
// loaded machine.
std::string archive(size_t size, uint32_t seed)
{
    const std::string name = "progress.sav", data = made_up(size, seed);
    const uint32_t    crc = (uint32_t)crc32(0, reinterpret_cast<const Bytef*>(data.data()), (uInt)data.size());
    const auto        put = [](std::string& out, std::initializer_list<std::pair<uint32_t, int>> fields) {
        for (const auto& [value, bytes] : fields)
            for (int i = 0; i < bytes; i++) out += (char)(value >> (8 * i));
    };
    // What the file's own header and its line in the directory both say:
    // version 2.0, no flag, stored, 1980-01-01, sizes, no extra field.
    std::string both;
    put(both, { { 20, 2 }, { 0, 2 }, { 0, 2 }, { 0, 2 }, { 0x21, 2 }, { crc, 4 }, { (uint32_t)size, 4 }, { (uint32_t)size, 4 },
                { (uint32_t)name.size(), 2 }, { 0, 2 } });
    std::string out;
    put(out, { { 0x04034b50, 4 } });
    out += both + name + data;
    const uint32_t at = (uint32_t)out.size();
    put(out, { { 0x02014b50, 4 }, { 20, 2 } });
    out += both;
    put(out, { { 0, 2 }, { 0, 2 }, { 0, 2 }, { 0, 4 }, { 0, 4 } });
    out += name;
    const uint32_t directory = (uint32_t)out.size() - at;
    put(out, { { 0x06054b50, 4 }, { 0, 2 }, { 0, 2 }, { 1, 2 }, { 1, 2 }, { directory, 4 }, { at, 4 }, { 0, 2 } });
    return out;
}

// The notes are how far the game was: the same in every language.
void begin(Shelf& s)
{
    if (s.started) return;
    s.started = true;
    const std::time_t now = console_now();
    s.saves = { { COPPER_CANYON, "s_1", utc(now - 3 * HOUR), "", archive(180'000, 1) },
                { LANTERNS, "s_2", utc(now - 6 * DAY - 2 * HOUR), "", archive(420'000, 2) },
                { MOSS_MORTAR, "s_5", utc(now - 1 * DAY + 4 * HOUR), "88 %", archive(930'000, 5) },
                { MOSS_MORTAR, "s_4", utc(now - 9 * DAY - 5 * HOUR), "64 %", archive(870'000, 4) },
                { MOSS_MORTAR, "s_3", utc(now - 23 * DAY + 3 * HOUR), "31 %", archive(710'000, 3) } };
}

Shelf& shelf()
{
    static Shelf s;
    return s;
}

std::string header_of(const lantern::Request& r, std::string_view name)
{
    for (const lantern::Header& h : r.headers)
        if (h.name == name) return std::string(h.value);
    return "";
}

// A text sent percent-encoded (§ 9.2).
std::string decoded(const std::string& text)
{
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '%' && i + 2 < text.size()) {
            out += (char)std::strtol(text.substr(i + 1, 2).c_str(), nullptr, 16);
            i += 2;
        } else
            out += text[i];
    }
    return out;
}

nlohmann::json entry(const Kept& k)
{
    Sha256 sum;
    sum.update(k.bytes);
    nlohmann::json j{ { "platform", "switch" }, { "title_id", k.title_id }, { "save_id", k.id }, { "created", k.created }, { "size", k.bytes.size() },
                      { "sha256", sum.hex() }, { "kind", "account" }, { "profile", PLAYER }, { "device", "Living room Switch" } };
    if (!k.note.empty()) j["note"] = k.note;
    if (const auto asked = nlohmann::json::parse(k.asked, nullptr, false); asked.is_object()) {
        j.erase("profile");   // sealed, not told
        for (const char* key : { "kind", "game_version_code", "encryption", "parents", "sealed" })
            if (asked.contains(key)) j[key] = asked[key];
    }
    return j;
}

Answer problem(uint16_t status, const char* code) { return { status, nlohmann::json{ { "status", status }, { "code", code } }.dump() }; }
}   // namespace

Answer answer(const lantern::Request& r, const std::string& rest)
{
    Shelf&                s = shelf();
    const std::lock_guard hold(s.lock);
    begin(s);
    if (rest.empty()) {
        nlohmann::json list = nlohmann::json::array();
        for (const Kept& k : s.saves) list.push_back(entry(k));
        return { 200, nlohmann::json{ { "schema", 1 }, { "saves", list } }.dump() };
    }
    const size_t      slash = rest.find('/', 1);
    const std::string title = rest.substr(1, slash == std::string::npos ? std::string::npos : slash - 1);
    if (slash == std::string::npos) {
        if (r.method != lantern::Method::post) return problem(404, "not_found");
        Kept k{ title, "s_new_" + std::to_string(++s.sent), utc(console_now()), decoded(header_of(r, "Lantern-Note")),
                std::string(reinterpret_cast<const char*>(r.body.data()), r.body.size()) };
        nlohmann::json said = entry(k);
        said["schema"] = 1;
        s.saves.insert(s.saves.begin(), std::move(k));
        return { 201, said.dump() };
    }
    const std::string id = rest.substr(slash + 1);
    // § 9.3, in one chunk: a simulated console's saves are small.
    if (id == "uploads" && r.method == lantern::Method::post) {
        const std::string name = "u_" + std::to_string(++s.sent);
        s.uploads[name] = Kept{ title, "", "", "", "", std::string(reinterpret_cast<const char*>(r.body.data()), r.body.size()) };
        std::string url(r.url.substr(0, r.url.find('?')));
        return { 201, nlohmann::json{ { "schema", 1 }, { "upload", url + "/" + name }, { "chunk_size", 16777216 }, { "offset", 0 },
                                      { "expires", utc(console_now() + DAY) } }.dump() };
    }
    if (id.starts_with("uploads/")) {
        const auto at = s.uploads.find(id.substr(8));
        if (at == s.uploads.end()) return problem(404, "not_found");
        if (r.method == lantern::Method::delete_) {
            s.uploads.erase(at);
            return { 204, "" };
        }
        if (r.method != lantern::Method::patch) return problem(405, "method_not_allowed");
        Kept k = at->second;
        s.uploads.erase(at);
        k.id = "s_new_" + std::to_string(++s.sent);
        k.created = utc(console_now());
        k.bytes.assign(reinterpret_cast<const char*>(r.body.data()), r.body.size());
        nlohmann::json said = entry(k);
        said["schema"] = 1;
        s.saves.insert(s.saves.begin(), std::move(k));
        return { 201, said.dump() };
    }
    const auto        found = std::ranges::find_if(s.saves, [&](const Kept& k) { return k.title_id == title && k.id == id; });
    if (found == s.saves.end()) return problem(404, "not_found");
    if (r.method == lantern::Method::delete_) {
        s.saves.erase(found);
        return { 204, "" };
    }
    return { 200, found->bytes };
}

void seed_console()
{
    const std::string saves = paths::data_dir() + "/sim_console/saves";
    if (!paths::ensure_dir(saves) || !paths::atomic_write(saves + "/users.txt", std::string(PLAYER_UID) + " " + PLAYER + "\n")) return;
    uint32_t seed = 10;
    for (const char* game : { LANTERNS, MOSS_MORTAR, ORBIT_KITCHEN }) {
        // The console's folders are in lower case (sim_saves.cpp).
        std::string id = game;
        std::ranges::transform(id, id.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; });
        const std::string dir = saves + "/" + PLAYER_UID + "/" + id;
        if (paths::ensure_dir(dir)) (void)paths::atomic_write(dir + "/progress.sav", made_up(900'000, seed++));
    }
}

}   // namespace sim_server_saves
