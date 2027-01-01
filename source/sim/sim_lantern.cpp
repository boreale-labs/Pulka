// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_lantern.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <vector>

#include <aurore/cadran/ui/live_prefs.hpp>
#include <aurore/extern/nlohmann/json.hpp>
#include <lantern/lantern.hpp>

#include "action/peer_flow.hpp"
#include "core/local_time.h"
#include "core/sim_env.h"
#include "core/sys_platform.h"
#include "sim/sim_demo.hpp"
#include "sim/sim_demo_text.hpp"
#include "sim/sim_lantern_pickups.hpp"
#include "sim/sim_lantern_wishes.hpp"
#include "sim/sim_lantern_second.hpp"
#include "sim/sim_lantern_telemetry.hpp"
#include "sim/sim_line.hpp"
#include "sim/sim_maintenance.hpp"
#include "sim/sim_mirrors.hpp"
#include "sim/sim_rich_messages.hpp"
#include "sim/sim_server_saves.hpp"
#include "ui/ui.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace sim_lantern
{
namespace
{
constexpr size_t SLICE = 32u << 10;

bool read_file(const std::string& path, std::string* out)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    out->clear();
    char buf[8192];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out->append(buf, n);
    std::fclose(f);
    return true;
}

bool size_of(const std::string& path, uint64_t* size)
{
    struct stat st;
    if (::stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    *size = (uint64_t)st.st_size;
    return true;
}

// Waits until `until`, or until the app quits: a slice at a slow speed takes many seconds, and a real server's bytes
// stop coming as soon as the download lets go of it. One long sleep kept the worker past the wait at the exit.
void wait_until(std::chrono::steady_clock::time_point until)
{
    using Clock = std::chrono::steady_clock;
    while (!ui::quitting()) {
        const auto left = until - Clock::now();
        if (left <= Clock::duration::zero()) return;
        std::this_thread::sleep_for(std::min<Clock::duration>(left, std::chrono::milliseconds(50)));
    }
}

// As long as `n` bytes take at the simulated speed: each connection's, or shared by all of a server's when two give a
// package at once.
void pace(size_t n, bool of_first)
{
    using Clock = std::chrono::steady_clock;
    const long long kbs = sim_env_int("PULKA_SIM_SPEED", 96, 0, 1000000);
    if (kbs <= 0) return;
    const auto takes = std::chrono::microseconds((long long)n * 1000000 / (kbs * 1024));
    if (!second::together()) return wait_until(Clock::now() + takes);
    static std::mutex                       lock;
    static std::array<Clock::time_point, 2> free;   // when each one's line is
    Clock::time_point                       until;
    {
        const std::lock_guard g(lock);
        Clock::time_point&    of = free[of_first ? 0 : 1];
        until = of = std::max(of, Clock::now()) + takes;
    }
    wait_until(until);
}

std::string header_of(const lantern::Request& r, std::string_view name)
{
    for (const lantern::Header& h : r.headers)
        if (h.name == name) return std::string(h.value);
    return "";
}

// ---- the console beside this one (PULKA_SIM_PEER)

constexpr const char* PEER_HOST = "192.168.1.24";
constexpr const char* PEER_UID  = "5b1d7c3e-2f4a-4c86-9e0b-7a6d5c4b3a29";

std::string peer_mode()
{
    const char* mode = sim_env("PULKA_SIM_PEER");
    return mode ? mode : "";
}

// The server's list: with a Switch 2 as the other console, it has the same
// homebrew for it too.
std::string homebrew_list() { return sim_demo::dir() + (peer_mode() == "switch2" ? "/lantern/homebrew-switch2.json" : "/lantern/homebrew.json"); }

// Its apps: a `nup` for a simulated Switch 2 alone, a Switch 1 is served that game as a package.
std::string apps_list(const std::string& dir) { return dir + (sys_platform_get_is_switch2() ? "/lantern/apps.json" : "/lantern/apps-switch1.json"); }

// What stands for its public key: only its SHA-256 is looked at.
constexpr std::string_view PEER_KEY = "the demo console's key", PEER_OLD_KEY = "the key it had before";

// The demo server's grants, signed with a key of the demo's.
constexpr lantern::Ed25519Seed GRANT_SEED{ 0xde, 0x40 };

std::string handshake_with_peers(const std::string& text)
{
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) return text;
    lantern::String key;
    const auto      pub = lantern::ed25519_public_key(GRANT_SEED);
    lantern::base64_encode(std::span<const std::uint8_t>(pub.data(), pub.size()), key);
    doc["features"]["peers"] = 1;
    doc["peers"]             = { { "key", std::string(key.data(), key.size()) }, { "grant_lifetime", 600 } };
    return doc.dump();
}

// The demo's homebrew package with this SHA-256, or its game's when it has mirrors: its file under dir().
std::string blob_file(const std::string& sha256, uint64_t* size)
{
    if (const std::string game = mirrors::file(sha256); !game.empty() && size_of(game, size)) return game;
    std::string text;
    if (!read_file(homebrew_list(), &text)) return "";
    const auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("items")) return "";
    for (const auto& item : doc["items"]) {
        const auto package = item.value("package", nlohmann::json::object());
        const std::string path = sim_demo::dir() + package.value("file", std::string());
        if (package.value("sha256", std::string()) == sha256 && size_of(path, size)) return path;
    }
    return "";
}

std::string grant_answer(const std::string& sha256)
{
    uint64_t   size   = 0;
    const auto digest = lantern::digest_from_hex(sha256);
    if (!digest || blob_file(sha256, &size).empty()) return "";
    const std::time_t until = std::time(nullptr) + 600;
    const auto        grant = lantern::make_grant(GRANT_SEED, DEMO_UID, *digest, size, (std::int64_t)until);
    if (!grant) return "";
    char expires[32];
    std::strftime(expires, sizeof expires, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&until));
    nlohmann::json out{ { "schema", 1 }, { "sha256", sha256 }, { "size", size },
                        { "grant", std::string(grant->data(), grant->size()) }, { "expires", expires } };
    for (const std::string& url : mirrors::sources(sha256)) out["sources"].push_back({ { "url", url } });
    return out.dump();
}

// ---- signing in to the demo (PULKA_SIM_SIGN_IN)

std::string sign_in_mode()
{
    const char* mode = sim_env("PULKA_SIM_SIGN_IN");
    return mode ? mode : "";
}

// What stands for the demo's public key, and the one it had before.
constexpr std::string_view DEMO_KEY = "the demo server's key", SECOND_KEY = "the second server's key", MIRROR_KEY = "the mirrors' key";
constexpr const char*      TOKEN = "demo-token";
constexpr const char*      CLOSED_TOKEN = "demo-closed-token";
constexpr const char*      EARLY_TOKEN = "demo-early-token";   // from before the account was asked for
constexpr const char*      OLD_TOKEN = "demo-old-token";       // from before the encrypted backups were
constexpr const char*      UNSENT_TOKEN = "demo-unsent-token"; // from before the games sent to a console were
constexpr const char*      UNWISHED_TOKEN = "demo-unwished-token"; // from before the account's wish list was

