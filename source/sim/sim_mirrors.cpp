// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_mirrors.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <string_view>

#include <aurore/extern/nlohmann/json.hpp>
#include <lantern/lantern.hpp>

#include "core/sim_env.h"
#include "sim/sim_lantern_second.hpp"

namespace sim_lantern::mirrors
{
namespace
{
constexpr std::array<std::string_view, 2> HOSTS = { "https://north.mirrors.example.org/", "https://south.mirrors.example.org/" };
constexpr std::string_view                LISTS = "/chunks/";
constexpr size_t                          CHUNK = 64 << 10;   // the smallest there is: the demo's packages are small

struct Package
{
    std::string file, list;
};
std::mutex                     s_lock;
std::map<std::string, Package> s_packages;   // by their SHA-256

constexpr int           AWAY_AFTER_S = 5, BACK_S = 45;   // the rest of what is asked with the catalogue comes first
constexpr std::uint32_t PERMIT_S = 3 * 24 * 3600;
std::atomic<long long>  s_read{ 0 };                       // when the catalogue was, by the steady clock

long long now_s() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Every package's, in order.
std::vector<lantern::Digest> files()
{
    const std::lock_guard        hold(s_lock);
    std::vector<lantern::Digest> out;
    for (const auto& [sha256, package] : s_packages)
        if (const auto digest = lantern::digest_from_hex(sha256); digest && !package.file.empty()) out.push_back(*digest);
    return out;
}

std::string mode()
{
    const char* m = sim_env("PULKA_SIM_MIRRORS");
    return m ? m : "";
}

std::string hex(std::string_view bytes)
{
    const auto text = lantern::to_hex(lantern::Sha256::of(bytes));
    return std::string(text.data(), 64);
}

// `some`: the file asked for first is on no mirror, the others are: what a server copies is what it has at hand.
bool held(const std::string& sha256)
{
    if (mode() != "some") return true;
    static std::string s_first;
    const std::lock_guard hold(s_lock);
    if (s_first.empty()) s_first = sha256;
    return sha256 != s_first;
}

std::string list_of(const std::string& file, const std::string& sha256)
{
    std::ifstream     in(file, std::ios::binary);
    const std::string bytes{ std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
    nlohmann::json    chunks = nlohmann::json::array();
    for (size_t at = 0; at < bytes.size(); at += CHUNK) {
        const auto part = std::string_view(bytes).substr(at, CHUNK);
        chunks.push_back({ part.size(), hex(part) });
    }
    if (chunks.empty()) return "";
    return nlohmann::json{ { "schema", 1 }, { "sha256", sha256 }, { "size", bytes.size() },
                           { "chunker", { { "alg", "lantern-fixed-1" }, { "size", CHUNK } } }, { "chunks", std::move(chunks) } }.dump();
}
}   // namespace

bool there() { return !mode().empty(); }

bool lists() { return there() || second::together(); }

std::string apps(const std::string& apps, const std::string& dir)
{
    auto doc = nlohmann::json::parse(apps, nullptr, false);
    if (!lists() || !doc.is_object() || !doc.contains("items")) return apps;
    const std::lock_guard hold(s_lock);
    for (auto& item : doc["items"]) {
        const std::string sha256 = item.value("sha256", std::string());
        Package&          p = s_packages[sha256];
        if (p.file.empty()) {
            p.file = dir + item.value("file", std::string());
            p.list = list_of(p.file, sha256);
        }
        if (!p.list.empty()) item["chunks"] = { { "url", std::string(LISTS) + sha256 }, { "size", p.list.size() }, { "sha256", hex(p.list) } };
    }
    return doc.dump();
}

std::string list(const std::string& path)
{
    if (!path.starts_with(LISTS)) return "";
    const std::lock_guard hold(s_lock);
    const auto            it = s_packages.find(path.substr(LISTS.size()));
    return it == s_packages.end() ? "" : it->second.list;
}

std::string file(const std::string& sha256)
{
    const std::lock_guard hold(s_lock);
    const auto            it = s_packages.find(sha256);
    return it == s_packages.end() ? "" : it->second.file;
}

std::vector<std::string> sources(const std::string& sha256)
{
    std::vector<std::string> out;
    if (there() && held(sha256))
        for (const std::string_view host : HOSTS) out.push_back(std::string(host) + "blobs/" + sha256);
    return out;
}

bool asked(const std::string& url)
{
    return there() && (url.starts_with(HOSTS[0]) || url.starts_with(HOSTS[1]));
}

bool wrong(const std::string& url) { return mode() == "wrong" && url.starts_with(HOSTS[0]); }

bool away()
{
    const char*            value = sim_env("PULKA_SIM_AWAY");
    const std::string_view how = value ? value : "";
    if (how == "start") return true;
    if ((how != "now" && how != "brief") || !s_read) return false;
    const long long since = now_s() - s_read;
    return since >= AWAY_AFTER_S && (how == "now" || since < AWAY_AFTER_S + BACK_S);
}

void read()
{
    long long none = 0;
    s_read.compare_exchange_strong(none, now_s());
}

std::string handshake(const std::string& text)
{
    auto doc = nlohmann::json::parse(text, nullptr, false);
    if (!there() || !doc.is_object()) return text;
    doc["features"]["offline"] = 1;
    doc["offline"] = { { "lifetime", PERMIT_S }, { "peers", mode() == "near" } };
    return doc.dump();
}

std::string offline(const std::string& path, const lantern::Ed25519Seed& seed, const char* uid)
{
    const auto all = files();
    if (!there() || all.empty()) return "";
    const auto        root = lantern::files_root(all);
    const std::string named = std::string(lantern::to_hex(root).data(), 64);
    if (path == "/files/" + named) {
        nlohmann::json list = nlohmann::json::array();
        for (const auto& digest : all) list.push_back(std::string(lantern::to_hex(digest).data(), 64));
        return nlohmann::json{ { "schema", 1 }, { "root", named }, { "files", std::move(list) } }.dump();
    }
    if (!path.empty()) return "";
    constexpr std::string_view ACCOUNT = "demo-account";
    lantern::PermitClaims      claims;
    ACCOUNT.copy(claims.account_text.data(), ACCOUNT.size());
    claims.account_size = (std::uint8_t)ACCOUNT.size();
    claims.count        = (std::uint32_t)all.size();
    claims.iat          = (std::int64_t)std::time(nullptr);
    claims.exp          = claims.iat + PERMIT_S;
    claims.key          = lantern::DeviceKey::from_seed(console_key()).public_key();
    claims.root         = root;
    const auto permit = lantern::sign_permit(seed, uid, claims);
    if (!permit) return "";
    nlohmann::json out{ { "schema", 1 }, { "permit", std::string(permit->data(), permit->size()) },
                        { "files", { { "url", "/api/lantern/v1/offline/files/" + named } } } };
    for (const std::string_view host : HOSTS) out["mirrors"].push_back({ { "url", std::string(host) + "lantern" } });
    return out.dump();
}

lantern::KeySeed console_key()
{
    lantern::KeySeed seed{};
    seed.fill(0x5a);
    return seed;
}

}   // namespace sim_lantern::mirrors
