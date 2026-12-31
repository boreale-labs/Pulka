// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/homebrew_map.hpp"
#include "lantern_app/why.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <optional>

#include <lantern/requires.hpp>

#include "lantern_kit/session.hpp"
#include "library/catalog.hpp"
#include "library/server_reason.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;


namespace
{
constexpr uint32_t PER_PAGE = 100;
constexpr int      MAX_PAGES = 20;

std::string https_or_empty(const std::string& origin, std::string_view url)
{
    const std::string abs = library::resolve(origin, std::string(url));
    return abs.rfind("https://", 0) == 0 ? abs : std::string();
}

bool same_text(const std::string& a, const std::string& b)
{
    return std::ranges::equal(a, b, [](char x, char y) { return std::tolower((unsigned char)x) == std::tolower((unsigned char)y); });
}

// A Switch 2, and no package of the entry is listed for it while one is listed for a console.
bool for_another(const lantern::Homebrew& e, const std::string& console)
{
    if (console != "switch2") return false;
    bool named = false;
    for (const lantern::Package* p : lantern::packages_of(e)) {
        const auto consoles = lantern::consoles_of(*p);
        if (std::ranges::any_of(consoles, [&console](const auto& c) { return std::string_view(c) == console; })) return false;
        named |= !consoles.empty();
    }
    return named;
}
// A Switch 1, and the entry is for a Switch 2 as far as it says: every package names its consoles, a Switch 2
// among them and no Switch 1 (what says nothing is shown).
bool switch2_alone(const lantern::Homebrew& e)
{
    bool switch2 = false;
    for (const lantern::Package* p : lantern::packages_of(e)) {
        const auto consoles = lantern::consoles_of(*p);
        if (consoles.empty()) return false;
        for (const auto& c : consoles) {
            if (std::string_view(c) == "switch1") return false;
            switch2 |= std::string_view(c) == "switch2";
        }
    }
    return switch2;
}
}   // namespace

void add_homebrew(HomebrewList& list, std::span<const lantern::Homebrew> entries, const std::string& origin,
                  const std::string& arch, const std::string& console)
{
    const size_t before = list.items.size();
    for (const lantern::Homebrew& e : entries) {
        if (list.items.size() >= MAX_HOMEBREW) {
            list.truncated = true;
            klog::warn("homebrew", "list truncated at {} entries", MAX_HOMEBREW);
            return;
        }
        if (console == "switch1" && switch2_alone(e)) {
            klog::verbose("homebrew", "entry {} left out: listed for a Switch 2 alone", std::string(e.id));
            continue;
        }
        // The one listed for this console among `console_packages` is taken in the entry's place, so that what reads
        // the entry's package later (console check, install, peers) reads that one.
        std::optional<lantern::Homebrew> swapped;
        if (!console.empty()) {
            const lantern::Package& mine = lantern::pick_for_console(e, console);
            if (&mine != &e.package) {
                swapped = e;
                swapped->package = mine;
                swapped->packages.clear();
            }
        }
        const lantern::Homebrew& used = swapped ? *swapped : e;
        const auto               package = lantern::pick_package(used, arch);
        const std::string url = package ? https_or_empty(origin, (*package)->file) : std::string();
        if (url.empty() || e.id.empty() || (e.port && !lantern::check_port(e))) {
            klog::verbose("homebrew", "entry skipped: url={} id={} port={}", !url.empty(), !e.id.empty(),
                          e.port.has_value());
            list.skipped++;
            continue;
        }
        HomebrewItem item;
        item.entry       = used;
        item.apart       = for_another(e, console);
        item.url         = url;
        if ((*package)->chunks) item.chunks_url = https_or_empty(origin, (*package)->chunks->url);
        item.size        = (*package)->size;
        item.name        = library::display_text(std::string(e.name), 128);
        item.author      = library::display_text(std::string(e.author), 128);
        item.summary     = library::display_text(std::string(e.summary), 256);
        item.description = library::display_text(std::string(e.description), 2048);
        item.version     = library::display_text(std::string(e.version), 32);
        if (e.icon) item.icon = https_or_empty(origin, e.icon->url);
        if (item.name.empty()) item.name = std::string(e.id);
        list.items.push_back(std::move(item));
    }
    klog::debug("homebrew", "entries mapped: {} of {} kept (arch {})", list.items.size() - before, entries.size(), arch);
}