// PULKA_SIM_BACKUPS: "" the demo takes Pulka's encrypted backups; "slow" it
// takes several seconds to receive one; "closed" no new ones; "off" it does not offer them; "old" the console starts with an
// access from before they were asked for.
std::string backups_mode()
{
    const char* mode = sim_env("PULKA_SIM_BACKUPS");
    return mode ? mode : "";
}

// The access kept for the demo and the questions asked about its code. A
// transport and a store are made for each operation, on any thread.
struct SignIn
{
    std::mutex                          lock;
    bool                                started = false;
    std::optional<lantern::Credentials> kept;
    int                                 asked = 0;
    bool                                approved = false;   // a code was: the next one waits, for an invitation
    bool                                invited = false;
};
SignIn& signing()
{
    static SignIn s;
    const std::lock_guard hold(s.lock);
    if (!s.started) {
        s.started = true;
        if (signed_in_at_start()) {
            lantern::Credentials c;
            c.token = sign_in_mode().empty() ? (backups_mode() == "old" ? OLD_TOKEN : pickups::old() ? UNSENT_TOKEN : wishes::old() ? UNWISHED_TOKEN : TOKEN) : sign_in_mode() == "early" ? EARLY_TOKEN : CLOSED_TOKEN;
            if (mirrors::there()) c.key = mirrors::console_key();   // a permit is for a console with one
            s.kept = std::move(c);
        }
    }
    return s;
}

// The demo's handshake, with the pairing it offers.
std::string handshake_with_pairing(const std::string& text)
{
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) return text;
    doc["features"]["pairing"]    = 1;
    doc["features"]["signatures"] = 1;
    return doc.dump();
}

// The handshake of an access that cannot read its account.
std::string handshake_without_account(const std::string& text)
{
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) return text;
    doc["account"]["scopes"] = { "library" };
    return doc.dump();
}

// The rights of an access, and of the account (which `old` ones do not have all of).
nlohmann::json rights(bool backups, bool sent = pickups::offered(), bool wished = wishes::offered())
{
    nlohmann::json out = { "library", "saves", "requests", "account", "messages" };
    if (backups) out.push_back("app_backups");
    if (sent) out.push_back("pickups");
    if (wished) out.insert(out.end(), { "sync.read", "sync.write" });
    return out;
}

std::string messages_mode()
{
    const char* mode = sim_env("PULKA_SIM_MESSAGES");
    return mode ? mode : "";
}

// The handshake, with the encrypted backups (§ 9.5) when this access has the
// right to them.
std::string handshake_with_backups(const std::string& text, bool may)
{
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) return text;
    doc["features"]["app_backups"] = may ? 1 : 0;
    doc["features"]["saves"]       = 1;
    doc["account"]["scopes"]       = rights(may, false, false);
    // It takes the saves the console encrypts, and keeps their line (§ 9.6).
    doc["features"]["encrypted_saves"] = 1;
    doc["limits"].update({ { "save_lineage", true }, { "save_body", 8388608 }, { "save_size", 1073741824 }, { "saves_kept_per_title", 10 },
                           { "saves_total_size", 2147483648u } });
    if (may) doc["limits"].update({ { "app_backup_size", 8388608 }, { "app_backups_kept", 10 }, { "app_backups_new", backups_mode() != "closed" } });
    if (messages_mode() == "rich") doc["limits"].update(rich::limits());
    return doc.dump();
}

// PULKA_SIM_SERVICES=proposed|required: what it asks of the encrypted backups and
// the saves (SPEC.md § 5.12); unset: nothing.
std::string handshake_with_services(const std::string& text)
{
    const char*       value = sim_env("PULKA_SIM_SERVICES");
    const std::string how   = value ? value : "";
    if (how != "proposed" && how != "required") return text;
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) return text;
    nlohmann::json asked = { { "required", nlohmann::json::array() }, { "proposed", nlohmann::json::array() } };
    asked[how]           = { "app_backups", "saves" };
    doc["asks"]["services"] = asked;
    return doc.dump();
}

// PULKA_SIM_SUSPENDED=reason: the person who runs the server says why and until
// when, and leaves their messages open (SPEC.md § 5.11). Any other value: a
// server of before, which says nothing of it.
bool suspension_explained() { return std::string_view(sim_env("PULKA_SIM_SUSPENDED")) == "reason"; }

std::string utc(std::time_t t);

std::time_t console_now();

// The handshake of an access that is suspended.
std::string handshake_suspended(const std::string& text)
{
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) return text;
    doc["account"]["state"] = "frozen";
    if (suspension_explained())
        doc["account"]["suspension"] = { { "of", "account" },
                                         { "reason", "Library closed while I sort it out. Write to me here." },
                                         { "language", "en" },
                                         // Five days after the screens' own clock, so their words do not change with the day.
                                         { "until", utc(console_now() + 5 * 24 * 3600) } };
    return doc.dump();
}

// The handshake, welcoming in the app's language.
std::string handshake_welcoming(const std::string& text)
{
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object()) return text;
    doc["motd"] = sim_demo_text::motd(live_prefs::locale());
    return doc.dump();
}

std::string utc(std::time_t t)
{
    char out[32];
    std::strftime(out, sizeof out, "%Y-%m-%dT%H:%M:00Z", std::gmtime(&t));
    return out;
}

// The demo's account (§ 5.8), its activity cleared once it was asked to, and
// whether it agreed to say which messages it saw.
struct Account
{
    std::mutex lock;
    bool       cleared = false;
    bool       views = false;
};
Account& account()
{
    static Account a;
    return a;
}

nlohmann::json device(const char* id, const std::string& name, const char* app, std::time_t used)
{
    return { { "id", id }, { "device", name }, { "app", { { "name", app }, { "version", "1.0.0" } } }, { "scopes", { "library", "account", "messages" } },
             { "bound", true }, { "created", "2026-10-30T18:00:00Z" }, { "last_used", utc(used) } };
}

nlohmann::json activity(const char* id, const char* kind, std::time_t when, const char* title_id = "", const char* name = "")
{
    nlohmann::json j{ { "id", id }, { "kind", kind }, { "time", utc(when) }, { "device", "Living room Switch" } };
    if (*title_id) j.update({ { "platform", "switch" }, { "title_id", title_id } });
    if (*name) j["name"] = name;
    return j;
}

size_t messages_unread();   // with the messages, below

