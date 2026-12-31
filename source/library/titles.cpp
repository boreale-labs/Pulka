// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/titles.hpp"

#include <algorithm>
#include <atomic>
#include <format>
#include <chrono>
#include <map>

#include "util/klog.hpp"

namespace library
{
namespace
{
// U+00C0..U+00FF without their accents, lower case ("" for × and ÷, kept).
const char* const LATIN1[64] = {
    "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
    "d", "n", "o", "o", "o", "o", "o", "",  "o", "u", "u", "u", "u", "y", "th", "ss",
    "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
    "d", "n", "o", "o", "o", "o", "o", "",  "o", "u", "u", "u", "u", "y", "th", "y",
};

std::string hex16(uint64_t id)
{
    return std::format("{:016x}", id);
}

}   // namespace

std::string fold(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); i++) {
        const unsigned char c = (unsigned char)text[i];
        if (c < 0x80) {
            out += (char)(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
            continue;
        }
        if ((c == 0xc3 || c == 0xc5) && i + 1 < text.size()) {
            const unsigned char next = (unsigned char)text[i + 1];
            const uint32_t      cp = ((uint32_t)(c & 0x1f) << 6) | (next & 0x3f);
            const char*         plain = nullptr;
            if (cp >= 0xc0 && cp <= 0xff && LATIN1[cp - 0xc0][0]) plain = LATIN1[cp - 0xc0];
            if (cp == 0x152 || cp == 0x153) plain = "oe";
            if (plain) {
                out += plain;
                i++;
                continue;
            }
        }
        out += (char)c;
    }
    return out;
}

std::string clean_name(const std::string& name)
{
    std::string out;
    int         depth = 0;
    for (char c : name) {
        if (c == '[') depth++;
        else if (c == ']' && depth > 0) depth--;
        else if (depth == 0) out += c;
    }
    const size_t dot = out.find_last_of('.');
    if (dot != std::string::npos && out.size() - dot <= 5) {
        std::string ext = fold(out.substr(dot + 1));
        if (ext == "nsp" || ext == "nsz" || ext == "xci" || ext == "xcz") out.resize(dot);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '_' || out.back() == '-'))
        out.pop_back();
    while (!out.empty() && out.front() == ' ')
        out.erase(out.begin());
    return out.empty() ? name : out;
}

long latest_update(const Title& t)
{
    return t.updates.empty() ? -1 : (long)t.updates.front();
}

namespace
{
std::atomic<bool> s_switch2{ false };
}

void set_console_switch2(bool switch2)
{
    klog::info("library", "console: a Switch {}, {}", switch2 ? 2 : 1, switch2 ? "everything is shown" : "what is made for a Switch 2 is left out");
    s_switch2 = switch2;
}

bool console_switch2()
{
    return s_switch2;
}

bool runs_here(uint64_t title_id)
{
    return console_switch2() || !switch2_title(title_id);
}

void keep_runnable(Catalog& catalog)
{
    if (console_switch2()) return;
    constexpr size_t    GONE = SIZE_MAX;
    std::vector<size_t> place(catalog.items.size(), GONE);
    size_t              kept = 0;
    for (size_t i = 0; i < catalog.items.size(); i++) {
        Item& it = catalog.items[i];
        if (it.switch2_only()) {
            klog::verbose("library", "left out, made for a Switch 2: {:016X} v{} ({})", it.title_id, it.version, it.placed() ? "nup" : "id in 04");
            continue;
        }
        place[i] = kept;
        if (kept != i) catalog.items[kept] = std::move(it);
        kept++;
    }
    const size_t left = catalog.items.size() - kept;
    if (!left) return;
    catalog.items.resize(kept);
    size_t emptied = 0;
    std::erase_if(catalog.sections, [&](Section& s) {
        const bool had = !s.items.empty();
        std::erase_if(s.items, [&](size_t i) { return i >= place.size() || place[i] == GONE; });
        for (size_t& i : s.items) i = place[i];
        const bool gone = had && s.items.empty();
        emptied += gone;
        return gone;
    });
    klog::debug("library", "{} item(s) made for a Switch 2 left out, {} section(s) left empty", left, emptied);
}

long edition_item(const Title& t)
{
    return console_switch2() ? t.edition : -1;
}

long game_item(const Title& t)
{
    const long edition = edition_item(t);
    return edition >= 0 ? edition : t.base;
}