std::string firmware_needed(const lantern::Homebrew& e, std::string_view here)
{
    if (!e.requires_ || !e.requires_->min) return {};
    for (const auto& [key, raw] : e.requires_->min->members) {
        if (std::string_view(key) != "firmware") continue;
        // The value as the server wrote it: a JSON text keeps its quotes.
        const std::string_view value(raw);
        if (value.size() < 3 || value.front() != '"' || value.back() != '"') return {};
        const std::string_view need  = value.substr(1, value.size() - 2);
        const auto             order = lantern::compare_dotted(here, need);
        return order && *order < 0 ? library::display_text(std::string(need), 32) : std::string();
    }
    return {};
}

std::vector<size_t> same_app(const HomebrewList& list, size_t index)
{
    std::vector<size_t> out;
    if (index >= list.items.size() || list.items[index].author.empty()) return out;
    const HomebrewItem& item = list.items[index];
    for (size_t i = 0; i < list.items.size() && out.size() < MAX_SAME_APP; i++)
        if (i != index && list.items[i].entry.id != item.entry.id && same_text(list.items[i].name, item.name) &&
            same_text(list.items[i].author, item.author))
            out.push_back(i);
    klog::debug("homebrew", "{} other entries for the same app as {}", out.size(), std::string(item.entry.id));
    return out;
}

HomebrewTogether together(const std::vector<const HomebrewList*>& lists)
{
    HomebrewTogether                         out;
    std::map<std::string, size_t, std::less<>> by_id;
    for (size_t l = 0; l < lists.size(); l++) {
        out.list.truncated |= lists[l]->truncated;
        out.list.skipped += lists[l]->skipped;
        for (size_t i = 0; i < lists[l]->items.size(); i++) {
            const HomebrewItem& item = lists[l]->items[i];
            const auto [known, fresh] = by_id.try_emplace(std::string(item.entry.id), out.list.items.size());
            if (fresh) {
                out.list.items.push_back(item);
                out.from.push_back({ l, i });
            } else if (const HomebrewItem& kept = out.list.items[known->second];
                       item.entry.build > kept.entry.build || (item.entry.build == kept.entry.build && kept.apart && !item.apart)) {
                out.list.items[known->second] = item;
                out.from[known->second] = { l, i };
            }
        }
    }
    klog::debug("homebrew", "{} list(s) together: {} entries", lists.size(), out.list.items.size());
    return out;
}

std::string fetch_homebrew(lantern::Client& client, const std::string& platform, const std::string& origin,
                           const std::string& arch, const std::string& console, HomebrewList& out)
{
    klog::debug("homebrew", "fetch: list for {}, arch {}", platform, arch);
    lantern::HomebrewQuery query;
    query.platform  = platform;
    query.page_size = PER_PAGE;
    std::string cursor;
    for (int page = 0; page < MAX_PAGES; page++) {
        query.cursor = cursor;
        const auto r = client.homebrew(query);
        if (!r) {
            const std::string why = why_of(r.error());
            if (library::in_maintenance(why)) klog::info("homebrew", "fetch: the server is in maintenance");
            else klog::warn("homebrew", "fetch: page {} failed: {}", page, why);
            return why;
        }
        if (!*r) {
            klog::warn("homebrew", "fetch: the server lists its homebrew in a newer version");
            return "the server lists its homebrew in a newer version than this one reads";
        }
        add_homebrew(out, (*r)->items, origin, arch, console);
        klog::verbose("homebrew", "fetch: page {} -> {} entries", page, (*r)->items.size());
        cursor.assign((*r)->next);
        if (cursor.empty() || out.truncated) {
            klog::debug("homebrew", "fetch: {} entries after {} pages, {} skipped", out.items.size(), page + 1, out.skipped);
            return {};
        }
    }
    out.truncated = true;
    klog::warn("homebrew", "fetch: stopped at {} pages", MAX_PAGES);
    return {};
}

}   // namespace lantern_app