// `path` past "/account", "" for a route there is none of.
std::string account_answer(const std::string& path, bool early, bool old, bool unsent, bool unwished)
{
    u64 clock = 0;   // the simulated console's (PULKA_SIM_NOW), so its screens do not change with the day
    time_local_now(&clock, nullptr);
    const std::time_t now = (std::time_t)clock;
    nlohmann::json    mine = device("d_1", "Living room Switch", "Pulka", now);
    mine["current"] = true;
    if (early) mine["scopes"] = { "library" };
    else mine["scopes"] = rights(!old && backups_mode() != "off", pickups::offered() && !unsent, wishes::offered() && !unwished);
    if (path.empty()) {
        nlohmann::json doc{ { "schema", 1 }, { "name", "Noor" }, { "state", "active" }, { "created", "2026-10-30T18:00:00Z" },
                            { "device", mine }, { "totals", nlohmann::json::object() } };
        if (!early) {
            doc["scopes"]            = rights(backups_mode() != "off");
            doc["totals"]["unread"]  = messages_unread();
            doc["totals"]["devices"] = 2;
            if (messages_mode() == "rich") {
                const std::lock_guard hold(account().lock);
                doc["views"] = account().views;
            }
        }
        return doc.dump();
    }
    if (path == "/devices")
        return nlohmann::json{ { "schema", 1 }, { "total", 2 }, { "next", nullptr },
                               { "items", { mine, device("d_2", "Noor's tablet", "ExampleShelf", now - 26 * 3600) } } }.dump();
    if (path != "/activity") return "";
    const std::lock_guard hold(account().lock);
    nlohmann::json        items = nlohmann::json::array();
    if (!account().cleared)
        items = { activity("a_3", "download", now - 40 * 60, "0100DE0000010000", "Starlight Garden"),
                  activity("a_2", "save", now - 3 * 3600, "0100DE0000020000", "Copper Canyon Rally"), activity("a_1", "signed_in", now - 4 * 24 * 3600) };
    return nlohmann::json{ { "schema", 1 }, { "total", items.size() }, { "next", nullptr }, { "items", items } }.dump();
}

// ---- the demo's messages (§ 5.9, PULKA_SIM_MESSAGES)

// The conversation, the oldest first, and what was read of it.
struct Mailbox
{
    std::mutex                  lock;
    bool                        started = false;
    std::vector<nlohmann::json> messages;
    size_t                      read = 0;   // how many of the oldest ones
    int                         written = 0;
};

std::time_t console_now()
{
    u64 clock = 0;
    time_local_now(&clock, nullptr);
    return (std::time_t)clock;
}

Mailbox& mailbox()
{
    static Mailbox m;
    const std::lock_guard hold(m.lock);
    if (m.started) return m;
    m.started = true;
    if (messages_mode() == "empty") return m;
    const std::time_t now = console_now();
    // Enough of them for a second page.
    for (int i = 0; i < 56; i++)
        m.messages.push_back({ { "id", "m_old_" + std::to_string(i) }, { "from", i % 2 ? "server" : "account" }, { "created", utc(now - (90 - i) * 24 * 3600) },
                               { "body", i % 2 ? "Done, it is on the shelf." : "Could you add one more puzzle game?" } });
    m.messages.push_back({ { "id", "m_1" }, { "from", "server" }, { "announcement", true }, { "level", "important" }, { "author", "Camille" },
                           { "created", utc(now - 26 * 3600) },
                           { "body", "The shelf moves to a new disk on Saturday, from 10:00 to noon.\nDownloads stop meanwhile and go on by themselves afterwards." } });
    m.messages.push_back({ { "id", "m_2" }, { "from", "account" }, { "device", "Living room Switch" }, { "created", utc(now - 3 * 3600) },
                           { "body", "The last update of this one stops at 80 %. Is the file whole?" },
                           { "subject", { { "kind", "title" }, { "platform", "switch" }, { "title_id", "0100DE0000010000" } } } });
    m.messages.push_back({ { "id", "m_3" }, { "from", "server" }, { "author", "Camille" }, { "reply_to", "m_2" }, { "created", utc(now - 40 * 60) },
                           { "body", "It was not, thank you! I put it back: try again, it should go through now." } });
    m.read = m.messages.size() - (messages_mode() == "new" ? 1 : 0);
    if (messages_mode() == "rich")   // none of these is read
        for (nlohmann::json& r : rich::messages(now)) m.messages.push_back(std::move(r));
    return m;
}

size_t messages_unread()
{
    Mailbox&              box = mailbox();
    const std::lock_guard hold(box.lock);
    size_t                n = 0;
    for (size_t i = box.read; i < box.messages.size(); i++) n += box.messages[i]["from"] == "server";
    return n;
}

struct Answer
{
    uint16_t    status = 200;
    std::string body;
};

Answer problem(uint16_t status, const char* code) { return { status, nlohmann::json{ { "status", status }, { "code", code } }.dump() }; }

// `path` past "/messages".
Answer messages_answer(const lantern::Request& r, const std::string& path, const std::string& query)
{
    const std::string mode = messages_mode();
    if (mode == "off") return problem(404, "not_found");
    if (mode == "refused") return problem(403, "forbidden");
    Mailbox&              box = mailbox();
    const std::lock_guard hold(box.lock);
    const auto            asked = nlohmann::json::parse(std::string(reinterpret_cast<const char*>(r.body.data()), r.body.size()), nullptr, false);
    const auto            place = [&box](const std::string& id) {
        size_t i = 0;
        while (i < box.messages.size() && box.messages[i]["id"] != id) i++;
        return i;
    };
    if (r.method == lantern::Method::delete_) {
        const size_t at = place(path.empty() ? "" : path.substr(1));
        if (at == box.messages.size()) return problem(404, "not_found");
        box.messages.erase(box.messages.begin() + (std::ptrdiff_t)at);
        if (box.read > at) box.read--;
        return { 204, "" };
    }
    if (r.method == lantern::Method::post && path == "/read") {
        if (asked.is_object() && asked.contains("seen") && !asked.contains("up_to")) return { 204, "" };
        const size_t at = asked.is_object() ? place(asked.value("up_to", std::string())) : box.messages.size();
        if (at == box.messages.size()) return problem(404, "not_found");
        box.read = std::max(box.read, at + 1);
        return { 204, "" };
    }
    if (r.method == lantern::Method::put && path.ends_with("/answer")) {
        const size_t at = place(path.substr(1, path.rfind('/') - 1));
        if (at == box.messages.size() || !asked.is_object()) return problem(404, "not_found");
        for (nlohmann::json& a : box.messages[at]["actions"])
            if (a["kind"] == "answer") a["chosen"] = asked.value("choice", std::string());
        return { 204, "" };
    }
    if (r.method == lantern::Method::post) {
        if (mode == "busy") return problem(429, "slow_down");
        if (!asked.is_object()) return problem(400, "invalid");
        nlohmann::json m{ { "schema", 1 }, { "id", "m_new_" + std::to_string(++box.written) }, { "from", "account" }, { "device", "Living room Switch" },
                          { "created", utc(console_now()) }, { "body", asked.value("body", std::string()) } };
        box.messages.push_back(m);
        return { 200, m.dump() };
    }
    // The newest first, `size` of them from `skip`, which is the cursor.
    size_t size = 50, skip = 0;
    if (const size_t at = query.find("page_size="); at != std::string::npos) size = std::strtoul(query.c_str() + at + 10, nullptr, 10);
    if (const size_t at = query.find("cursor="); at != std::string::npos) skip = std::strtoul(query.c_str() + at + 7, nullptr, 10);
    nlohmann::json items = nlohmann::json::array();
    size_t         unread = 0;
    for (size_t i = box.read; i < box.messages.size(); i++) unread += box.messages[i]["from"] == "server";
    for (size_t n = skip; n < box.messages.size() && items.size() < size; n++) {
        const size_t   i = box.messages.size() - 1 - n;
        nlohmann::json m = box.messages[i];
        if (m["from"] == "server") m["read"] = i < box.read;
        items.push_back(m);
    }
    const size_t   end = skip + items.size();
    nlohmann::json doc{ { "schema", 1 }, { "total", box.messages.size() }, { "unread", unread }, { "items", items } };
    if (end < box.messages.size()) doc["next"] = std::to_string(end);
    else doc["next"] = nullptr;
    return { 200, doc.dump() };
}

