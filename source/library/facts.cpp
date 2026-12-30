// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/facts.hpp"
#include "util/number.hpp"
#include "util/title_id.hpp"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <set>
#include <string_view>
#include <utility>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"

namespace library
{
namespace
{
constexpr int SCHEMA = 1;

std::vector<std::string> strings_of(const nlohmann::json& j, const char* key, size_t max, size_t size)
{
    std::vector<std::string> out;
    const auto               it = j.find(key);
    if (it == j.end() || !it->is_array()) return out;
    for (const auto& v : *it)
        if (out.size() < max && v.is_string() && !v.get_ref<const std::string&>().empty() &&
            v.get_ref<const std::string&>().size() <= size)
            out.push_back(v.get<std::string>());
    return out;
}

std::string string_of(const nlohmann::json& j, const char* key, size_t size)
{
    const auto it = j.find(key);
    return it != j.end() && it->is_string() && it->get_ref<const std::string&>().size() <= size ? it->get<std::string>() : "";
}

template <typename T>
T number_of(const nlohmann::json& j, const char* key, T most)
{
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_unsigned()) return 0;
    const uint64_t v = it->get<uint64_t>();
    return v > (uint64_t)most ? 0 : (T)v;
}

// A genre as it is compared: ASCII lower case, whatever stands between its words read as one space.
std::string plain(const std::string& genre)
{
    std::string out;
    for (const char c : genre) {
        const bool gap = c == ' ' || c == '-' || c == '_' || c == '/' || c == '&';
        if (gap && (out.empty() || out.back() == ' ')) continue;
        out += gap ? ' ' : c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// The words servers write for a genre Nlib API has a name for. Its own names
// are found without being listed here, but for those of several words.
constexpr std::pair<std::string_view, std::string_view> GENRES[] = {
    { "2d platformer", "Platformer" },     { "3d platformer", "Platformer" },
    { "action platformer", "Platformer" }, { "platform", "Platformer" },
    { "platforming", "Platformer" },       { "platforms", "Platformer" },
    { "role playing", "Role-Playing" },    { "role playing game", "Role-Playing" },
    { "rpg", "Role-Playing" },             { "action rpg", "Role-Playing" },
    { "jrpg", "Role-Playing" },            { "tactical rpg", "Role-Playing" },
    { "board game", "Board Game" },        { "board games", "Board Game" },
    { "tabletop", "Board Game" },          { "card game", "Board Game" },
    { "first person", "First-Person" },    { "first person shooter", "Shooter" },
    { "fps", "Shooter" },                  { "third person shooter", "Shooter" },
    { "shoot em up", "Shooter" },          { "shmup", "Shooter" },
    { "farming", "Simulation" },           { "farming simulation", "Simulation" },
    { "life simulation", "Simulation" },   { "simulator", "Simulation" },
    { "sim", "Simulation" },               { "management", "Simulation" },
    { "sport", "Sports" },                 { "driving", "Racing" },
    { "kart racing", "Racing" },           { "party game", "Party" },
    { "rhythm", "Music" },                 { "beat em up", "Fighting" },
    { "puzzles", "Puzzle" },               { "tactics", "Strategy" },
    { "turn based strategy", "Strategy" }, { "real time strategy", "Strategy" },
    { "educational", "Education" },
};
}   // namespace

std::vector<std::string> genre_words(const std::vector<std::string>& genres)
{
    std::vector<std::string> out;
    const auto add = [&out](std::string genre) {
        const std::string word = plain(genre);
        if (word.empty()) return;
        if (const auto* const known = std::ranges::find(GENRES, word, &std::pair<std::string_view, std::string_view>::first); known != std::end(GENRES))
            genre = known->second;
        else if (genre.front() >= 'a' && genre.front() <= 'z') genre.front() = (char)(genre.front() - 'a' + 'A');
        if (std::ranges::none_of(out, [&genre](const std::string& have) { return plain(have) == plain(genre); })) out.push_back(std::move(genre));
    };
    for (const std::string& genre : genres) {
        // Two genres in one, "action-adventure": each its own
        if (const std::string word = plain(genre); word == "action adventure" || word == "adventure action") {
            add("Action");
            add("Adventure");
        } else add(genre);
    }
    return out;
}

const Facts* FactsBook::find(uint64_t base_id) const
{
    const auto it = this->games.find(base_id);
    return it == this->games.end() ? nullptr : &it->second;
}

bool FactsBook::put(uint64_t base_id, Facts facts)
{
    if (!base_id) return false;
    facts.categories = genre_words(facts.categories);
    const auto it = this->games.find(base_id);
    if (it != this->games.end()) {
        it->second = std::move(facts);
        return true;
    }
    if (this->games.size() >= MAX_FACTS) {
        klog::warn("library", "facts: limit of {} games reached, one dropped", MAX_FACTS);
        return false;
    }
    this->games.emplace(base_id, std::move(facts));
    return true;
}

bool fill_facts(Facts& into, Facts from)
{
    bool       added = false;
    const auto take = [&added]<typename T>(T& to, T& value) {
        if (to != T{} || value == T{}) return;
        to = std::move(value);
        added = true;
    };
    from.categories = genre_words(from.categories);
    take(into.name, from.name);
    take(into.publisher, from.publisher);
    take(into.developer, from.developer);
    take(into.release_date, from.release_date);
    take(into.categories, from.categories);
    take(into.languages, from.languages);
    take(into.rating, from.rating);
    take(into.players, from.players);
    take(into.nsu_id, from.nsu_id);
    take(into.demo, from.demo);
    return added;
}

bool FactsBook::fill(uint64_t base_id, Facts facts)
{
    const auto it = this->games.find(base_id);
    if (it == this->games.end()) return this->put(base_id, std::move(facts));
    return fill_facts(it->second, std::move(facts));
}

void FactsBook::add_missing_fields(const FactsBook& from)
{
    for (const auto& [id, f] : from.games) this->fill(id, f);
}

void FactsBook::add_missing(const FactsBook& older)
{
    const size_t before = this->games.size();
    for (const auto& [id, f] : older.games)
        if (!this->games.contains(id) && this->games.size() < MAX_FACTS) this->games.emplace(id, f);
    klog::debug("library", "facts merged: {} older, {} added, {} in all", older.games.size(), this->games.size() - before,
                this->games.size());
}

std::string FactsBook::to_json() const
{
    nlohmann::json out = nlohmann::json::object();
    for (const auto& [id, f] : this->games) {
        const std::string key = title_id::text(id);
        nlohmann::json j = nlohmann::json::object();
        if (!f.name.empty()) j["name"] = f.name;
        if (!f.publisher.empty()) j["publisher"] = f.publisher;
        if (!f.developer.empty()) j["developer"] = f.developer;
        if (f.release_date) j["date"] = f.release_date;
        if (!f.categories.empty()) j["categories"] = f.categories;
        if (!f.languages.empty()) j["languages"] = f.languages;
        if (!f.rating.empty()) j["rating"] = f.rating;
        if (f.players) j["players"] = f.players;
        if (f.demo) j["demo"] = true;
        if (f.nsu_id) j["nsu"] = f.nsu_id;
        out[key] = std::move(j);
    }
    nlohmann::json root = { { "schema", SCHEMA }, { "games", std::move(out) } };
    klog::verbose("library", "facts serialised: {} games", this->games.size());
    return root.dump();
}

bool FactsBook::from_json(const std::string& text)
{
    const auto t0 = std::chrono::steady_clock::now();
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object()) {
        klog::warn("library", "facts: not a JSON object ({} bytes)", text.size());
        return false;
    }
    const auto schema = root.find("schema");
    const auto list = root.find("games");
    if (schema == root.end() || !schema->is_number_integer() || schema->get<int>() != SCHEMA || list == root.end() ||
        !list->is_object()) {
        klog::warn("library", "facts: missing games or schema other than {}", SCHEMA);
        return false;
    }
    this->games.clear();
    for (const auto& [key, j] : list->items()) {
        if (key.size() != 16 || key.find_first_not_of("0123456789ABCDEF") != std::string::npos || !j.is_object()) continue;
        Facts f;
        f.name = string_of(j, "name", 256);
        f.publisher = string_of(j, "publisher", 128);
        f.developer = string_of(j, "developer", 128);
        f.release_date = number_of<uint32_t>(j, "date", 99991231);
        f.categories = strings_of(j, "categories", 8, 64);
        f.languages = strings_of(j, "languages", 16, 8);
        f.rating = strings_of(j, "rating", 16, 64);
        f.players = number_of<int>(j, "players", 99);
        const auto demo = j.find("demo");
        f.demo = demo != j.end() && demo->is_boolean() && demo->get<bool>();
        f.nsu_id = number_of<uint64_t>(j, "nsu", UINT64_MAX);
        this->put(*number::parse<uint64_t>(key, 16), std::move(f));   // 16 hex digits, checked above
    }
    klog::debug("library", "facts read: {} of {} games, {} bytes in {} ms", this->games.size(), list->size(), text.size(),
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return true;
}

bool FactsBook::newer(const std::string& text)
{
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object()) return false;
    const auto schema = root.find("schema");   // a newer one is above 0: JSON's unsigned
    return schema != root.end() && schema->is_number_unsigned() && schema->get<uint64_t>() > (uint64_t)SCHEMA;
}

std::vector<std::string> FactsBook::categories() const
{
    std::set<std::string> all;
    for (const auto& g : this->games) all.insert(g.second.categories.begin(), g.second.categories.end());
    return { all.begin(), all.end() };
}

std::vector<std::string> FactsBook::publishers() const
{
    std::set<std::string> all;
    for (const auto& g : this->games)
        if (!g.second.publisher.empty()) all.insert(g.second.publisher);
    return { all.begin(), all.end() };
}

size_t Filter::active() const
{
    return (size_t)!this->genre.empty() + (size_t)!this->publisher.empty() + (size_t)!this->language.empty() + (size_t)!this->series.empty() + (size_t)!this->studio.empty() + (size_t)!this->mode.empty() + (size_t)!this->theme.empty() +
           (size_t)(this->players != 0) + (size_t)this->hide_demos + (size_t)(this->state != State::Any);
}

bool matches(const Filter& filter, const Facts& facts)
{
    auto has = [](const std::vector<std::string>& list, const std::string& v) {
        return std::ranges::contains(list, v);
    };
    if (!filter.genre.empty() && !has(facts.categories, filter.genre)) return false;
    if (!filter.publisher.empty() && facts.publisher != filter.publisher) return false;
    if (!filter.language.empty() && !has(facts.languages, filter.language)) return false;
    if (filter.players == 1 && facts.players != 1) return false;
    if (filter.players >= 2 && facts.players < 2) return false;
    return !(filter.hide_demos && facts.demo);
}

uint32_t date_of(const std::string& ymd)
{
    if (ymd.size() != 10 || ymd[4] != '-' || ymd[7] != '-') return 0;
    uint32_t v = 0;
    for (size_t i : { 0, 1, 2, 3, 5, 6, 8, 9 }) {
        if (ymd[i] < '0' || ymd[i] > '9') return 0;
        v = v * 10 + (uint32_t)(ymd[i] - '0');
    }
    return v;
}

}   // namespace library