uint64_t installed_edition(const std::map<uint64_t, uint32_t>& installed, uint64_t game)
{
    if (!game || is_edition(game)) return 0;
    const auto it = installed.lower_bound(first_edition_of(game));
    return it != installed.end() && it->first <= last_edition_of(game) ? it->first : 0;
}

std::vector<Title> group_titles(const Catalog& catalog)
{
    const auto                  t0 = std::chrono::steady_clock::now();
    std::vector<Title>          titles;
    std::map<uint64_t, size_t>  by_id;
    const auto& items = catalog.items;
    std::vector<size_t>         title_of(items.size());
    size_t                      editions = 0;
    for (size_t i = 0; i < items.size(); i++) {
        const Item& it = items[i];
        Title*      t = nullptr;
        if (it.title_id) {
            const uint64_t base = base_of(it.title_id);
            const auto     found = by_id.find(base);
            if (found == by_id.end()) {
                by_id[base] = titles.size();
                titles.emplace_back();
                titles.back().id = base;
            }
            t = &titles[by_id[base]];
        } else {
            titles.emplace_back();
            t = &titles.back();
        }
        const Kind kind = it.kind != Kind::Unknown ? it.kind : it.title_id ? kind_of(it.title_id) : Kind::Base;
        if (kind == Kind::Update) t->updates.push_back(i);
        else if (kind == Kind::Dlc) t->dlcs.push_back(i);
        // Its Switch 2 Edition, beside the base game: the newest dump of it, another one is not listed.
        else if (is_edition(it.title_id)) {
            editions++;
            klog::verbose("library", "edition {:016X} v{} listed under {:016X}", it.title_id, it.version, t->id);
            if (t->edition < 0 || items[(size_t)t->edition].version < it.version) t->edition = (long)i;
        }
        // A second base game of the same id (another dump): the newest.
        else if (t->base < 0 || items[(size_t)t->base].version < it.version) t->base = (long)i;
        else t->dlcs.push_back(i);
        // What this console can take of it: not an edition a Switch 1 cannot run.
        if (!is_edition(it.title_id) || console_switch2()) t->size += it.size;
        title_of[i] = (size_t)(t - titles.data());
    }
    // A game can be in several sections.
    for (const Section& s : catalog.sections)
        for (size_t place = 0; place < s.items.size(); place++)
            titles[title_of[s.items[place]]].sections.try_emplace(s.id, place);

    for (Title& t : titles) {
        std::sort(t.updates.begin(), t.updates.end(),
                  [&](size_t a, size_t b) { return items[a].version > items[b].version; });
        sort_folded(t.dlcs, [&](size_t i) -> const std::string& { return items[i].name; });
        // Its name: the base game's, else its first item's, without the
        // file's tags.
        const Item& first = items[t.base >= 0 ? (size_t)t.base : t.edition >= 0 ? (size_t)t.edition : !t.updates.empty() ? t.updates.front() : t.dlcs.front()];
        t.name = clean_name(first.name);
    }
    if (editions)
        klog::debug("library", "{} Switch 2 Edition(s) in the catalogue, {}", editions,
                    console_switch2() ? "offered" : "not offered: this console cannot run them");
    klog::debug("library", "titles grouped: {} items -> {} titles in {} ms", items.size(), titles.size(),
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return titles;
}

std::vector<size_t> select_titles(const std::vector<Title>& titles, const std::string& query, Sort sort,
                                  const std::string& section, const Selection& selection)
{
    const auto          t0 = std::chrono::steady_clock::now();
    const std::string   q = fold(query);
    // A title id is looked for by 8 hex digits at least: fewer would match
    // most games ("0100…").
    const bool by_id = q.size() >= 8 && q.find_first_not_of("0123456789abcdef") == std::string::npos;
    const Filter& f = selection.filter;
    std::vector<size_t> out;
    std::vector<std::string> names(titles.size()), publishers(titles.size());
    std::vector<uint32_t>    dates(titles.size());
    std::vector<int>         figures(titles.size(), 0);
    std::vector<size_t>      places(titles.size(), 0);
    const bool               best = sort == Sort::BestKnown || sort == Sort::BestReviewed || sort == Sort::BestRated;
    for (size_t i = 0; i < titles.size(); i++) {
        const Title& t = titles[i];
        if (!section.empty()) {
            const auto in = t.sections.find(section);
            if (in == t.sections.end()) continue;
            places[i] = in->second;
        }
        names[i] = fold(t.name);
        if (!q.empty() && !names[i].contains(q) && !(by_id && t.id && hex16(t.id).find(q) != std::string::npos) &&
            !(q.size() >= 3 && selection.related && t.id && fold(selection.related(t.id)).contains(q)))
            continue;
        const Facts facts = selection.facts && t.id ? selection.facts(t.id) : Facts();
        if (!matches(f, facts)) continue;
        // A series, a studio, a mode or a theme asked: a game Atlas does not know has none.
        if ((!f.series.empty() || !f.studio.empty() || !f.mode.empty() || !f.theme.empty()) && !(selection.traits && t.id && selection.traits(t.id, f)))
            continue;
        if (best && selection.score && t.id) figures[i] = selection.score(t.id, sort);
        if (f.state != Filter::State::Any && selection.state) {
            const TitleState st = selection.state(t);
            if ((f.state == Filter::State::Missing && st.base) || (f.state == Filter::State::Installed && !st.base) ||
                (f.state == Filter::State::ToUpdate && !st.update_available) ||
                (f.state == Filter::State::DlcsMissing && !st.dlcs_missing))
                continue;
        }
        publishers[i] = fold(facts.publisher);
        dates[i] = facts.release_date;
        out.push_back(i);
    }
    std::stable_sort(out.begin(), out.end(), [&](size_t a, size_t b) {
        const Title& x = titles[a];
        const Title& y = titles[b];
        if (sort == Sort::Newest && dates[a] != dates[b]) return dates[a] > dates[b];
        if (best && figures[a] != figures[b]) return figures[a] > figures[b];
        if (sort == Sort::Section && places[a] != places[b]) return places[a] < places[b];
        if (sort == Sort::Largest && x.size != y.size) return x.size > y.size;
        if (sort == Sort::Publisher && publishers[a] != publishers[b]) {
            // Those with no publisher known last.
            if (publishers[a].empty() || publishers[b].empty()) return publishers[b].empty();
            return publishers[a] < publishers[b];
        }
        return names[a] < names[b];
    });
    klog::debug("library", "titles selected: {} of {} (query {} chars, sort {}, section {}, state {}) in {} ms", out.size(),
                titles.size(), q.size(), (int)sort, section.empty() ? "any" : "set", (int)f.state,
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    return out;
}

bool is_installed(const Item& item, const std::map<uint64_t, uint32_t>& installed)
{
    if (!item.title_id) return false;
    const auto it = installed.find(item.title_id);
    return it != installed.end() && it->second >= item.version;
}

namespace
{
std::set<uint64_t> s_rebuilt;
}

void set_rebuilt(std::set<uint64_t> base_ids)
{
    klog::debug("library", "rebuilt titles: {} -> {}", s_rebuilt.size(), base_ids.size());
    s_rebuilt = std::move(base_ids);
}

bool prune_rebuilt(std::set<uint64_t>& rebuilt, const std::map<uint64_t, uint32_t>& installed,
                   const std::set<uint64_t>& keep)
{
    if (installed.empty()) {
        klog::verbose("library", "rebuilt prune: nothing installed, kept as is ({})", rebuilt.size());
        return false;
    }
    const size_t gone = std::erase_if(rebuilt, [&](uint64_t id) { return !installed.contains(id) && !keep.contains(id); });
    if (gone > 0) klog::debug("library", "rebuilt prune: {} no longer installed, {} left", gone, rebuilt.size());
    return gone > 0;
}

TitleState state_of(const Title& t, const Catalog& catalog, const std::map<uint64_t, uint32_t>& installed)
{
    TitleState st;
    if (!t.id) return st;
    const auto     base = installed.find(t.id);
    const uint64_t edition = installed_edition(installed, t.id);
    if (base == installed.end() && !edition) return st;
    st.base = true;
    st.edition = edition != 0;
    if (base != installed.end()) st.version = base->second;
    if (edition) st.version = std::max(st.version, installed.at(edition));
    const auto update = installed.find(t.id | 0x800);
    if (update != installed.end() && update->second > st.version) st.version = update->second;
    const long latest = latest_update(t);
    st.rebuilt = s_rebuilt.contains(t.id);
    st.update_available = !st.rebuilt && latest >= 0 && catalog.items[(size_t)latest].version > st.version;
    for (size_t i : t.dlcs)
        if (!is_installed(catalog.items[i], installed)) st.dlcs_missing++;
    return st;
}

}   // namespace library