// ---- Pulka's encrypted backups on the demo (§ 9.5, PULKA_SIM_BACKUPS), kept
// from one run to the next in <data folder>/sim_lantern/

struct Backup
{
    std::string file, id, key_id;
    std::time_t created = 0;
};

std::string backups_dir() { return paths::data_dir() + "/sim_lantern"; }

// Each a file <id>.<key id>.<created>.bak of the encrypted bytes.
std::vector<Backup> backups_kept()
{
    std::vector<Backup> out;
    for (const std::string& name : paths::list_files(backups_dir(), ".bak")) {
        const size_t a = name.find('.'), b = name.find('.', a + 1);
        if (a == std::string::npos || b == std::string::npos) continue;
        out.push_back({ backups_dir() + "/" + name, name.substr(0, a), name.substr(a + 1, b - a - 1), (std::time_t)std::atoll(name.c_str() + b + 1) });
    }
    return out;
}

nlohmann::json backup_entry(const Backup& k)
{
    std::string bytes;
    read_file(k.file, &bytes);
    Sha256 sum;
    sum.update(bytes);
    return { { "platform", "switch" }, { "homebrew", "dev.boreale.pulka" }, { "backup_id", k.id }, { "created", utc(k.created) },
             { "size", bytes.size() }, { "sha256", sum.hex() }, { "device", "Living room Switch" }, { "device_id", "d_1" },
             { "encryption", { { "scheme", "lantern-app-e2e-1" }, { "key_id", k.key_id } } } };
}

// `rest` past "/app-backups": "" for the list, "/<homebrew>" or "/<homebrew>/<id>".
Answer backups_answer(const lantern::Request& r, const std::string& rest)
{
    static std::mutex     lock;
    const std::lock_guard hold(lock);
    const size_t              slash = rest.find('/', 1);
    const std::string         id = slash == std::string::npos ? "" : rest.substr(slash + 1);
    const std::vector<Backup> all = backups_kept();
    if (r.method == lantern::Method::post) {
        if (backups_mode() == "closed") return problem(403, "forbidden");
        const std::string how = header_of(r, "Lantern-Save-Encryption");
        const size_t      key = how.find("key_id=");
        std::string       bytes((size_t)r.source_size, '\0');
        // "slow": half of it read, then a wait, so that the screen shows it on its way.
        const size_t first = backups_mode() == "slow" ? bytes.size() / 2 : bytes.size();
        const auto   part = std::as_writable_bytes(std::span(bytes));
        if (!r.source || !r.source->read(0, part.first(first))) return problem(400, "bad_request");
        if (first < bytes.size()) {
            std::this_thread::sleep_for(std::chrono::seconds(8));
            if (!r.source->read(first, part.subspan(first))) return problem(400, "bad_request");
        }
        if (key == std::string::npos) return problem(422, "not_encrypted");
        int next = 1;
        for (const Backup& k : all) next = std::max(next, std::atoi(k.id.c_str() + 2) + 1);
        char name[16];
        std::snprintf(name, sizeof name, "b_%03d", next);
        Backup one{ "", name, how.substr(key + 7), console_now() };
        one.file = backups_dir() + "/" + one.id + "." + one.key_id + "." + std::to_string((long long)one.created) + ".bak";
        if (!paths::ensure_dir(backups_dir()) || !paths::atomic_write(one.file, bytes)) return problem(500, "storage");
        nlohmann::json said = backup_entry(one);
        said["schema"] = 1;
        return { 201, said.dump() };
    }
    if (r.method == lantern::Method::delete_) {
        for (const Backup& k : all)
            if (id.empty() || k.id == id) std::remove(k.file.c_str());
        return { 204, "" };
    }
    if (id.empty()) {
        nlohmann::json items = nlohmann::json::array();
        for (const Backup& k : all) items.push_back(backup_entry(k));
        return { 200, nlohmann::json{ { "schema", 1 }, { "items", items }, { "total", items.size() }, { "next", nullptr } }.dump() };
    }
    std::string bytes;
    for (const Backup& k : all)
        if (k.id == id && read_file(k.file, &bytes)) return { 200, bytes };
    return problem(404, "not_found");
}

// ---- the games this console asked for (§ 11): the demo's, then those asked
// for in this run.
struct Requests
{
    std::mutex     lock;
    nlohmann::json asked = nlohmann::json::array();
};

Answer requests_answer(const lantern::Request& r, const std::string& dir)
{
    static Requests kept;
    const std::lock_guard hold(kept.lock);
    if (r.method == lantern::Method::post) {
        const auto asked = nlohmann::json::parse(std::string(reinterpret_cast<const char*>(r.body.data()), r.body.size()), nullptr, false);
        if (!asked.is_object() || !asked.contains("title_id")) return problem(400, "bad_request");
        const std::string now = utc(std::time(nullptr));
        nlohmann::json    made{ { "id", "r_new_" + std::to_string(kept.asked.size() + 1) }, { "platform", "switch" },
                                { "title_id", asked["title_id"] }, { "status", "open" }, { "created", now }, { "updated", now } };
        kept.asked.push_back(made);
        return { 200, made.dump() };
    }
    std::string text;
    if (!read_file(dir + "/lantern/requests.json", &text)) return problem(404, "not_found");
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("requests")) return problem(404, "not_found");
    for (auto& one : doc["requests"])
        if (one.value("status", std::string()) == "declined") one["reason"] = sim_demo_text::declined_reason(live_prefs::locale());
    for (const auto& one : kept.asked) doc["requests"].push_back(one);
    return { 200, doc.dump() };
}

class DemoTransport final : public lantern::Transport
{
  public:
    [[nodiscard]] bool checks_addresses() const noexcept override { return true; }   // a server in http:// gets its client
    explicit DemoTransport(lantern::ServerTrust& trust) : trust_(trust) {}

