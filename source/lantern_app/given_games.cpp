// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/given_games.hpp"

#include <algorithm>
#include <cstdio>
#include <dirent.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace lantern_app
{
namespace
{
using json = nlohmann::json;
constexpr int      SCHEMA = 1;
constexpr uint64_t WHOLE_MOST = 4u << 20;   // a file without a list of chunks is checked whole up to this
constexpr size_t   PIECE = 64u << 10;       // what is handed to the sink at once

std::string hex(const lantern::Digest& d)
{
    const auto h = lantern::to_hex(d);
    return std::string(h.data(), h.size());
}

bool is_sha256(const std::string& s)
{
    return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

lantern::Digest digest_of(std::span<const uint8_t> bytes)
{
    lantern::Sha256 h;
    h.update(std::as_bytes(bytes));
    return h.finish();
}
}   // namespace

// ---- the folder

GivenGames::GivenGames(std::string folder_) : folder(std::move(folder_))
{
    while (!this->folder.empty() && this->folder.back() == '/') this->folder.pop_back();
}

std::string GivenGames::path_of(const std::string& sha256) const { return this->folder + "/" + sha256 + ".json"; }

bool GivenGames::keep(const GivenGame& game)
{
    if (!is_sha256(game.sha256) || !game.given.whole()) return false;
    const std::string path = this->path_of(game.sha256);
    std::string       was;
    if (paths::read_file(path, was)) {
        const json doc = json::parse(was, nullptr, false);
        if (doc.is_object() && doc.contains("schema") && doc["schema"].is_number_integer() && doc["schema"].get<int64_t>() > SCHEMA) {
            klog::warn("peer", "given: the map kept of this game is of a newer schema, left alone");
            return false;   // never over a newer schema
        }
    }
    const json doc = {{"schema", SCHEMA},
                      {"sha256", game.sha256},
                      {"internal", game.internal},
                      {"given", json::parse(game.given.write())},
                      {"index", game.index}};
    std::string why;
    if (!paths::ensure_dir(this->folder) || !paths::atomic_write(path, doc.dump(), &why)) {
        klog::warn("peer", "given: the map of a game could not be kept ({})", why);
        return false;
    }
    klog::debug("peer", "given: map kept, {} bytes of the package beside its contents, list of chunks {}", game.given.kept.size(),
                game.index.empty() ? "none" : "kept");
    return true;
}

std::optional<GivenGame> GivenGames::find(const std::string& sha256) const
{
    std::string text;
    if (!is_sha256(sha256) || !paths::read_file(this->path_of(sha256), text)) return std::nullopt;
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object() || !doc.contains("schema") || !doc["schema"].is_number_integer() || doc["schema"].get<int64_t>() != SCHEMA) {
        klog::debug("peer", "given: a map that is not one, or of another schema: as if there were none");
        return std::nullopt;
    }
    if (doc.value("sha256", std::string()) != sha256 || !doc.contains("given") || !doc["given"].is_object()) return std::nullopt;
    auto given = install::Given::parse(doc["given"].dump());
    if (!given) {
        klog::debug("peer", "given: map not read: {}", given.error());
        return std::nullopt;
    }
    GivenGame out;
    out.sha256 = sha256;
    out.internal = doc.contains("internal") && doc["internal"].is_boolean() && doc["internal"].get<bool>();
    out.given = std::move(*given);
    if (doc.contains("index") && doc["index"].is_string()) out.index = doc["index"].get<std::string>();
    return out;
}

void GivenGames::forget(const std::string& sha256)
{
    if (!is_sha256(sha256)) return;
    const std::string path = this->path_of(sha256);
    std::remove(path.c_str());
    std::remove((path + ".tmp").c_str());
}

std::vector<std::string> GivenGames::all() const
{
    std::vector<std::string> out;
    DIR* dir = ::opendir(this->folder.c_str());
    if (!dir) return out;
    while (const dirent* e = ::readdir(dir)) {
        const std::string name = e->d_name;
        if (name.size() == 69 && name.ends_with(".json") && is_sha256(name.substr(0, 64))) out.push_back(name.substr(0, 64));
    }
    ::closedir(dir);
    std::sort(out.begin(), out.end());
    return out;
}

// ---- the shelf

GivenShelf::GivenShelf(GivenGames games_, Open open_) : games(std::move(games_)), open(std::move(open_)) {}

void GivenShelf::changed()
{
    const std::lock_guard hold(this->lock);
    this->shelf.clear();
    this->chunk_of.clear();
}

size_t GivenShelf::count()
{
    const std::lock_guard hold(this->lock);
    size_t n = 0;
    for (const std::string& sha : this->games.all())
        if (const auto digest = lantern::digest_from_hex(sha); digest && this->find(*digest)) n++;
    return n;
}

void GivenShelf::drop(const std::string& sha256, const char* why)
{
    klog::warn("peer", "given: a game leaves the shelf: {}", why);
    this->games.forget(sha256);
    this->shelf[sha256] = nullptr;
    if (this->chunk_of == sha256) this->chunk_of.clear();
}

GivenShelf::Game* GivenShelf::find(const lantern::Digest& sha256)
{
    const std::string key = hex(sha256);
    if (const auto it = this->shelf.find(key); it != this->shelf.end()) return it->second.get();
    auto& slot = this->shelf[key];   // null until it is found good
    auto  kept = this->games.find(key);
    if (!kept) return nullptr;
    auto game = std::make_unique<Game>();
    game->game = std::move(*kept);
    if (!game->game.index.empty()) {
        auto index = lantern::read_chunk_index(game->game.index, nullptr, sha256, game->game.given.size);
        if (!index || !*index) {
            this->drop(key, "its list of chunks is not one of this file");
            return nullptr;
        }
        game->index = std::move(**index);
    } else if (game->game.given.size > WHOLE_MOST) {
        klog::debug("peer", "given: a game of {} bytes without a list of chunks is not given", game->game.given.size);
        return nullptr;
    }
    game->console = this->open ? this->open(game->game.internal) : nullptr;
    if (!game->console) {
        klog::debug("peer", "given: the console's storage is not to be read now");
        this->shelf.erase(key);   // asked again later
        return nullptr;
    }
    // Its contents as they were: one deleted, compressed or merged since is no longer the package's bytes.
    for (const auto& [id, needed] : game->game.given.contents()) {
        const auto size = game->console->content_size(id);
        if (!size || *size < needed) {
            this->drop(key, "a content it read is no longer installed as it was");
            return nullptr;
        }
    }
    klog::debug("peer", "given: a game of {} bytes is on the shelf ({} chunk(s))", game->game.given.size,
                game->index ? game->index->chunks.size() : size_t{1});
    slot = std::move(game);
    return slot.get();
}

std::optional<uint64_t> GivenShelf::size_of(const lantern::Digest& sha256)
{
    const std::lock_guard hold(this->lock);
    const Game*           g = this->find(sha256);
    return g ? std::optional<uint64_t>(g->game.given.size) : std::nullopt;
}

std::optional<uint64_t> GivenShelf::index_size_of(const lantern::Digest& sha256)
{
    const std::lock_guard hold(this->lock);
    const Game*           g = this->find(sha256);
    return g && g->index ? std::optional<uint64_t>(g->game.index.size()) : std::nullopt;
}

bool GivenShelf::read(const lantern::Digest& sha256, bool index, uint64_t offset, uint64_t length,
                      const std::function<bool(const char*, size_t)>& sink)
{
    const std::lock_guard hold(this->lock);
    Game*                 g = this->find(sha256);
    if (!g) return false;
    const auto hand = [&](const char* data, size_t n) {
        for (size_t at = 0; at < n; at += PIECE)
            if (!sink(data + at, std::min(PIECE, n - at))) return false;
        return true;
    };
    if (index) {
        const std::string& text = g->game.index;
        if (!g->index || offset > text.size() || length > text.size() - offset) return false;
        return hand(text.data() + offset, (size_t)length);
    }
    const uint64_t size = g->game.given.size;
    if (offset > size || length > size - offset) return false;
    const std::string key = g->game.sha256;
    // The chunks that hold the range, one after the other: read whole, checked, then given.
    uint64_t at = 0;   // where the chunk looked at begins
    size_t   number = 0;
    const size_t count = g->index ? g->index->chunks.size() : 1;
    for (; number < count && length > 0; number++) {
        const uint64_t           span = g->index ? g->index->chunks[number].length : size;
        const lantern::Digest&   want = g->index ? g->index->chunks[number].sha256 : sha256;
        const uint64_t           end = at + span;
        if (offset >= end) {
            at = end;
            continue;
        }
        if (this->chunk_of != key || this->chunk_at != at || this->chunk.size() != span) {
            this->chunk_of.clear();
            this->chunk.resize((size_t)span);
            if (const install::Done got = g->game.given.read(*g->console, at, this->chunk); !got) {
                this->drop(key, "a content it read could not be read again");
                return false;
            }
            if (digest_of(this->chunk) != want) {
                this->drop(key, "a chunk read again is not the one its server listed");
                return false;
            }
            this->chunk_of = key;
            this->chunk_at = at;
        }
        const uint64_t n = std::min(length, end - offset);
        if (!hand((const char*)this->chunk.data() + (offset - at), (size_t)n)) return false;
        offset += n;
        length -= n;
        at = end;
    }
    return length == 0;
}

}   // namespace lantern_app
