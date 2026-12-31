// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "activity/game_info_screens.hpp"

#include <algorithm>
#include <ctime>
#include <format>
#include <functional>
#include <utility>
#include <vector>

#include "action/changes_flow.hpp"
#include "action/info_prefs.hpp"
#include "action/nlib_flow.hpp"
#include "action/not_interested.hpp"
#include "action/popular_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/settings_facts.hpp"
#include "action/titledb_flow.hpp"
#include "activity/live_settings.hpp"
#include "titledb/manifest.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "view/download_progress.hpp"

using namespace aurore::literals;
using settings_lines::Line;
using settings_lines::Lines;
using settings_rules::Setting;

namespace game_info_screens
{

namespace
{
using After = std::function<void()>;

// A source as the list names it: CyberFoil-DB, else its host and path.
std::string source_name(const std::string& url)
{
    if (url == config::CYBERFOIL_TITLE_SOURCE) return "pulka/titledb/cyberfoil"_i18n;
    if (url == config::NXMETA_TITLE_SOURCE) return "pulka/titledb/nxmeta"_i18n;
    if (url == config::GHOSTLAND_TITLE_SOURCE) return "pulka/titledb/ghostland"_i18n;
    std::string s = url.substr(url.find("://") + 3);
    const size_t last = s.rfind('/');
    if (last != std::string::npos && last > 0) s = s.substr(0, last);
    return s;
}

// "63,880 titles · 20261013" for the sources open, in the config's order.
std::string state_line(const titledb::State& st)
{
    // A title list has no version of its own, and no SHA-256 to check.
    if (st.list) return aurore::getStr("pulka/titledb/source_line_list", source_name(st.url), st.count);
    std::string line = aurore::getStr("pulka/titledb/source_line", source_name(st.url), st.version, st.count);
    // A version that is a date, long past: the source has stopped (blawar/titledb's last commit is of 2026-10-16).
    const int age = titledb::version_age_days(st.version, (int64_t)std::time(nullptr));
    if (age > titledb::STALE_DAYS) line += " · " + aurore::getStr("pulka/titledb/source_stale", age);
    return line;
}

size_t titles_known()
{
    size_t n = 0;
    for (const titledb::State& st : titledb_flow::status().sources) n = std::max(n, st.count);
    return n;
}

// `next` as the sources, in their order: the database is read again, then the lines.
void set_sources(std::vector<std::string> next, const After& after)
{
    klog::info("prefs", "title sources: {} -> {} address(es)", config::get().title_sources.size(), next.size());
    config::get().title_sources = std::move(next);
    ui::save_config();
    titledb_flow::sources_changed();
    after();
}

// "12,345 titles", or what goes on.
std::string database_text()
{
    const titledb_flow::Status& st = titledb_flow::status();
    if (st.running) return st.total ? aurore::getStr("pulka/titledb/fetching", (int)(100 * st.done / st.total)) : "pulka/titledb/checking"_i18n;
    if (!st.open) return "pulka/titledb/reading"_i18n;
    if (st.sources.empty()) return "pulka/titledb/none"_i18n;
    return aurore::getStr("pulka/titledb/count", titles_known());
}

std::string sources_text()
{
    const auto& sources = config::get().title_sources;
    return sources.empty()       ? "pulka/titledb/no_sources"_i18n
           : sources.size() == 1 ? source_name(sources.front())
                                 : aurore::getStr("pulka/titledb/sources_count", sources.size());
}

// The day Atlas' newest popular.json was made, how far the fetch going on is, or that the last one failed.
std::string atlas_text()
{
    if (popular_flow::fetching()) {
        const popular_flow::Progress at = popular_flow::progress();
        if (at.percent >= 0) return aurore::getStr("pulka/titledb/atlas_updating_percent", at.percent);
        // No size to measure against: what has come in, once it is a tenth of a megabyte.
        if (at.bytes >= 1024 * 1024 / 10)
            return aurore::getStr("pulka/titledb/atlas_updating_mb", DownloadProgress::mb_text(at.bytes));
        return "pulka/titledb/atlas_updating"_i18n;
    }
    if (!popular_flow::failed().empty()) return "pulka/titledb/atlas_failed"_i18n;
    const std::string day = popular_flow::status().front().second;
    return day.empty() ? "pulka/titledb/atlas_unread"_i18n : day;
}

std::string put_away_text()
{
    const size_t n = not_interested::games().size();
    return !n ? "pulka/not_interested/none"_i18n : n == 1 ? "pulka/installed/count_one"_i18n : aurore::getStr("pulka/installed/count", n);
}

// A source: up, down, or removed.
void source_sheet(size_t index, const After& after)
{
    const auto& sources = config::get().title_sources;
    if (index >= sources.size()) return;
    const std::string url = sources[index];
    // One place up (-1) or down (1), wherever it stands by then.
    const auto move = [url, after](int by) {
        if (ui::refuse_read_only()) return;
        auto       urls = config::get().title_sources;
        const auto at   = std::ranges::find(urls, url) - urls.begin();
        if (at == (std::ptrdiff_t)urls.size() || at + by < 0 || at + by >= (std::ptrdiff_t)urls.size()) return;
        std::swap(urls[(size_t)at], urls[(size_t)(at + by)]);
        set_sources(std::move(urls), after);
    };
    std::vector<ui::Choice> lines;
    if (index > 0) lines.emplace_back("pulka/titledb/up"_i18n, [move]() { move(-1); }, "caret-up");
    if (index + 1 < sources.size()) lines.emplace_back("pulka/titledb/down"_i18n, [move]() { move(1); }, "caret-down");
    // Asked first: its packs go from the SD card.
    lines.emplace_back("pulka/titledb/remove"_i18n, [url, after]() {
        if (ui::refuse_read_only()) return;
        ui::confirm_danger(aurore::getStr("pulka/titledb/remove_body", source_name(url)), "pulka/titledb/remove"_i18n, [url, after]() {
            auto urls = config::get().title_sources;
            std::erase(urls, url);
            set_sources(std::move(urls), after);
        });
    }, "trash", "", "", ui::Choice::Tone::DANGER);
    std::string text = url;
    for (const titledb::State& s : titledb_flow::status().sources)
        if (s.url == url) text += "\n" + state_line(s);
    safe_sheet::open(source_name(url), lines, text);
}

void add_source(const std::string& url, const After& after)
{
    auto urls = config::get().title_sources;
    if (!url.starts_with("https://") || url.size() <= 8) return ui::refuse("pulka/titledb/not_https"_i18n);
    if (std::ranges::contains(urls, url)) return ui::refuse("pulka/titledb/duplicate"_i18n);
    if (urls.size() >= config::MAX_TITLE_SOURCES) return;
    urls.push_back(url);
    set_sources(std::move(urls), after);
    ui::notify("pulka/titledb/added"_i18n, ui::Toast::Done);
}

void sources_sheet(const After& after)
{
    const auto&             sources = config::get().title_sources;
    std::vector<ui::Choice> lines;
    for (size_t i = 0; i < sources.size(); i++)
        lines.emplace_back(source_name(sources[i]), [i, after]() { source_sheet(i, after); }, "server", std::format("{}", i + 1));
    if (sources.size() < config::MAX_TITLE_SOURCES) {
        lines.emplace_back("pulka/titledb/add"_i18n, [after]() {
            if (ui::refuse_read_only()) return;
            ui::prompt_text("pulka/titledb/add_header"_i18n, "https://", 512, [after](const std::string& url) { add_source(url, after); });
        }, "plus");
        // A default source removed: offered back.
        for (const char* d : config::DEFAULT_TITLE_SOURCES)
            if (!std::ranges::contains(sources, d))
                lines.emplace_back(aurore::getStr("pulka/titledb/restore", source_name(d)), [d, after]() {
                    if (ui::refuse_read_only()) return;
                    auto urls = config::get().title_sources;
                    if (std::ranges::contains(urls, d) || urls.size() >= config::MAX_TITLE_SOURCES) return;
                    urls.emplace_back(d);
                    set_sources(std::move(urls), after);
                }, "restore");
    }
    safe_sheet::open("pulka/titledb/sources"_i18n, lines, "pulka/titledb/sources_info"_i18n);
}

void database_sheet(const After& after)
{
    const titledb_flow::Status& st = titledb_flow::status();
    std::vector<ui::Choice>     lines;
    if (st.running)
        lines.emplace_back("pulka/titledb/stop"_i18n, []() { titledb_flow::stop(); }, "stop");
    else if (!config::get().title_sources.empty())
        lines.emplace_back(st.sources.empty() ? "pulka/titledb/download"_i18n : "pulka/titledb/update"_i18n, []() {
            if (ui::refuse_read_only()) return;
            titledb_flow::update();
        }, "download");
    lines.emplace_back("pulka/titledb/sources"_i18n, [after]() { sources_sheet(after); }, "list");
    std::string text = "pulka/titledb/info"_i18n;
    for (const titledb::State& s : st.sources) text += "\n" + state_line(s);
    if (!st.error.empty()) text += "\n" + aurore::getStr("pulka/titledb/failed", st.error);
    safe_sheet::open("pulka/titledb/row"_i18n, lines, text);
}

// The day of Atlas' files, each one's, with a new read.
void atlas_sheet(const After& after)
{
    std::string about = "pulka/titledb/atlas_about"_i18n + "\n";
    for (const auto& [file, day] : popular_flow::status()) {
        about += "\n" + file + ": " + (day.empty() ? "pulka/titledb/atlas_unread"_i18n : day);
        if (std::ranges::contains(popular_flow::failed(), file)) about += " · " + "pulka/titledb/atlas_file_failed"_i18n;
    }
    std::vector<ui::Choice> lines;
    if (config::get().popular_online && !popular_flow::fetching())
        lines.emplace_back("pulka/titledb/atlas_refresh"_i18n, [after]() {
            popular_flow::refresh();
            after();
        }, "refresh");
    safe_sheet::open("pulka/titledb/atlas_status"_i18n, lines, about);
}

// Home's suggestions put away (X on one): all of them suggested again.
void put_away_sheet(const After& after)
{
    std::vector<ui::Choice> lines;
    if (!not_interested::games().empty())
        lines.emplace_back("pulka/not_interested/clear"_i18n, [after]() {
            not_interested::clear();
            after();
        }, "refresh");
    safe_sheet::open("pulka/not_interested/row"_i18n, lines, "pulka/not_interested/about"_i18n);
}

Line toggle(const char* id, const char* icon, const std::string& title, const char* help, bool config::Config::*field, std::function<void(bool)> then = nullptr)
{
    Line line = settings_lines::toggle(id, icon, title, [field]() { return config::get().*field; }, [id, field, then = std::move(then)](bool on) {
        klog::info("prefs", "{}: {} -> {}", id, config::get().*field, on);
        config::get().*field = on;
        ui::save_config();
        if (then) then(on);
    });
    line.help = help;
    return line;
}

std::string source_word(info_order::Source s)
{
    switch (s) {
        case info_order::Source::Console: return "pulka/titledb/source_console"_i18n;
        case info_order::Source::Server: return "pulka/titledb/source_server"_i18n;
        case info_order::Source::Atlas: return "Atlas";
        default: return "Nlib API";
    }
}

// What the source gives, for its sheet.
std::string source_about(info_order::Source s)
{
    switch (s) {
        case info_order::Source::Console: return "pulka/titledb/about_console"_i18n;
        case info_order::Source::Server: return "pulka/titledb/about_server"_i18n;
        case info_order::Source::Atlas: return "pulka/titledb/about_atlas"_i18n;
        default: return "pulka/titledb/about_nlib"_i18n;
    }
}

// Whether a source is shown, kept where its setting lives.
bool& source_shown(info_order::Source s)
{
    config::Config& c = config::get();
    switch (s) {
        case info_order::Source::Console: return c.info_console;
        case info_order::Source::Server: return c.info_server;
        case info_order::Source::Atlas: return c.info_atlas;
        default: return c.nlib_api;
    }
}

// The sources changed: kept, and the screens that show games told.
void sources_changed(const After& after)
{
    ui::save_config();
    nlib_flow::changed();
    after();
}

// The source in place `at`: what it gives, up or down, on or off.
void info_source_sheet(size_t at, const After& after)
{
    const info_order::Source source = info_order::listed(info_prefs::now())[at];
    const auto               move = [source, after](int by) {
        if (ui::refuse_read_only()) return;
        std::string next = info_order::moved(info_prefs::now(), source, by);
        klog::info("prefs", "information sources: {} moved by {}, order \"{}\"", info_order::word(source), by, next);
        config::get().info_order = std::move(next);
        sources_changed(after);
    };
    std::vector<ui::Choice> lines;
    const bool              on = source_shown(source);
    lines.emplace_back(on ? "pulka/titledb/turn_off"_i18n : "pulka/titledb/turn_on"_i18n, [source, after]() {
        if (ui::refuse_read_only()) return;
        bool& shown = source_shown(source);
        klog::info("prefs", "information source {}: {} -> {}", info_order::word(source), shown, !shown);
        shown = !shown;
        sources_changed(after);
    }, on ? "stop" : "check");
    if (at > 0) lines.emplace_back("pulka/titledb/up"_i18n, [move]() { move(-1); }, "caret-up");
    if (at + 1 < info_order::listed(info_prefs::now()).size()) lines.emplace_back("pulka/titledb/down"_i18n, [move]() { move(1); }, "caret-down");
    std::string about = source_about(source);
    // What a public service is told of this console.
    if (source == info_order::Source::Nlib) about += "\n" + "pulka/help/nlib_api/limits"_i18n;
    safe_sheet::open(source_word(source), lines, about);
}

std::string order_text()
{
    return config::get().info_order.empty() ? "pulka/titledb/order_auto"_i18n : "pulka/titledb/order_own"_i18n;
}

// What "automatic" means, and the way back to it.
void order_sheet(const After& after)
{
    std::vector<ui::Choice> lines;
    if (!config::get().info_order.empty())
        lines.emplace_back("pulka/titledb/order_reset"_i18n, [after]() {
            if (ui::refuse_read_only()) return;
            klog::info("prefs", "information sources: back to the automatic order");
            config::get().info_order.clear();
            sources_changed(after);
        }, "restore");
    safe_sheet::open("pulka/titledb/info_order"_i18n, lines, "pulka/titledb/order_about"_i18n);
}

Lines source_lines()
{
    Line order = settings_lines::value("pf_info_order", "list", "pulka/titledb/info_order"_i18n, order_text, [](After after) { order_sheet(after); });
    order.help = "pulka/help/info_sources";
    Lines out{ order };
    for (size_t at = 0; at < 4; at++) {
        const auto source = [at]() { return info_order::listed(info_prefs::now())[at]; };
        Line line = settings_lines::value(std::format("pf_info_source_{}", at + 1), "list", source_word(source()),
                                          [source]() { return source_shown(source()) ? "pulka/titledb/source_on"_i18n : "pulka/titledb/source_off"_i18n; },
                                          [at](After after) { info_source_sheet(at, after); });
        line.named = [at, source]() { return std::format("{}. {}", at + 1, source_word(source())); };
        line.title = line.named();
        out.push_back(std::move(line));
    }
    // Atlas' files: whether they are fetched, its wide pictures, what was read.
    const Line atlas = toggle("pf_popular_online", "bolt", "pulka/titledb/popular_online"_i18n, "pulka/help/atlas", &config::Config::popular_online, [](bool on) {
        if (on) popular_flow::refresh();
        changes_flow::start();
    });
    // A game's wide picture from IGDB, asked of wsrv.nl: it is Atlas that says which.
    Line pictures = toggle("pf_atlas_pictures", "contrast", "pulka/titledb/atlas_pictures"_i18n, "pulka/help/atlas_pictures", &config::Config::atlas_pictures);
    pictures.applies = settings_facts::applies(Setting::AtlasPictures, settings_facts::games);
    Line data = settings_lines::value("pf_atlas_data", "calendar", "pulka/titledb/atlas_status"_i18n, atlas_text, [](After after) { atlas_sheet(after); });
    data.applies = settings_facts::applies(Setting::AtlasData, settings_facts::games);
    out.push_back(atlas);
    out.push_back(pictures);
    out.push_back(data);
    return out;
}

// The sources as one line says them: the first two shown, in their order.
std::string sources_summary()
{
    std::vector<std::string> names;
    for (const info_order::Source s : info_order::listed(info_prefs::now()))
        if (source_shown(s) && names.size() < 2) names.push_back(source_word(s));
    return config::get().info_order.empty() ? "pulka/titledb/order_auto"_i18n : settings_lines::summary(names);
}

Lines lines()
{
    Line database = settings_lines::value("pf_titledb", "shelf", "pulka/titledb/row"_i18n, database_text, [](After after) { database_sheet(after); });
    database.applies = settings_facts::applies(Setting::TitleDatabase, settings_facts::games);
    const Line sources = settings_lines::value("pf_title_sources", "list", "pulka/titledb/sources"_i18n, sources_text, [](After after) { sources_sheet(after); });
    const Line info = settings_lines::opens("pf_info_sources", "globe", "pulka/titledb/info_sources"_i18n, sources_summary, []() {
        LiveSettings::open({ .id = "cn_info_sources", .title = "pulka/titledb/info_sources"_i18n, .lines = source_lines() },
                           [](std::function<void()> refresh) {
                               const int atlas = popular_flow::listen(refresh), fetch = popular_flow::listen_status(refresh);
                               return [atlas, fetch]() {
                                   popular_flow::unlisten(atlas);
                                   popular_flow::unlisten_status(fetch);
                               };
                           });
    });
    return { database, sources, info,
             settings_lines::value("pf_not_interested", "eye", "pulka/not_interested/row"_i18n, put_away_text, [](After after) { put_away_sheet(after); }) };
}
}   // namespace

Line line()
{
    return settings_lines::opens("cn_games", "shelf", "pulka/connections/games"_i18n, database_text, []() {
        LiveSettings::open({ .id = "cn_games", .title = "pulka/connections/games"_i18n, .lines = lines() }, [](std::function<void()> refresh) {
            const int titles = titledb_flow::listen(refresh), atlas = popular_flow::listen(refresh);
            return [titles, atlas]() {
                titledb_flow::unlisten(titles);
                popular_flow::unlisten(atlas);
            };
        });
    });
}

}   // namespace game_info_screens
