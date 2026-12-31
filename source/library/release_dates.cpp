// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/release_dates.hpp"

#include <algorithm>
#include <chrono>
#include <format>

#include <aurore/extern/nlohmann/json.hpp>

#include "library/atlas.hpp"
#include "library/signals.hpp"
#include "util/klog.hpp"

namespace library
{

namespace
{
constexpr const char* REGIONS[] = { "US", "GB", "JP" };   // dates.json's, and Store's order
constexpr size_t      US = 0, GB = 1, JP = 2;

// A language of Pulka -> the region of dates.json, then the country and
// language of the eShop's address. Any other reads the American one.
struct Place
{
    std::string_view locale;
    size_t           region;
    std::string_view country, tongue;
};
constexpr Place PLACES[] = {
    { "en-US", US, "US", "en" }, { "fr", GB, "FR", "fr" },     { "fr-CA", US, "CA", "fr" }, { "de", GB, "DE", "de" },
    { "es", GB, "ES", "es" },    { "es-419", US, "MX", "es" }, { "it", GB, "IT", "it" },    { "nl", GB, "NL", "nl" },
    { "pt", GB, "PT", "pt" },    { "pt-BR", US, "BR", "pt" },  { "ru", GB, "RU", "ru" },    { "ja", JP, "JP", "ja" },
};
// Where a region's own page is, for who has none in theirs.
constexpr Place HOMES[] = { { "", US, "US", "en" }, { "", GB, "GB", "en" }, { "", JP, "JP", "ja" } };

const Place& place_of(std::string_view locale)
{
    for (const Place& p : PLACES)
        if (p.locale == locale) return p;
    return PLACES[0];
}

std::string page(const Place& p, std::string_view nsu_id)
{
    return std::format("https://ec.nintendo.com/{}/{}/titles/{}", p.country, p.tongue, nsu_id);
}

// `v` when it is a day that exists, as YYYYMMDD; else 0 (the placeholder of a store too).
uint32_t day_in(const nlohmann::json& v)
{
    if (!v.is_number_unsigned() || v.get<uint64_t>() > 29991231) return 0;
    const uint32_t n = v.get<uint32_t>();
    const std::chrono::year_month_day d{ std::chrono::year((int)(n / 10000)), std::chrono::month(n / 100 % 100),
                                         std::chrono::day(n % 100) };
    return n >= 19700101 && d.ok() ? n : 0;
}

bool is_store_id(const std::string& s)
{
    return !s.empty() && s.size() <= 20 && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; });
}
}   // namespace

std::string eshop_page(std::string_view locale, std::string_view nsu_id)
{
    return page(place_of(locale), nsu_id);
}

bool DatesBook::from_json(const std::string& text)
{
    this->games.clear();
    this->day.clear();
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (!root.is_object() || root.value("schema", 0) != ATLAS_SCHEMA || !root.contains("games") || !root["games"].is_object()) {
        klog::warn("insights", "dates: unreadable or of another schema ({} bytes)", text.size());
        return false;
    }
    const auto generated = root.find("generated");
    if (generated == root.end() || !generated->is_string() || !is_day(generated->get<std::string>())) {
        klog::warn("insights", "dates: no valid generation day");
        return false;
    }
    for (const auto& [key, value] : root["games"].items()) {
        if (this->games.size() >= MAX_GAMES) break;
        const uint64_t id = base_id_of(key);
        if (!id || !value.is_object()) continue;
        Entry entry;
        bool  said = false;
        if (const auto shops = value.find("eshop"); shops != value.end() && shops->is_object())
            for (size_t r = 0; r < std::size(REGIONS); r++) {
                const auto row = shops->find(REGIONS[r]);
                if (row == shops->end() || !row->is_array() || row->size() != 2) continue;
                entry.stores[r].day = day_in((*row)[0]);
                if ((*row)[1].is_string() && is_store_id((*row)[1].get<std::string>()))
                    entry.stores[r].nsu_id = (*row)[1].get<std::string>();
                said = said || entry.stores[r].day || !entry.stores[r].nsu_id.empty();
            }
        if (const auto e = value.find("expected"); e != value.end() && e->is_array() && e->size() == 2 && (*e)[1].is_string()) {
            const std::string how = (*e)[1].get<std::string>();
            const uint32_t    first = day_in((*e)[0]);
            if (first && (how == "day" || how == "month" || how == "quarter" || how == "year")) {
                entry.expected = first;
                entry.precision = how == "month"     ? Precision::Month
                                  : how == "quarter" ? Precision::Quarter
                                  : how == "year"    ? Precision::Year
                                                     : Precision::None;
                said = true;
            }
        }
        if (const auto n = value.find("name"); n != value.end() && n->is_string() && n->get_ref<const std::string&>().size() <= 200)
            entry.name = n->get<std::string>();
        if (said) this->games[id] = std::move(entry);
    }
    this->day = generated->get<std::string>();
    klog::debug("insights", "dates read ({}): {} games, {} bytes", this->day, this->games.size(), text.size());
    return true;
}

std::string DatesBook::name_of(uint64_t id) const
{
    const auto it = this->games.find(id);
    return it == this->games.end() ? std::string() : it->second.name;
}

std::optional<Release> DatesBook::release(uint64_t id, std::string_view locale) const
{
    const auto it = this->games.find(id);
    if (it == this->games.end()) return std::nullopt;
    const Entry& entry = it->second;
    const Place& place = place_of(locale);
    Release      out;
    if (const std::string& own = entry.stores[place.region].nsu_id; !own.empty()) out.url = page(place, own);
    for (size_t r = 0; out.url.empty() && r < std::size(HOMES); r++)
        if (!entry.stores[r].nsu_id.empty()) out.url = page(HOMES[r], entry.stores[r].nsu_id);
    out.day = entry.stores[place.region].day;
    for (const Store& s : entry.stores)
        if (!entry.stores[place.region].day && s.day && (!out.day || s.day < out.day)) out.day = s.day;
    if (!out.day && entry.expected) {
        if (entry.precision == Precision::None)
            out.day = entry.expected;
        else {
            out.precision = entry.precision;
            out.first = entry.expected;
        }
    }
    if (!out.day && out.precision == Precision::None && out.url.empty()) return std::nullopt;
    return out;
}

}   // namespace library
