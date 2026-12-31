// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/release_watch.hpp"

#include <chrono>
#include <format>
#include <set>

namespace library
{

namespace
{
std::string key_of(uint64_t id)
{
    return std::format("{:016X}", id);
}

long days_of(uint32_t date)
{
    const std::chrono::year_month_day d{ std::chrono::year((int)(date / 10000)), std::chrono::month(date / 100 % 100),
                                         std::chrono::day(date % 100) };
    return std::chrono::sys_days(d).time_since_epoch().count();
}

uint32_t number(const nlohmann::json& entry, const char* key)
{
    const auto it = entry.find(key);
    return it != entry.end() && it->is_number_unsigned() && it->get<uint64_t>() <= 29991231 ? it->get<uint32_t>() : 0;
}
}   // namespace

bool ReleaseWatch::look(const std::vector<Wished>& wished, uint32_t today)
{
    nlohmann::json& games = this->root["games"];
    bool            changed = false;
    std::set<std::string> kept;
    for (const Wished& w : wished) {
        const std::string key = key_of(w.id);
        kept.insert(key);
        const bool due = w.day && w.day <= today;
        if (!games.contains(key) || !games[key].is_object()) {
            games[key] = { { "since", today } };
            if (due) games[key]["quiet"] = true;
            changed = true;
            continue;
        }
        nlohmann::json& entry = games[key];
        if (entry.contains("quiet") || entry.contains("out") || !due) continue;
        if (w.day < number(entry, "since") || w.installed)
            entry["quiet"] = true;
        else {
            entry["out"] = w.day;
            entry["told"] = today;
        }
        changed = true;
    }
    for (auto it = games.begin(); it != games.end();) {
        if (kept.contains(it.key()))
            ++it;
        else {
            it = games.erase(it);
            changed = true;
        }
    }
    return changed;
}

uint32_t ReleaseWatch::telling(uint64_t id, uint32_t today) const
{
    const nlohmann::json& games = this->root["games"];
    const auto            it = games.find(key_of(id));
    if (it == games.end() || !it->is_object()) return 0;
    const uint32_t out = number(*it, "out"), told = number(*it, "told");
    return out && told && days_of(today) - days_of(told) <= SHOWN_DAYS ? out : 0;
}

bool ReleaseWatch::from_json(const std::string& text)
{
    this->root = { { "schema", SCHEMA }, { "games", nlohmann::json::object() } };
    nlohmann::json read = nlohmann::json::parse(text, nullptr, false);
    if (!read.is_object() || !read.contains("schema") || read["schema"] != SCHEMA || !read.contains("games") ||
        !read["games"].is_object())
        return false;
    this->root = std::move(read);
    return true;
}

bool ReleaseWatch::newer(const std::string& text)
{
    const nlohmann::json read = nlohmann::json::parse(text, nullptr, false);
    return read.is_object() && read.contains("schema") && read["schema"].is_number_integer() && read["schema"].get<int64_t>() > SCHEMA;
}

}   // namespace library