    [[nodiscard]] bool streams_bodies() const noexcept override { return true; }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        const std::string url(r.url);
        const std::string origin = sim_demo::DEMO_ORIGIN;
        if (!peer_mode().empty() && url.contains(std::string("://") + PEER_HOST + ":")) return peer(r, h, url);
        if (mirrors::asked(url)) return mirror(r, h, url);
        if (second::there() && url.starts_with(second::origin()) && !sim_demo::dir().empty()) return second_server(r, h, url);
        if (!url.starts_with(origin) || sim_demo::dir().empty() || telemetry::down() || second::first_gone() || mirrors::away())
            return lantern::fail(lantern::Category::transport, "simulated: no connection");
        if (!trust_.accept({ reinterpret_cast<const std::uint8_t*>(DEMO_KEY.data()), DEMO_KEY.size() }, true))
            return lantern::fail(lantern::Category::refused, "simulated: the server's key is not the one pinned");
        std::string path = url.substr(origin.size());
        std::string query;
        if (const size_t q = path.find_first_of("?#"); q != std::string::npos) {
            query = path.substr(q + 1);
            path.resize(q);
        }
        const std::string dir = sim_demo::dir();
        if (path.contains("..")) return answer(h, 404, "{\"status\": 404}", "application/problem+json");
        // SPEC.md § 5.10: held, it answers the handshake, the pairing, the account and the telemetry alone
        if (telemetry::requires_some() && path.starts_with("/api/lantern/v1/") && !path.starts_with("/api/lantern/v1/account") &&
            !path.starts_with("/api/lantern/v1/telemetry") && !path.starts_with("/api/lantern/v1/pairing") && telemetry::holds())
            return refused_until_agreed(h);
        std::string body;
        // PULKA_SIM_SUSPENDED: the person who runs it suspended this console's access (SPEC.md § 4.2).
        if (sim_env("PULKA_SIM_SUSPENDED") && path.starts_with("/api/lantern/v1/") && !path.starts_with("/api/lantern/v1/pairing")
            && !(suspension_explained() && path.starts_with("/api/lantern/v1/messages"))) {
            const Answer a = problem(403, "account_frozen");
            return answer(h, a.status, a.body, "application/problem+json");
        }
        if (header_of(r, "Authorization").ends_with(CLOSED_TOKEN) || header_of(r, "Authorization").ends_with(second::TOKEN))
            return answer(h, 401, "{\"status\": 401, \"code\": \"unauthorized\"}", "application/problem+json");
        if (path != "/.well-known/lantern" && maintenance::closed(maintenance::Which::First)) return in_maintenance(h, maintenance::Which::First);
        if (path.starts_with(QUEUE) && line::there(line::Which::First)) return in_line(r, h, line::Which::First, path);
        const bool early = header_of(r, "Authorization").ends_with(EARLY_TOKEN);
        const bool old = header_of(r, "Authorization").ends_with(OLD_TOKEN);
        const bool unsent = header_of(r, "Authorization").ends_with(UNSENT_TOKEN);
        const bool unwished = header_of(r, "Authorization").ends_with(UNWISHED_TOKEN);
        const bool may_back_up = !early && !old && backups_mode() != "off";
        if (constexpr std::string_view mine = "/api/lantern/v1/account"; path.starts_with(mine)) {
            const std::string rest = path.substr(mine.size());
            if (r.method == lantern::Method::delete_) {
                if (rest == "/activity") {
                    const std::lock_guard hold(account().lock);
                    account().cleared = true;
                }
                if (rest == "/devices/current") telemetry::withdraw();
                return answer(h, 204, "", "application/json");
            }
            if (r.method == lantern::Method::patch && !early) {
                const auto asked = nlohmann::json::parse(std::string(reinterpret_cast<const char*>(r.body.data()), r.body.size()), nullptr, false);
                const std::lock_guard hold(account().lock);
                if (asked.is_object()) account().views = asked.value("views", account().views);
            }
            if (early && !rest.empty()) return answer(h, 403, "{\"status\": 403, \"code\": \"forbidden\"}", "application/problem+json");
            body = account_answer(rest, early, old, unsent, unwished);
            return body.empty() ? answer(h, 404, "{\"status\": 404}", "application/problem+json") : answer(h, 200, body, "application/json");
        }
        if (constexpr std::string_view messages = "/api/lantern/v1/messages"; path.starts_with(messages)) {
            if (constexpr std::string_view images = "/images/"; !early && path.substr(messages.size()).starts_with(images)) {
                const std::string picture = rich::picture(path.substr(messages.size() + images.size()));
                if (!picture.empty()) return answer(h, 200, picture, "image/jpeg");
            }
            const Answer a = early ? problem(403, "forbidden") : messages_answer(r, path.substr(messages.size()), query);
            if (a.status == 429 && h.on_status(429) && h.on_header("Retry-After", "120") && h.on_header("Content-Type", "application/problem+json")) {
                (void)h.on_body({ reinterpret_cast<const std::byte*>(a.body.data()), a.body.size() });
                return {};
            }
            return answer(h, a.status, a.body, a.status < 400 ? "application/json" : "application/problem+json");
        }
        if (constexpr std::string_view backups = "/api/lantern/v1/app-backups"; path.starts_with(backups)) {
            const Answer a = may_back_up ? backups_answer(r, path.substr(backups.size())) : problem(403, "forbidden");
            // A backup read from the byte a Range asks for: what a restore of some parts takes.
            if (const std::string range = header_of(r, "Range"); a.status == 200 && !a.body.starts_with("{") && range.starts_with("bytes="))
                return slice(h, a.body, range);
            return answer(h, a.status, a.body, a.status >= 400 ? "application/problem+json" : a.body.starts_with("{") ? "application/json" : "application/octet-stream");
        }
        if (constexpr std::string_view saves = "/api/lantern/v1/saves"; path.starts_with(saves)) {
            const std::string rest = path.substr(saves.size());
            const auto        a = early ? sim_server_saves::Answer{ 403, "{\"status\": 403, \"code\": \"forbidden\"}" } : sim_server_saves::answer(r, rest);
            const bool        archive = a.status == 200 && !rest.empty();
            return answer(h, a.status, a.body, a.status >= 400 ? "application/problem+json" : archive ? "application/zip" : "application/json");
        }
        if (constexpr std::string_view shared = "/api/lantern/v1/telemetry"; telemetry::offered() && !early && path.starts_with(shared)) {
            const std::string sent(reinterpret_cast<const char*>(r.body.data()), r.body.size());
            const auto        a = telemetry::handle(r.method == lantern::Method::put ? "PUT" : r.method == lantern::Method::delete_ ? "DELETE" : "GET",
                                                    path.substr(shared.size()), sent);
            return answer(h, (uint16_t)a.status, a.body, a.status < 400 ? "application/json" : "application/problem+json");
        }
        if (constexpr std::string_view sent = "/api/lantern/v1/pickups"; pickups::offered() && path.starts_with(sent)) {
            const std::string asked(reinterpret_cast<const char*>(r.body.data()), r.body.size());
            const auto        a = early || unsent ? pickups::Answer{ 403, "{\"status\": 403, \"code\": \"forbidden\"}" }
                                                  : pickups::handle(r.method == lantern::Method::put ? "PUT" : r.method == lantern::Method::get ? "GET" : "",
                                                                    path.substr(sent.size()), asked, console_now());
            return answer(h, (uint16_t)a.status, a.body, a.status < 400 ? "application/json" : "application/problem+json");
        }
        if (constexpr std::string_view sync = "/api/lantern/v1/sync"; wishes::offered() && path.starts_with(sync)) {
            const std::string asked(reinterpret_cast<const char*>(r.body.data()), r.body.size());
            const auto        a = early || unwished ? wishes::Answer{ 403, "{\"status\": 403, \"code\": \"forbidden\"}" }
                                                    : wishes::handle(r.method == lantern::Method::patch ? "PATCH" : r.method == lantern::Method::delete_ ? "DELETE"
                                                                     : r.method == lantern::Method::get ? "GET" : "",
                                                                     path.substr(sync.size()), query, asked, console_now());
            return answer(h, (uint16_t)a.status, a.body, a.status < 400 ? "application/json" : "application/problem+json");
        }
        if (path == "/api/lantern/v1/requests") {
            const Answer a = requests_answer(r, dir);
            return answer(h, a.status, a.body, a.status < 400 ? "application/json" : "application/problem+json");
        }
        if (path == "/.well-known/lantern") {
            if (!read_file(dir + "/lantern/handshake.json", &body)) return answer(h, 404, "{\"status\": 404}", "application/problem+json");
            if (!peer_mode().empty() || mirrors::there()) body = mirrors::handshake(handshake_with_peers(body));
            body = handshake_welcoming(body);
            body = early ? handshake_without_account(body) : handshake_with_backups(body, may_back_up);
            if (sim_env("PULKA_SIM_SUSPENDED") && header_of(r, "Authorization").contains(' ')) body = handshake_suspended(body);
            body = pickups::handshake(body, !early && !unsent);
            body = wishes::handshake(body, !early && !unwished);
            if (telemetry::offered()) body = telemetry::handshake(body);
            if (telemetry::ranks()) body = telemetry::ranking_handshake(body);
            body = second::naming(body);
            body = line::handshake(line::Which::First, body);
            body = maintenance::handshake(maintenance::Which::First, body, !header_of(r, "Authorization").empty());
            body = handshake_with_services(body);
            return answer(h, 200, sign_in_mode().empty() && backups_mode() != "old" && !pickups::old() && !wishes::old() ? body : handshake_with_pairing(body), "application/json");
        }
        if (constexpr std::string_view pairing = "/api/lantern/v1/pairing"; path.starts_with(pairing))
            return path.size() == pairing.size() ? pair(r, h) : poll(h);
        if (constexpr std::string_view grants = "/api/lantern/v1/grants/sha256/"; (!peer_mode().empty() || mirrors::there()) && path.starts_with(grants)) {
            body = grant_answer(path.substr(grants.size()));
            if (body.empty()) return answer(h, 404, "{\"status\": 404}", "application/problem+json");
            return answer(h, 200, body, "application/json");
        }
        if (constexpr std::string_view offline = "/api/lantern/v1/offline"; path.starts_with(offline)) {
            body = mirrors::offline(path.substr(offline.size()), GRANT_SEED, DEMO_UID);
            return body.empty() ? answer(h, 404, "{\"status\": 404}", "application/problem+json") : answer(h, 200, body, "application/json");
        }
        // To an access of an account only (L-5.10-55).
        if (path == "/api/lantern/v1/sections" && telemetry::ranks() && header_of(r, "Authorization").contains(' '))
            return answer(h, 200, telemetry::sections(), "application/json");
        if (body = second::companions(path); !body.empty()) return answer(h, r.method == lantern::Method::post ? 201 : 200, body, "application/json");
        if (path == "/api/lantern/v1/apps") {
            if (!read_file(apps_list(dir), &body)) return answer(h, 404, "{\"status\": 404}", "application/problem+json");
            if (second::there()) body = second::first_apps(body);
            body = mirrors::apps(body, dir);
            if (second::first_slow()) std::this_thread::sleep_for(std::chrono::seconds(second::SLOW_S));
            maintenance::read(maintenance::Which::First);
            mirrors::read();
            return answer(h, 200, body, "application/json");
        }
        if (path == "/api/lantern/v1/homebrew") {
            if (!read_file(homebrew_list(), &body)) return answer(h, 404, "{\"status\": 404}", "application/problem+json");
            return answer(h, 200, body, "application/json");
        }
        if (path == "/api/lantern/v1/titles") return titles(h, dir, query);
        if (body = mirrors::list(path); !body.empty()) return answer(h, 200, body, "application/json");
        if (path.starts_with("/files/")) return waits(r, line::Which::First) ? queued(h, line::Which::First) : file(r, h, dir + path, true);
        return answer(h, 404, "{\"status\": 404}", "application/problem+json");
    }

  private:
    lantern::ServerTrust& trust_;

    // The demo's second server: packages, to its own access only.
    lantern::Result<void> second_server(const lantern::Request& r, lantern::ResponseHandler& h, const std::string& url)
    {
        if (second::down()) return lantern::fail(lantern::Category::transport, "simulated: no connection");
        if (!trust_.accept({ reinterpret_cast<const std::uint8_t*>(SECOND_KEY.data()), SECOND_KEY.size() }, true))
            return lantern::fail(lantern::Category::refused, "simulated: the server's key is not the one pinned");
        std::string path = url.substr(std::string_view(second::origin()).size()), query, body;
        if (const size_t q = path.find_first_of("?#"); q != std::string::npos) {
            query = path.substr(q + 1);
            path.resize(q);
        }
        const std::string dir = sim_demo::dir();
        const auto        none = [&h]() { return answer(h, 404, "{\"status\": 404}", "application/problem+json"); };
        if (path == "/.well-known/lantern")
            return read_file(dir + "/lantern/handshake.json", &body)
                       ? answer(h, 200, maintenance::handshake(maintenance::Which::Second, line::handshake(line::Which::Second, second::handshake(body)), !header_of(r, "Authorization").empty()), "application/json")
                       : none();
        if (constexpr std::string_view pairing = "/api/lantern/v1/pairing"; path.starts_with(pairing)) {
            body = second::pairing(path.substr(pairing.size()), std::string(reinterpret_cast<const char*>(r.body.data()), r.body.size()));
            return body.empty() ? answer(h, 410, "{\"status\": 410, \"code\": \"gone\"}", "application/problem+json") : answer(h, 200, body, "application/json");
        }
        if (maintenance::closed(maintenance::Which::Second)) return in_maintenance(h, maintenance::Which::Second);
        if (!header_of(r, "Authorization").ends_with(second::TOKEN))
            return answer(h, 401, "{\"status\": 401, \"code\": \"unauthorized\"}", "application/problem+json");
        if (path.contains("..")) return none();
        if (path == "/api/lantern/v1/apps") maintenance::read(maintenance::Which::Second);
        if (path == "/api/lantern/v1/apps" && second::slow()) std::this_thread::sleep_for(std::chrono::seconds(second::SLOW_S));
        if (path == "/api/lantern/v1/apps")
            return read_file(apps_list(dir), &body) ? answer(h, 200, mirrors::apps(second::apps(body), dir), "application/json") : none();
        if (path == "/api/lantern/v1/homebrew")
            return read_file(dir + "/lantern/homebrew-second.json", &body) ? answer(h, 200, body, "application/json") : none();
        if (path == "/api/lantern/v1/titles") return titles(h, dir, query);
        if (body = mirrors::list(path); second::together() && !body.empty()) return answer(h, 200, body, "application/json");
        if (path.starts_with(QUEUE) && line::there(line::Which::Second)) return in_line(r, h, line::Which::Second, path);
        if (path.starts_with("/files/")) return waits(r, line::Which::Second) ? queued(h, line::Which::Second) : file(r, h, dir + path);
        return none();
    }

    // § 25: this console's place, and a file asked by one that can wait while others are served.
    static constexpr std::string_view QUEUE = "/api/lantern/v1/queue";
    static lantern::Result<void> in_line(const lantern::Request& r, lantern::ResponseHandler& h, line::Which server, const std::string& path)
    {
        const line::Answer a = line::handle(server, r.method == lantern::Method::put ? "PUT" : r.method == lantern::Method::delete_ ? "DELETE" : "GET", path.substr(QUEUE.size()));
        return answer(h, a.status, a.body, a.status < 400 ? "application/json" : "application/problem+json");
    }
    static bool waits(const lantern::Request& r, line::Which server) { return header_of(r, "Lantern-Queue") == "?1" && !line::may_have(server); }
    static lantern::Result<void> queued(lantern::ResponseHandler& h, line::Which server)
    {
        const std::string body = line::problem(server);
        if (h.on_status(503) && h.on_header("Retry-After", std::to_string(line::retry())) && h.on_header("Content-Type", "application/problem+json"))
            (void)h.on_body(std::as_bytes(std::span(body)));
        return {};
    }

    // § 4.4: what it answers to all but its handshake.
    static lantern::Result<void> in_maintenance(lantern::ResponseHandler& h, maintenance::Which server)
    {
        const std::string body = maintenance::problem(server);
        if (h.on_status(503) && h.on_header("Retry-After", std::to_string(maintenance::retry())) && h.on_header("Content-Type", "application/problem+json"))
            (void)h.on_body(std::as_bytes(std::span(body)));
        return {};
    }

    static lantern::Result<void> refused_until_agreed(lantern::ResponseHandler& h)
    {
        return answer(h, 403, "{\"schema\": 1, \"status\": 403, \"code\": \"agreement_required\", \"asks\": " + telemetry::asks() + "}",
                      "application/problem+json");
    }

    // § 5.2: a code, or an invitation taken (§ 5.5).
    static lantern::Result<void> pair(const lantern::Request& r, lantern::ResponseHandler& h)
    {
        const auto        asked = nlohmann::json::parse(std::string(reinterpret_cast<const char*>(r.body.data()), r.body.size()), nullptr, false);
        const std::string mode = sign_in_mode();
        SignIn&           s = signing();
        const std::lock_guard hold(s.lock);
        // Without the required choices, no code (L-5.2-19)
        if (telemetry::requires_some() && (!asked.is_object() || !asked.contains("agreed")) && !s.invited) return refused_until_agreed(h);
        s.asked   = 0;
        s.invited = asked.is_object() && !asked.value("invitation", std::string()).empty();
        if (s.invited && mode == "denied") return answer(h, 410, "{\"status\": 410, \"code\": \"gone\"}", "application/problem+json");
        const std::string page = std::string(sim_demo::DEMO_ORIGIN) + "/pair";
        return answer(h, 200, nlohmann::json{ { "schema", 1 }, { "code", "KQ4M-7TXD" }, { "verify", page },
                                              { "verify_complete", page + "?code=KQ4M-7TXD" },
                                              { "poll", "/api/lantern/v1/pairing/p_demo" }, { "interval", 1 },
                                              { "expires", mode == "expired" ? 2 : 600 } }.dump(), "application/json");
    }

    static lantern::Result<void> poll(lantern::ResponseHandler& h)
    {
        const std::string mode = sign_in_mode();
        SignIn&           s = signing();
        const std::lock_guard hold(s.lock);
        s.asked++;
        if (mode == "denied") return answer(h, 410, "{\"status\": 410, \"code\": \"gone\"}", "application/problem+json");
        if (telemetry::requires_some() && !s.invited && !s.approved) {
            const std::string said = telemetry::pairing_said();
            if (said == "refused" || said == "expired")
                return answer(h, 410, "{\"schema\": 1, \"status\": 410, \"code\": \"gone\", \"pairing\": \"" + said + "\"}", "application/problem+json");
            if (said == "waiting" || said == "seen" || s.asked < 6) {
                const std::string state = !said.empty() ? said : s.asked < 3 ? "waiting" : "seen";
                return answer(h, 202, "{\"schema\": 1, \"state\": \"" + state + "\", \"expires\": " + std::to_string(std::max(0, 600 - 2 * s.asked)) + "}",
                              "application/json");
            }
        }
        if (!s.invited) {
            if (mode == "pending" || mode == "expired" || s.approved || s.asked < 2) return answer(h, 202, "", "application/json");
            s.approved = true;
        }
        return answer(h, 200, std::string("{\"schema\": 1, \"token\": \"") + TOKEN + "\", \"scopes\": " + rights(backups_mode() != "off").dump() + ", \"bound\": true}",
                      "application/json");
    }

    // The other console: its certificate looked at first, as a real transport
    // has it, then the file.
    static lantern::Result<void> peer(const lantern::Request& r, lantern::ResponseHandler& h, const std::string& url)
    {
        if (url.starts_with("https://") &&
            (!r.check || !r.check->accept({ reinterpret_cast<const std::uint8_t*>(PEER_KEY.data()), PEER_KEY.size() })))
            return lantern::fail(lantern::Category::refused, "simulated: the certificate was refused");
        uint64_t          size = 0;
        const std::string path = blob_file(url.substr(url.rfind('/') + 1), &size);
        if (path.empty()) return answer(h, 404, "{\"status\": 404}", "application/problem+json");
        if (r.method == lantern::Method::head) {
            (void)(h.on_status(200) && h.on_header("Content-Length", std::to_string(size)));
            return {};
        }
        return file(r, h, path);
    }

    // § 19.7: a mirror of the first server, which knows of nothing but the grant, or the permit while that one is away (§ 27.4).
    static lantern::Result<void> mirror(const lantern::Request& r, lantern::ResponseHandler& h, const std::string& url)
    {
        if (r.witness && !r.witness->accept({ reinterpret_cast<const std::uint8_t*>(MIRROR_KEY.data()), MIRROR_KEY.size() }))
            return lantern::fail(lantern::Category::refused, "simulated: the mirror shows another key");
        const std::string sha256 = url.substr(url.rfind('/') + 1), path = mirrors::file(sha256);
        const bool        permit = !header_of(r, "Lantern-Permit").empty() && !header_of(r, "Signature").empty();
        if (permit && url.contains("/v1/chunks/")) return answer(h, 200, mirrors::list("/chunks/" + sha256), "application/json");
        if (path.empty() || (!permit && header_of(r, "Lantern-Grant").empty()) || !header_of(r, "Authorization").empty())
            return answer(h, 403, "{\"status\": 403}", "application/problem+json");
        return file(r, h, path, false, mirrors::wrong(url));
    }

    static lantern::Result<void> answer(lantern::ResponseHandler& h, uint16_t status, const std::string& body, const char* type)
    {
        if (!h.on_status(status) || !h.on_header("Content-Type", type)) return {};
        const std::span<const std::byte> bytes(reinterpret_cast<const std::byte*>(body.data()), body.size());
        (void)h.on_body(bytes);
        return {};
    }

    // § 7.2: the sheets of the games `ids=` names (their 16 hex digits, separated by commas), the
    // ones the demo has a sheet for in `titles`, the others in `unknown`.
    static lantern::Result<void> titles(lantern::ResponseHandler& h, const std::string& dir, const std::string& query)
    {
        std::string asked;
        if (query.starts_with("ids=")) asked = query.substr(4);
        std::string found, unknown;
        for (size_t at = 0; at < asked.size();) {
            size_t end = asked.find(',', at);
            if (end == std::string::npos) end = asked.size();
            const std::string id = asked.substr(at, end - at);
            at = end + 1;
            std::string sheet, file = id;   // the sheets are named by upper-case digits
            bool        hex = id.size() == 16;
            for (char& c : file) {
                hex = hex && std::isxdigit((unsigned char)c);
                c = (char)std::toupper((unsigned char)c);
            }
            if (hex && read_file(dir + "/lantern/titles/" + file + ".json", &sheet)) found += (found.empty() ? "" : ", ") + sheet;
            else unknown += (unknown.empty() ? "" : ", ") + std::string("\"") + id + "\"";
        }
        return answer(h, 200, "{\"schema\": 1, \"titles\": [" + found + "], \"unknown\": [" + unknown + "]}", "application/json");
    }

    // The bytes of `body` a Range ("bytes=a-b") asks for.
    static lantern::Result<void> slice(lantern::ResponseHandler& h, const std::string& body, const std::string& range)
    {
        const uint64_t size = body.size();
        char*          dash = nullptr;
        const uint64_t from = std::strtoull(range.c_str() + 6, &dash, 10);
        uint64_t       to   = size ? size - 1 : 0;
        if (dash && *dash == '-' && dash[1] != '\0') to = std::min<uint64_t>(std::strtoull(dash + 1, nullptr, 10), to);
        if (from >= size || from > to) return answer(h, 416, "{\"status\": 416}", "application/problem+json");
        const uint64_t n = to - from + 1;
        if (!h.on_status(206) || !h.on_header("Content-Type", "application/octet-stream") || !h.on_header("Content-Length", std::to_string(n)) ||
            !h.on_header("ETag", "\"demo\"") ||
            !h.on_header("Content-Range", "bytes " + std::to_string(from) + "-" + std::to_string(to) + "/" + std::to_string(size)))
            return {};
        (void)h.on_body(std::as_bytes(std::span(body.data() + from, (size_t)n)));
        return {};
    }

    // A package, whole or from the byte a Range asks for; `wrong`: with other bytes than its own.
    static lantern::Result<void> file(const lantern::Request& r, lantern::ResponseHandler& h, const std::string& path, bool from_first = false,
                                      bool wrong = false)
    {
        uint64_t size = 0;
        if (!size_of(path, &size)) return answer(h, 404, "{\"status\": 404}", "application/problem+json");
        uint64_t from = 0, to = size ? size - 1 : 0;   // inclusive
        bool     ranged = false;
        const std::string range = header_of(r, "Range");
        if (range.starts_with("bytes=")) {
            char* dash = nullptr;
            from = std::strtoull(range.c_str() + 6, &dash, 10);
            if (dash && *dash == '-' && dash[1] != '\0') to = std::min<uint64_t>(std::strtoull(dash + 1, nullptr, 10), to);
            ranged = true;
        }
        if (from >= size && size > 0) return answer(h, 416, "{\"status\": 416}", "application/problem+json");
        if (!h.on_status(ranged ? 206 : 200)) return {};
        if (!h.on_header("Content-Type", "application/octet-stream") || !h.on_header("Accept-Ranges", "bytes") ||
            !h.on_header("Content-Length", std::to_string(to - from + 1)) || !h.on_header("ETag", "\"demo\"")) return {};
        if (ranged &&
            !h.on_header("Content-Range", "bytes " + std::to_string(from) + "-" + std::to_string(to) + "/" + std::to_string(size)))
            return {};
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f || std::fseek(f, (long)from, SEEK_SET) != 0) {
            if (f) std::fclose(f);
            return lantern::fail(lantern::Category::transport, "the file could not be read");
        }
        std::vector<std::byte> buf(SLICE);
        uint64_t left = size ? to - from + 1 : 0;
        while (left > 0) {
            const size_t n = std::fread(buf.data(), 1, (size_t)std::min<uint64_t>(SLICE, left), f);
            if (n == 0) break;
            if (wrong) buf[0] ^= std::byte{ 1 };
            pace(n, from_first);
            if (from_first && !second::first_gives(n)) {
                std::fclose(f);
                return lantern::fail(lantern::Category::transport, "simulated: the server went away");
            }
            if (!h.on_body(std::span<const std::byte>(buf.data(), n))) break;
            left -= n;
        }
        std::fclose(f);
        return {};
    }
};

