// source/lantern_app/save_sync.cpp over a scripted server: each copy sent
// encrypted, naming the backup it follows and sealed words about it; a cut
// upload resumed with the same bytes; an answer lost; a full account; and a
// server that cannot keep a line of saves it cannot read.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <map>

#include <aurore/extern/nlohmann/json.hpp>
#include <lantern/save_lineage.hpp>

#include "check.h"
#include "lantern_app/save_sync.hpp"
#include "lantern_kit/memory_store.hpp"
#include "saves/local_backups.hpp"
#include "saves/sync_book.hpp"
#include "temp_dir.hpp"
#include "util/paths.hpp"

using namespace lantern_app;
using namespace lantern_kit;
using nlohmann::json;

namespace
{
constexpr const char* HOST = "https://shelf.example.org";
constexpr const char* TITLE = "0100ABCD00010000";
constexpr uint64_t    GAME = 0x0100ABCD00010000;
constexpr const char* TAG = "00000000000000aa";
constexpr int64_t     NOW = 1'800'000'000;

std::string hex_of(const lantern::Digest& d)
{
    const auto h = lantern::to_hex(d);
    return std::string(h.data(), h.size());
}

struct Upload
{
    json        asked;   // the document it was opened with
    std::string bytes;
};

struct Net final : lantern::Transport
{
    std::string                   scopes = R"("library","saves")";
    bool                          lineage = true;
    uint64_t                      save_size = 1 << 30;
    int                           cut_after = -1;   // the chunks taken before the line goes
    bool                          lose_answer = false;
    uint16_t                      full = 0;         // the status of an opening
    std::map<std::string, Upload> uploads;          // by id
    json                          saves = json::array();
    std::map<std::string, std::string> kept;        // save_id -> bytes
    int                           opened = 0, chunks = 0;

    static lantern::Result<void> say(lantern::ResponseHandler& h, uint16_t status, const std::string& body,
                                     const std::vector<std::pair<std::string, std::string>>& headers = {})
    {
        if (!h.on_status(status) || !h.on_header("Content-Type", status < 400 ? "application/json" : "application/problem+json")) return {};
        for (const auto& [name, value] : headers)
            if (!h.on_header(name, value)) return {};
        if (!body.empty()) (void)h.on_body({ reinterpret_cast<const std::byte*>(body.data()), body.size() });
        return {};
    }
    static std::string problem(uint16_t status, const char* code) { return json{ { "status", status }, { "code", code } }.dump(); }

