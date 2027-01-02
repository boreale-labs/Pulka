// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/kept_games.hpp"

#include <algorithm>
#include <utility>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"
#include "util/number.hpp"
#include "util/title_id.hpp"

namespace library
{
namespace
{
using nlohmann::json;

std::string string_of(const json& j, const char* key, size_t size)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_string() && it->get_ref<const std::string&>().size() <= size ? it->get<std::string>() : "";
}

uint64_t number_of(const json& j, const char* key, uint64_t most = UINT64_MAX)
{
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_unsigned()) return 0;
    const uint64_t v = it->get<uint64_t>();
    return v > most ? 0 : v;
}

// The members of `j` that are not among `known`, as a JSON object's text; "" for none.
std::string others(const json& j, std::initializer_list<const char*> known)
{
    json out = json::object();
    for (const auto& [key, value] : j.items())
        if (std::ranges::none_of(known, [&key](const char* k) { return key == k; })) out[key] = value;
    return out.empty() ? "" : out.dump();
}

// `more` (others()' text) put back into `j`, what this build writes kept.
void put_back(json& j, const std::string& more)
{
    if (more.empty()) return;
    const json kept = json::parse(more, nullptr, false);
    if (!kept.is_object()) return;
    for (const auto& [key, value] : kept.items())
        if (!j.contains(key)) j[key] = value;
}
}   // namespace

std::string made_of(const InstalledGame& g)
{
    // FNV-1a over the add-ons' title ids: which ones, not only how many.
    uint64_t h = 0xCBF29CE484222325ull;
    for (const uint64_t id : g.dlcs)
        for (int byte = 0; byte < 8; byte++) h = (h ^ ((id >> (8 * byte)) & 0xFF)) * 0x100000001B3ull;
    std::string out = g.base ? "b" : "n";
    out += std::to_string(g.version) + "u" + std::to_string(g.update) + "d" + std::to_string(g.dlcs.size());
    if (!g.dlcs.empty()) out += "-" + title_id::text(h);
    // Its Switch 2 Edition, when there: another game to read, with or without the first Switch one.
    if (g.edition) out += (g.first ? "+e" : "e") + std::to_string(g.edition_version);
    return out;
}

const KeptGame* KeptGames::find(uint64_t id) const
{
    const auto it = this->games.find(id);
    return it == this->games.end() ? nullptr : &it->second;
}

const KeptGame* KeptGames::same(const InstalledGame& g) const
{
    const KeptGame* kept = this->find(g.id);
    return kept && kept->made == made_of(g) ? kept : nullptr;
}

bool KeptGames::put(uint64_t id, KeptGame game)
{
    const auto it = this->games.find(id);
    if (it == this->games.end() && this->games.size() >= MAX_GAMES) return false;
    if (it != this->games.end() && game.more.empty()) game.more = it->second.more;
    this->games[id] = std::move(game);
    return true;
}

size_t KeptGames::keep_only(const std::vector<uint64_t>& ids)
{
    return std::erase_if(this->games, [&ids](const auto& entry) { return !std::ranges::contains(ids, entry.first); });
}

std::vector<uint64_t> KeptGames::ids() const
{
    std::vector<uint64_t> out;
    out.reserve(this->games.size());
    for (const auto& entry : this->games) out.push_back(entry.first);
    return out;
}

bool KeptGames::operator==(const KeptGames& other) const
{
    if (this->language != other.language || this->played != other.played || this->games.size() != other.games.size()) return false;
    return std::ranges::equal(this->games, other.games, [](const auto& a, const auto& b) {
        const KeptGame &x = a.second, &y = b.second;
        return a.first == b.first && x.made == y.made && x.name == y.name && x.version == y.version && x.size == y.size && x.icon == y.icon &&
               x.play_known == y.play_known && x.play_s == y.play_s && x.last_played == y.last_played &&
               x.launches == y.launches;
    });
}

std::string KeptGames::to_json() const
{
    json list = json::object();
    for (const auto& [id, g] : this->games) {
        json j = { { "made", g.made } };
        if (!g.name.empty()) j["name"] = g.name;
        if (!g.version.empty()) j["version"] = g.version;
        if (g.size) j["size"] = g.size;
        if (g.icon) j["icon"] = true;
        if (g.play_known) {
            j["play"] = g.play_s;
            if (g.launches) j["launches"] = g.launches;
            if (g.last_played) j["last"] = g.last_played;
        }
        put_back(j, g.more);
        list[title_id::text(id)] = std::move(j);
    }
    json root = { { "schema", SCHEMA }, { "language", this->language }, { "games", std::move(list) } };
    if (this->played.upto) {
        root["play_upto"] = this->played.upto;
        root["play_when"] = this->played.when;
    }
    put_back(root, this->more);
    klog::verbose("library", "kept games serialised: {} games", this->games.size());
    return root.dump();
}

bool KeptGames::from_json(const std::string& text)
{
    this->games.clear();
    this->more.clear();
    this->language = 0;
    this->played = {};
    const json root = json::parse(text, nullptr, false);
    if (!root.is_object()) {
        klog::warn("library", "kept games: not a JSON object ({} bytes)", text.size());
        return false;
    }
    const auto schema = root.find("schema");
    const auto list = root.find("games");
    if (schema == root.end() || !schema->is_number_integer() || schema->get<int64_t>() != SCHEMA || list == root.end() ||
        !list->is_object()) {
        klog::warn("library", "kept games: no games, or a schema other than {}", SCHEMA);
        return false;
    }
    this->language = (uint8_t)number_of(root, "language", UINT8_MAX);
    this->more = others(root, { "schema", "language", "play_upto", "play_when", "games" });
    this->played = { number_of(root, "play_upto"), number_of(root, "play_when") };
    for (const auto& [key, j] : list->items()) {
        if (key.size() != 16 || key.find_first_not_of("0123456789ABCDEF") != std::string::npos || !j.is_object()) continue;
        KeptGame g;
        g.made = string_of(j, "made", 64);
        if (g.made.empty()) continue;   // nothing to tell whether it still holds
        g.name = string_of(j, "name", 0x200);
        g.version = string_of(j, "version", 0x20);
        g.size = number_of(j, "size");
        const auto icon = j.find("icon");
        g.icon = icon != j.end() && icon->is_boolean() && icon->get<bool>();
        const auto play = j.find("play");
        g.play_known = play != j.end() && play->is_number_unsigned();
        if (g.play_known) {
            g.play_s = play->get<uint64_t>();
            g.launches = (uint32_t)number_of(j, "launches", UINT32_MAX);
            g.last_played = number_of(j, "last");
        }
        g.more = others(j, { "made", "name", "version", "size", "icon", "play", "launches", "last" });
        if (!this->put(*number::parse<uint64_t>(key, 16), std::move(g))) break;   // 16 hex digits, checked above
    }
    klog::debug("library", "kept games read: {} of {}, language {}, {} bytes", this->games.size(), list->size(),
                this->language, text.size());
    return true;
}

bool KeptGames::newer(const std::string& text)
{
    const json root = json::parse(text, nullptr, false);
    if (!root.is_object()) return false;
    const auto schema = root.find("schema");   // a newer one is above 0: JSON's unsigned
    return schema != root.end() && schema->is_number_unsigned() && schema->get<uint64_t>() > (uint64_t)SCHEMA;
}

}   // namespace library