class DemoStore final : public lantern::CredentialStore
{
  public:
    lantern::Result<std::optional<lantern::Credentials>> load(std::string_view uid, lantern::Allocator) override
    {
        if (uid == second::UID && second::there() && (!second::companion() || second::joined())) {
            lantern::Credentials c;
            c.token = second::TOKEN;
            return std::optional<lantern::Credentials>(std::move(c));
        }
        if (uid != DEMO_UID) return std::optional<lantern::Credentials>{};
        SignIn&               s = signing();
        const std::lock_guard hold(s.lock);
        return s.kept;
    }
    lantern::Result<void> store(std::string_view uid, const lantern::Credentials& c) override
    {
        SignIn&               s = signing();
        const std::lock_guard hold(s.lock);
        if (uid == DEMO_UID) s.kept = c;
        if (uid == second::UID) second::set_joined(true);
        return {};
    }
    lantern::Result<void> erase(std::string_view uid) override
    {
        SignIn&               s = signing();
        const std::lock_guard hold(s.lock);
        if (uid == DEMO_UID) s.kept.reset();
        if (uid == second::UID) second::set_joined(false);
        return {};
    }
};
}   // namespace

bool available() { return !sim_demo::dir().empty(); }

std::unique_ptr<lantern::Transport> transport(lantern::ServerTrust& trust) { return std::make_unique<DemoTransport>(trust); }

bool signed_in_at_start()
{
    const std::string mode = sign_in_mode();
    return mode.empty() || mode == "closed" || mode == "early";
}

std::vector<lantern_app::PeerAddress> peers()
{
    const std::string mode = peer_mode();
    if (mode.empty()) return {};
    lantern_app::PeerAddress p;
    p.uid  = mode == "anonymous" ? "" : PEER_UID;
    p.name = "Noor's Switch";
    p.host = PEER_HOST;
    p.port = 47116;
    p.base = "/lantern";
    p.tls  = mode == "new" || mode == "changed" || mode == "switch2";
    if (p.tls) p.spki = lantern::Sha256::of(PEER_KEY);
    if (mode == "changed" && !peer_flow::pins().find(p.uid))
        (void)peer_flow::pins().keep(p.uid, { lantern::PeerPinMode::tls, lantern::Sha256::of(PEER_OLD_KEY) }, p.name);
    return { p };
}

std::unique_ptr<lantern::CredentialStore> store() { return std::make_unique<DemoStore>(); }

}   // namespace sim_lantern