    json entry(const std::string& id, const Upload& u) const
    {
        json e = u.asked;
        e.erase("schema");
        e.update({ { "platform", "switch" }, { "title_id", TITLE }, { "save_id", id }, { "created", "2026-12-31T10:00:00Z" },
                   { "device", "Living room" } });
        return e;
    }

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        std::string path(r.url.substr(std::string_view(HOST).size()));
        std::string token;
        uint64_t    offset = 0;
        for (const auto& header : r.headers) {
            if (header.name == "Authorization") token = std::string(header.value);
            if (header.name == "Upload-Offset") offset = std::stoull(std::string(header.value));
        }
        if (path == "/.well-known/lantern") {
            const bool mine = !token.empty();
            json       limits{ { "save_body", 8388608 }, { "save_size", save_size }, { "saves_kept_per_title", 10 }, { "saves_total_size", 1ull << 31 } };
            if (lineage) limits["save_lineage"] = true;
            return say(h, 200, R"({"schema":1,"uid":"u-1","name":"Living room shelf","base":"/api/lantern","versions":[1],"platforms":["switch"],
              "account":{"name":"lea","state":")" + std::string(mine ? "active" : "anonymous") + R"(","scopes":[)" + (mine ? scopes : "") + R"(]},
              "features":{"library":1,"pairing":1,"saves":1,"encrypted_saves":1},"limits":)" + limits.dump() + "}");
        }
        const std::string body(reinterpret_cast<const char*>(r.body.data()), r.body.size());
        if (path.starts_with("/u/")) {
            const std::string id = path.substr(3);
            const auto        at = uploads.find(id);
            if (at == uploads.end()) return say(h, 404, problem(404, "not_found"));
            Upload& u = at->second;
            if (r.method == lantern::Method::delete_) {
                uploads.erase(at);
                return say(h, 204, "");
            }
            const std::vector<std::pair<std::string, std::string>> where = {
                { "Upload-Offset", std::to_string(u.bytes.size()) }, { "Upload-Length", std::to_string(u.asked["size"].get<uint64_t>()) },
                { "Lantern-Chunk-Size", "65536" }
            };
            if (r.method == lantern::Method::head) return say(h, 204, "", where);
            if (cut_after == 0) return lantern::fail(lantern::Category::transport, "connection reset");
            if (cut_after > 0) cut_after--;
            if (offset != u.bytes.size()) return say(h, 409, problem(409, "conflict"), where);
            u.bytes += body;
            chunks++;
            if (u.bytes.size() < u.asked["size"].get<uint64_t>())
                return say(h, 204, "", { { "Upload-Offset", std::to_string(u.bytes.size()) } });
            const std::string save_id = "s_" + std::to_string(saves.size() + 1);
            const json        made = entry(save_id, u);
            saves.insert(saves.begin(), made);
            kept[save_id] = u.bytes;
            json said = made;
            said["schema"] = 1;
            const std::string size = std::to_string(u.bytes.size());
            uploads.erase(at);
            if (lose_answer) return lantern::fail(lantern::Category::transport, "connection reset");
            return say(h, 201, said.dump(), { { "Upload-Offset", size } });
        }
        path = path.substr(std::string_view("/api/lantern/v1").size());
        if (path == "/saves") return say(h, 200, json{ { "schema", 1 }, { "saves", saves } }.dump());
        if (path == std::string("/saves/") + TITLE + "/uploads" || path.starts_with(std::string("/saves/") + TITLE + "/uploads?")) {
            if (full) return say(h, full, problem(full, "too_large"));
            const std::string id = "u_" + std::to_string(++opened);
            uploads[id].asked = json::parse(body);
            return say(h, 201, json{ { "schema", 1 }, { "upload", std::string(HOST) + "/u/" + id }, { "chunk_size", 65536 }, { "offset", 0 },
                                     { "expires", "2027-01-20T00:00:00Z" } }.dump());
        }
        return say(h, 404, problem(404, "not_found"));
    }
};

struct Random final : lantern::RandomSource
{
    uint8_t               next = 1;
    lantern::Result<void> fill(std::span<std::uint8_t> out) override
    {
        for (uint8_t& b : out) b = next = (uint8_t)(next * 31 + 7);
        return {};
    }
};

struct FixedClock final : lantern::Clock
{
    std::int64_t unix_seconds() override { return NOW; }
};

struct World
{
    TempDir              tmp{ "lantern_save_sync" };
    Net                  net;
    Random               random;
    FixedClock           clock;
    MemoryStore          store;
    lantern::ServerTrust trust;
    Env                  env{ net, trust, random, clock, "Pulka/test", "switch", "" };
    Server               server;
    lantern::SaveKey     key = lantern::SaveKey::from_bytes({ 1, 2, 3, 4 });

