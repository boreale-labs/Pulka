// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/catalog_map.hpp"

#include <algorithm>

#include <lantern/variants.hpp>
#include <map>
#include <set>

#include <lantern/system.hpp>
#include <lantern/telemetry.hpp>

#include "util/klog.hpp"

namespace lantern_app
{
namespace
{
bool hex16(const std::string& s, uint64_t* out)
{
    if (s.size() != 16) return false;
    uint64_t v = 0;
    for (const char c : s) {
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return false;
        v = v << 4 | (uint64_t)d;
    }
    *out = v;
    return true;
}

library::Kind kind_of(const std::string& type, uint64_t title_id)
{
    if (type == "base") return library::Kind::Base;
    if (type == "update") return library::Kind::Update;
    if (type == "dlc") return library::Kind::Dlc;
    return library::kind_of(title_id);
}

// What makes two apps the same package for a client: the game, its version and its type.
std::string twin_key(const lantern::App& app)
{
    return std::string(app.app_id) + "|" + std::to_string(app.version_code) + "|" + std::string(app.type);
}
}   // namespace

void add_apps(library::Catalog& catalog, AppIndex& index, std::span<const lantern::App> apps, const std::string& origin)
{
    const size_t before = catalog.items.size(), skipped_before = (size_t)catalog.skipped;
    // A game offered as an installable package and as a `nup`: the installable one wins
    // (SPEC.md Annex B.15, the fewest `requires`), the `nup` is not listed beside it.
    std::set<std::string> installable;
    // Where nothing installs, only one a launcher may be given counts (L-A.1-7).
    for (const lantern::App& app : apps)
        if (app.format != "nup" && (library::console_installs() || lantern::launcher_placeable(app, false)))
            installable.insert(twin_key(app));
    std::vector<std::pair<std::string, std::string>> twins;   // the nups left out: their id and the package's key
    std::map<std::string, size_t>                    kept;    // the installable packages' items, by key
    for (const lantern::App& app : apps) {
        if (app.format == "nup" && installable.contains(twin_key(app))) {
            twins.emplace_back(std::string(app.id), twin_key(app));
            klog::verbose("library", "a nup left out: the same game is offered as an installable package");
            continue;
        }
        if (catalog.items.size() >= library::MAX_ITEMS) {
            catalog.truncated = true;
            klog::warn("library", "catalogue truncated at {} items", library::MAX_ITEMS);
            return;
        }
        library::Item item;
        const std::string url = library::resolve(origin, std::string(app.file));
        if (url.empty() || !hex16(std::string(app.app_id), &item.title_id)) {
            catalog.skipped++;
            continue;
        }
        item.url         = url;
        item.name        = library::display_text(std::string(app.name), 128);
        item.size        = app.size;
        item.version     = app.version_code > UINT32_MAX ? UINT32_MAX : (uint32_t)app.version_code;
        item.has_version = true;
        item.sha256      = std::string(lantern::to_hex(app.sha256).data(), 64);
        item.kind        = kind_of(std::string(app.type), item.title_id);
        item.format      = std::string(app.format);
        item.for_launcher = lantern::launcher_placeable(app, false);
        item.version_name    = library::display_text(std::string(app.version_name), 32);
        item.installed_size  = app.installed_size.value_or(0);
        if (app.chunks) {
            library::ChunkList chunks{ library::resolve(origin, std::string(app.chunks->url)), app.chunks->size,
                                       std::string(lantern::to_hex(app.chunks->sha256).data(), 64) };
            if (chunks.usable()) item.chunks = std::move(chunks);
        }
        if (app.min_system) {
            item.min_system       = library::display_text(std::string(app.min_system->version), 32);
            item.min_system_exact = app.min_system->exact;
        }
        index[std::string(app.id)] = catalog.items.size();
        if (app.format != "nup" && installable.contains(twin_key(app))) kept.try_emplace(twin_key(app), catalog.items.size());
        catalog.items.push_back(std::move(item));
    }
    // A section that names the nup means the same game.
    for (const auto& [id, key] : twins)
        if (const auto it = kept.find(key); it != kept.end()) index[id] = it->second;
    klog::debug("library", "apps mapped: {} of {} kept, {} skipped (bad id or url), {} nup(s) left out for an installable twin",
                catalog.items.size() - before, apps.size(), (size_t)catalog.skipped - skipped_before, twins.size());
}

void add_sections(library::Catalog& catalog, const AppIndex& index, std::span<const lantern::Section> sections)
{
    size_t unknown = 0;
    for (const lantern::Section& s : sections) {
        library::Section out;
        out.id    = library::display_text(std::string(s.id), 64);
        out.title = library::display_text(std::string(s.title), 128);
        for (const auto& id : s.apps) {
            const auto it = index.find(std::string(id));
            if (it == index.end()) {
                unknown++;
                continue;
            }
            out.items.push_back(it->second);
        }
        // One of a later version is a shelf like another, with its title (L-6.5-2).
        if (const auto ranking = lantern::ranking_of(s)) {
            out.kind       = std::string(lantern::ranking_word(*ranking));
            out.calculated = library::display_text(std::string(s.calculated), 10);
        }
        klog::verbose("library", "section \"{}\": {} apps, ranking \"{}\"", out.id, out.items.size(), out.kind);
        catalog.sections.push_back(std::move(out));
    }
    klog::debug("library", "sections mapped: {} sections, {} app references unknown", sections.size(), unknown);
}

library::Sheet sheet_of(const lantern::Title& t, const std::string& origin)
{
    library::Sheet sheet;
    const auto address = [&origin](const lantern::String& url) {
        return url.empty() ? std::string() : library::resolve(origin, std::string(url));
    };
    if (t.banner) sheet.banner_url = address(t.banner->url);
    sheet.summary     = library::display_text(std::string(t.summary), 2000);
    sheet.description = library::display_lines(std::string(t.description), 4000);
    for (const lantern::Image& image : t.screenshots) {
        if (sheet.screenshots.size() >= library::MAX_SHOTS) break;
        if (std::string url = address(image.url); !url.empty()) sheet.screenshots.push_back(std::move(url));
    }
    for (const lantern::TitleScore& s : t.scores) {
        if (sheet.scores.size() >= library::MAX_SCORES) break;
        // Who rates is "critics" or "players": another word is a later version's, left out.
        if (s.source.empty() || s.score > 100 || (s.by != "critics" && s.by != "players")) {
            klog::debug("library", "a score left out: unknown rater or out of range");
            continue;
        }
        sheet.scores.push_back({ library::display_text(std::string(s.source), 32), s.by == "players", (int)s.score,
                                 s.count.value_or(0) });
    }
    if (t.popularity && t.popularity->score && t.popularity->score <= 100) {
        const int64_t trend = std::clamp<int64_t>(t.popularity->trend.value_or(0), -1000, 100000);
        sheet.popularity = library::Popularity{ (int)t.popularity->score, (int)trend };
    }
    for (const lantern::String& other : t.similar) {
        uint64_t id = 0;
        if (sheet.similar.size() < library::MAX_SIMILAR && hex16(std::string(other), &id)) sheet.similar.push_back(library::base_of(id));
    }
    for (const lantern::TitleAlsoOn& s : t.also_on) {
        if (sheet.also_on.size() >= library::MAX_STORES) break;
        const std::string name = library::display_text(std::string(s.name.empty() ? s.store : s.name), 48);
        if (!name.empty()) sheet.also_on.push_back({ name, address(s.url) });
    }
    for (const lantern::TitleCredit& c : t.credits) {
        if (sheet.credits.size() >= library::MAX_CREDITS) break;
        if (c.about.empty() || c.source.empty()) continue;
        sheet.credits.push_back({ library::display_text(std::string(c.about), 32), library::display_text(std::string(c.source), 48),
                                  address(c.url), library::display_text(std::string(c.license), 32) });
    }
    return sheet;
}

void add_titles(library::Catalog& catalog, std::vector<ServerTitle>& out, std::span<const lantern::Title> titles,
                const std::string& origin)
{
    size_t bad = 0;
    for (const lantern::Title& t : titles) {
        uint64_t id = 0;
        if (!hex16(std::string(t.title_id), &id)) {
            bad++;
            continue;
        }
        ServerTitle s;
        s.base = library::base_of(id);
        library::Facts& f = s.facts;
        f.name         = library::display_text(std::string(t.name), 128);
        f.publisher    = library::display_text(std::string(t.publisher), 128);
        f.developer    = library::display_text(std::string(t.developer), 128);
        f.release_date = library::date_of(std::string(t.release));
        for (const auto& g : t.genres)
            if (f.categories.size() < 8) f.categories.push_back(library::display_text(std::string(g), 64));
        for (const auto& l : t.languages)
            if (f.languages.size() < 32) f.languages.push_back(library::display_text(std::string(l), 16));
        if (t.players && t.players->max) f.players = *t.players->max > 99 ? 99 : (int)*t.players->max;
        std::string icon;
        if (t.icon) icon = library::resolve(origin, std::string(t.icon->url));
        if (!icon.empty())
            for (library::Item& item : catalog.items)
                if (library::base_of(item.title_id) == s.base) item.icon_url = icon;
        // What its page shows of it, kept once per game.
        library::Sheet& sheet = catalog.sheets[s.base];
        sheet = sheet_of(t, origin);
        // Its age ratings ("ESRB E10+"), as the descriptors the details show.
        for (const lantern::Rating& r : t.ratings)
            if (f.rating.size() < 8 && !r.rating.empty())
                f.rating.push_back(library::display_text(std::string(r.system) + (r.system.empty() ? "" : " ") + std::string(r.rating), 48));
        klog::verbose("library", "sheet {:016X}: icon={} banner={} summary={}B description={}B shots={} scores={} similar={} stores={} credits={} ratings={}",
                      id, !icon.empty(), !sheet.banner_url.empty(), sheet.summary.size(), sheet.description.size(),
                      sheet.screenshots.size(), sheet.scores.size(), sheet.similar.size(), sheet.also_on.size(),
                      sheet.credits.size(), f.rating.size());
        out.push_back(std::move(s));
    }
    klog::debug("library", "sheets mapped: {} of {}, {} with a bad id", titles.size() - bad, titles.size(), bad);
}

SystemFit system_fit(const library::Item& item, std::string_view device)
{
    if (item.min_system.empty()) return SystemFit::Ok;
    lantern::AppMinSystem want;
    want.version = item.min_system;
    want.exact   = item.min_system_exact;
    switch (lantern::check_min_system(want, device).decision) {
        case lantern::SystemDecision::ok: return SystemFit::Ok;
        case lantern::SystemDecision::warn: return SystemFit::Warn;
        case lantern::SystemDecision::refusable: return SystemFit::Refuse;
    }
    return SystemFit::Ok;
}

library::TitleRequest title_request(const lantern::TitleRequest& request)
{
    library::TitleRequest out;
    out.id = std::string(request.id);
    hex16(std::string(request.title_id), &out.title_id);
    out.title_name = library::display_text(std::string(request.name), 128);
    out.status     = library::display_text(std::string(request.status), 32);
    out.reason     = library::display_lines(std::string(request.reason), library::MAX_REASON);
    out.created    = library::posix_time(std::string(request.created));
    return out;
}

}   // namespace lantern_app