    World()
    {
        server.id = "a1", server.wan_url = HOST, server.uid = "u-1";
        store.held.emplace();
        store.held->token = "et_fictional";
    }
    // A copy of `size` bytes on the card, as action/local_saves_flow leaves one.
    std::string copy(const std::string& time, const std::string& content, size_t size = 200'000, const std::string& kind = "account")
    {
        const std::string dir = local_backups::dir_of(tmp.path(), GAME);
        CHECK(paths::ensure_dir(tmp.path() + "/saves") && paths::ensure_dir(dir));
        const std::string name = local_backups::file_name("2026-12-31", time, TAG);
        std::string       bytes(size, '\0');
        for (size_t i = 0; i < size; i++) bytes[i] = (char)(i * 13 + content[0]);
        CHECK(paths::atomic_write(dir + "/" + name, bytes));
        save_history::Index index = save_history::read(dir);
        save_history::add(index, { .file = name, .date = "2026-12-31", .time = time, .tag = TAG, .kind = kind, .person = "Noor",
                                   .version = 65536, .content_sha256 = std::string(64, content[0]), .size = size });
        CHECK(save_history::write(dir, index, GAME, "Frostline Tales"));
        return bytes;
    }
    SyncReport send(const SyncHooks& hooks = {}) { return send_saves(server, env, store, key, tmp.path(), hooks); }
};

lantern::Save save_of(const json& e)
{
    lantern::Save s;
    s.platform = "switch";
    s.title_id = TITLE;
    s.save_id  = lantern::String(e.value("save_id", ""));
    s.sha256   = *lantern::digest_from_hex(e.value("sha256", ""));
    s.parents.emplace();
    for (const json& p : e["parents"]) s.parents->emplace_back(p.get<std::string>());
    s.sealed = lantern::String(e.value("sealed", ""));
    s.encryption.emplace();
    s.encryption->scheme = lantern::String(e["encryption"].value("scheme", ""));
    s.encryption->key_id = lantern::String(e["encryption"].value("key_id", ""));
    return s;
}

struct Out final : lantern::DownloadSink
{
    std::string           bytes;
    lantern::Result<void> write(std::span<const std::byte> b) override
    {
        bytes.append(reinterpret_cast<const char*>(b.data()), b.size());
        return {};
    }
    lantern::Result<void> restart() override
    {
        bytes.clear();
        return {};
    }
};

void test_sent_sealed_and_in_line()
{
    World             w;
    const std::string first = w.copy("10:00:00", "a");
    SyncReport        r = w.send();
    CHECK(r.got == SyncGot::DONE && r.sent == 1 && w.net.saves.size() == 1);
    const json one = w.net.saves[0];
    CHECK(one["kind"] == "account" && one["game_version_code"] == 65536 && !one.contains("profile") && !one.contains("note"));
    CHECK(one["parents"].empty() && one["encryption"]["scheme"] == "lantern-save-e2e-1");
    CHECK(one["sealed"].get<std::string>().find("Noor") == std::string::npos);
    // What the server keeps is the copy, encrypted: it opens with the key alone
    const std::string& bytes = w.net.kept["s_1"];
    Out                out;
    CHECK(bytes.find(first.substr(0, 64)) == std::string::npos);
    CHECK(lantern::decrypt_save(w.key, { reinterpret_cast<const std::byte*>(bytes.data()), bytes.size() }, out).has_value());
    CHECK(out.bytes == first);
    const auto block = lantern::read_save_block(w.key, save_of(one));
    CHECK(block && std::string_view(block->name) == "Noor" && block->person.size() == 32);
    CHECK(block && block->content_sha256 && hex_of(*block->content_sha256) == std::string(64, 'a'));

    // Nothing new: nothing sent
    CHECK(w.send().sent == 0 && w.net.opened == 1);
    // The next copy follows the one sent, of the same person
    w.copy("11:00:00", "b");
    r = w.send();
    CHECK(r.sent == 1 && w.net.saves[0]["parents"] == json::array({ "s_1" }));
    const auto next = lantern::read_save_block(w.key, save_of(w.net.saves[0]));
    CHECK(block && next && next->person == block->person);
}

void test_shared_save()
{
    World w;
    w.copy("10:00:00", "a", 1000, "device");
    CHECK(w.send().sent == 1);
    const auto block = lantern::read_save_block(w.key, save_of(w.net.saves[0]));
    CHECK(block && block->person.empty() && block->name.empty() && w.net.saves[0]["kind"] == "device");
}

void test_resumed()
{
    World             w;
    const std::string first = w.copy("10:00:00", "a");
    w.net.cut_after = 2;
    SyncReport r = w.send();
    CHECK(r.got == SyncGot::FAILED && r.sent == 0 && w.net.uploads.size() == 1);
    sync_book::Pending p;
    CHECK(sync_book::pending(sync_book::read(w.tmp.path()), "u-1", &p) && !p.url.empty());
    w.net.cut_after = -1;
    w.net.chunks = 0;
    r = w.send();
    CHECK(r.got == SyncGot::DONE && r.sent == 1 && w.net.opened == 1 && w.net.chunks == 2);   // the rest alone
    Out                out;
    const std::string& bytes = w.net.kept["s_1"];
    CHECK(lantern::decrypt_save(w.key, { reinterpret_cast<const std::byte*>(bytes.data()), bytes.size() }, out).has_value() && out.bytes == first);
    CHECK(!sync_book::pending(sync_book::read(w.tmp.path()), "u-1", &p));

    // An upload the server let go of starts again
    w.copy("11:00:00", "b");
    w.net.cut_after = 1;
    CHECK(w.send().sent == 0);
    w.net.uploads.clear();
    w.net.cut_after = -1;
    CHECK(w.send().sent == 1 && w.net.opened == 3);
}

void test_answer_lost()
{
    World w;
    w.copy("10:00:00", "a");
    w.net.lose_answer = true;
    CHECK(w.send().sent == 0 && w.net.saves.size() == 1);
    w.net.lose_answer = false;
    const SyncReport r = w.send();
    CHECK(r.got == SyncGot::DONE && r.sent == 1 && w.net.opened == 1 && w.net.saves.size() == 1);
    CHECK(sync_book::line(sync_book::read(w.tmp.path()), "u-1", GAME, TAG).base == "s_1");
}

void test_stopped()
{
    World w;
    w.copy("10:00:00", "a");
    bool      stop = false;
    SyncHooks hooks;
    hooks.stop = [&]() { return stop || w.net.chunks >= 1; };
    CHECK(w.send(hooks).got == SyncGot::STOPPED);
    CHECK(w.send().sent == 1);
}

void test_refusals()
{
    World w;
    w.copy("10:00:00", "a");
    w.net.full = 413;
    CHECK(w.send().got == SyncGot::FULL && w.net.saves.empty());
    w.net.full = 0;
    w.net.save_size = 1000;
    SyncReport r = w.send();
    CHECK(r.got == SyncGot::DONE && r.too_big == 1 && r.sent == 0);
    w.net.save_size = 1 << 30;
    w.net.lineage = false;
    CHECK(w.send().got == SyncGot::NOT_OFFERED);
    w.net.lineage = true;
    w.net.scopes = R"("library")";
    CHECK(w.send().got == SyncGot::NO_RIGHT && w.net.opened == 0);
    CHECK(look_at_saves(w.server, w.env, w.store).got == SyncGot::NO_RIGHT);
    w.net.scopes = R"("library","saves")";
    CHECK(w.send().sent == 1);
    const SyncLook look = look_at_saves(w.server, w.env, w.store);
    CHECK(look.got == SyncGot::DONE && look.key_ids.size() == 1 && look.key_ids[0] == std::string(w.key.id_text().data(), 16));
}
// L-5.12-3: asked before every save, and nothing sent without a yes.
void test_asked_before_each()
{
    World w;
    w.copy("10:00:00", "a");
    int       asked = 0;
    SyncHooks hooks;
    hooks.may_send = [&](const lantern::Client&, const std::string& uid) {
        asked++;
        CHECK(uid == w.server.uid);
        return false;
    };
    CHECK(w.send(hooks).got == SyncGot::CLOSED && asked == 1 && w.net.saves.empty());
    hooks.may_send = [](const lantern::Client&, const std::string&) { return true; };
    CHECK(w.send(hooks).sent == 1);
}
}   // namespace

int main()
{
    test_sent_sealed_and_in_line();
    test_shared_save();
    test_resumed();
    test_answer_lost();
    test_stopped();
    test_refusals();
    test_asked_before_each();
    return CHECK_DONE("save sync: sealed and in line, resumed, an answer lost, stopped, a full account and refusals");
}
