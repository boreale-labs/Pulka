// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "util/config.hpp"
#include "action/notice_logic.hpp"
#include "util/klog.hpp"

#include <aurore/extern/nlohmann/json.hpp>
#include <algorithm>
#include <initializer_list>

#include <functional>

#include "util/appearance.hpp"
#include "util/date.hpp"
#include "util/json_util.hpp"
#include "util/look_extra.hpp"
#include "util/paths.hpp"

namespace config
{

static Config s_config;
static Loaded s_loaded = Loaded::Missing;
// The file as last read: its keys this build does not know are written back.
static nlohmann::json s_file = nlohmann::json::object();

// What a new install wears until the choice of a look is made (boreale-kit's
// activity/look_activity); settings that hold none keep the look they had.
constexpr const char* FIRST_LOOK = appearance::HORIZON;

Config& get() { return s_config; }
Loaded loaded() { return s_loaded; }

namespace
{
// One field at a time: a field of the wrong type keeps its default, the
// others are still read (a hand-edited or older file loses one setting, not
// all of them). Each reader returns false when the field is
// there but refused, so related fields can be dropped together.
bool read_string(const nlohmann::json& j, const char* key, std::string& out)
{
    auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_string()) return false;
    out = it->get<std::string>();
    return true;
}

// An array's strings (its other values left out); `out` kept when the key
// is missing or not an array.
bool read_strings(const nlohmann::json& j, const char* key, std::vector<std::string>& out)
{
    const nlohmann::json* a = json_util::array_at(j, key);
    if (!a) return j.find(key) == j.end();
    out.clear();
    for (const nlohmann::json& v : *a)
        if (v.is_string()) out.push_back(v.get<std::string>());
    return true;
}

// Exactly a JSON boolean / integer: no 1 for true, no 90.5 for 90.
bool read_bool(const nlohmann::json& j, const char* key, bool& out)
{
    auto it = j.find(key);
    if (it == j.end()) return true;
    if (!it->is_boolean()) return false;
    out = it->get<bool>();
    return true;
}

// A JSON integer read as 64-bit (an unsigned one above INT64_MAX would wrap
// to a negative) and kept only within +-1000000, so no value is narrowed.
bool small_int(const nlohmann::json& v, int& out)
{
    if (!v.is_number_integer()) return false;
    if (v.is_number_unsigned() && v.get<unsigned long long>() > 1000000ULL) return false;
    const long long n = v.get<long long>();
    if (n < -1000000 || n > 1000000) return false;
    out = (int)n;
    return true;
}

bool read_int(const nlohmann::json& j, const char* key, int& out)
{
    auto it = j.find(key);
    if (it == j.end()) return true;
    return small_int(*it, out);
}

void one_of(std::string& value, std::initializer_list<const char*> allowed, const char* fallback)
{
    for (const char* a : allowed)
        if (value == a) return;
    value = fallback;
}

// "YYYY-MM-DD", digits where they belong.
bool is_date(const std::string& s) { return date::parse_shape(s); }

}   // namespace

void sanitize(Config& c)
{
    bool language_ok = false;
    for (const char* l : LANGUAGES) language_ok |= c.look.language == l;
    if (!language_ok) c.look.language = "system";
    one_of(c.look.theme, { "system", "light", "dark" }, "dark");
    one_of(c.look.text_size, { "auto", "normal", "large", "largest" }, "auto");
    one_of(c.look.effects, { "auto", "full", "reduced" }, "auto");
    one_of(c.look.density, { "auto", "comfortable", "compact", "dense" }, "auto");
    one_of(c.look.rail, { "auto", "open", "icons" }, "auto");
    one_of(c.crypto, { "auto", "software", "hardware" }, "auto");
    one_of(c.update_via, { "", "inplace", "auto", "sphaira", "appstore", "manual" }, "");
    one_of(c.dev_builds_order, { "newest", "number" }, "newest");
    if (c.export_format < 0 || c.export_format > 3) c.export_format = 0;
    notice_logic::tidy(c.notices_read, c.notices_acked);
    // Any chart's id is kept: one this console cannot show now leaves its place to another one (action/charts_flow).
    if (c.home_chart.size() > MAX_HOME_CHART) c.home_chart.clear();
    one_of(c.library_view, { "grid", "list" }, "grid");
    one_of(c.library_order, { "name", "publisher", "newest", "to_get_first", "most_played", "recently_played", "best_known", "best_reviewed", "best_rated", "largest" }, "most_played");
    one_of(c.home_kinds, { "games", "homebrews", "both" }, "games");
    if (c.catalogue_servers.empty() || c.catalogue_servers.size() > MAX_SERVER_ID) c.catalogue_servers = "all";
    one_of(c.nup_split, { "auto", "always", "never" }, "auto");
    one_of(c.parts_for, { "auto", "nx2-flow", "n-launcher" }, "auto");
    if (c.ntp_server.size() > MAX_HOST) c.ntp_server.clear();
    {
        std::vector<std::string> servers;
        for (const auto& s : c.custom_servers)
            if (!s.empty() && s.size() <= MAX_HOST && servers.size() < MAX_CUSTOM_SERVERS) servers.push_back(s);
        c.custom_servers = servers;
    }
    bool tab_ok = false;
    for (const char* t : START_TABS) tab_ok |= c.start_tab == t;
    if (!tab_ok) c.start_tab = "home";
    // Only tabs that can be hidden, once each, in the sidebar's order.
    {
        std::vector<std::string> hidden;
        for (const char* t : HIDEABLE_TABS)
            if (std::find(c.hidden_tabs.begin(), c.hidden_tabs.end(), t) != c.hidden_tabs.end()) hidden.push_back(t);
        c.hidden_tabs = hidden;
    }
    bool keep_ok = false;
    for (int k : LOGS_KEEP) keep_ok |= c.logs_keep == k;
    if (!keep_ok) c.logs_keep = 20;
    keep_ok = false;
    for (int k : LOGS_KEEP_DAYS) keep_ok |= c.logs_keep_days == k;
    if (!keep_ok) c.logs_keep_days = 0;
    keep_ok = false;
    for (int k : LOGS_KEEP_MB) keep_ok |= c.logs_keep_mb == k;
    if (!keep_ok) c.logs_keep_mb = 0;
    one_of(c.log_level, { "error", "warn", "info", "debug", "verbose" }, "info");
    keep_ok = false;
    for (int k : LOG_MAX_KB) keep_ok |= c.log_max_kb == k;
    if (!keep_ok) c.log_max_kb = 512;
    keep_ok = false;
    for (int k : LOG_KEEP_FILES) keep_ok |= c.log_keep_files == k;
    if (!keep_ok) c.log_keep_files = 3;
    if (c.connections < 1 || c.connections > 8) c.connections = 4;
    if (c.give_games < 0 || c.give_games > 2) c.give_games = 0;
    if (c.prefetch < 0 || c.prefetch > 2) c.prefetch = 0;
    if (c.compress_threads < 1 || c.compress_threads > 4) c.compress_threads = 1;
    if (c.screen_off_minutes < 0 || c.screen_off_minutes > 30) c.screen_off_minutes = 0;
    std::vector<std::string> sources;
    for (const std::string& u : c.title_sources)
        if (u.starts_with("https://") && u.size() <= 512 && sources.size() < MAX_TITLE_SOURCES &&
            !std::ranges::contains(sources, u))
            sources.push_back(u);
    c.title_sources = std::move(sources);
    if (!is_date(c.update_checked)) c.update_checked.clear();
    if (c.update_latest.size() > 32) c.update_latest.clear();
    if (c.update_snooze_version.size() > 32 || !is_date(c.update_snooze_until))
        c.update_snooze_version.clear(), c.update_snooze_until.clear();
    if (!is_date(c.support_reminded)) c.support_reminded.clear();
    if (c.seen_version.size() > 32) c.seen_version.clear();
    if (c.crash_seen.size() > 64) c.crash_seen.clear();
}

// The file as JSON, or null when it is not a JSON object.
static nlohmann::json parse_object(const std::string& text)
{
    nlohmann::json j(nullptr);
    json_util::parse_with(text, [&j](nlohmann::json parsed) {
        if (parsed.is_object()) j = std::move(parsed);
        return true;
    });
    return j;
}

// There but not readable as settings: defaults, and the file is put aside
// before anything (support_flow, fw_gate save by themselves at start-up)
// writes the defaults over it.
static void damaged()
{
    s_config = Config{};
    s_loaded = paths::put_aside(paths::config_file()) ? Loaded::PutAside : Loaded::Stuck;
    if (s_loaded == Loaded::PutAside) look_extra::first_run(s_config.look, FIRST_LOOK);
    klog::warn("config", "config.json is not readable as settings: defaults used, file {}",
               s_loaded == Loaded::PutAside ? "put aside as .bad" : "left in place and never written (could not be moved)");
}

static void load_shared()
{
    std::string text;
    if (!paths::read_file(paths::config_file(), text)) {
        if (paths::exists_or_pending(paths::config_file())) damaged();   // missing: a first run, silently
        else {
            look_extra::first_run(s_config.look, FIRST_LOOK);
            klog::debug("config", "no config.json: a first run, defaults used");
        }
        return;
    }
    klog::verbose("config", "config.json read, {} byte(s)", text.size());
    const nlohmann::json j = parse_object(text);
    if (j.is_null()) {
        damaged();
        return;
    }
    // A newer build's file: defaults in memory, the file left as it is.
    const auto schema = j.find("schema");
    if (schema != j.end() && schema->is_number_integer() &&
        (schema->is_number_unsigned() ? schema->get<unsigned long long>() > (unsigned)SCHEMA : schema->get<long long>() > SCHEMA)) {
        s_loaded = Loaded::Newer;
        return;
    }
    s_loaded = Loaded::Read;
    s_file = j;

    Config& c = s_config;
    read_string(j, "language", c.look.language);
    read_string(j, "theme", c.look.theme);
    read_string(j, "theme_file", c.look.theme_file);
    read_string(j, "text_size", c.look.text_size);
    read_string(j, "effects", c.look.effects);
    read_string(j, "density", c.look.density);
    read_string(j, "rail", c.look.rail);
    // Migration (2026-12-24): saved once for every Boréale app now (util/developer_mode); written back only
    // until it is handed over. Goes with the first release after 1.0.0.
    read_bool(j, "dev_mode", c.dev_mode);
    read_string(j, "crypto", c.crypto);
    read_bool(j, "frame_stats", c.frame_stats);
    read_bool(j, "cpu_boost", c.cpu_boost);
    read_bool(j, "cadran_glow", c.look.glow);
    read_string(j, "update_via", c.update_via);
    read_bool(j, "update_daily", c.update_daily);
    read_bool(j, "sphaira_entry", c.sphaira_entry);
    read_bool(j, "pack_keep", c.pack_keep);
    read_string(j, "update_checked", c.update_checked);
    read_string(j, "update_latest", c.update_latest);
    read_string(j, "update_snooze_version", c.update_snooze_version);
    read_string(j, "update_snooze_until", c.update_snooze_until);
    read_string(j, "start_tab", c.start_tab);
    if (auto hidden = j.find("hidden_tabs"); hidden != j.end() && hidden->is_array())
        for (const auto& v : *hidden)
            if (v.is_string()) c.hidden_tabs.push_back(v.get<std::string>());   // sanitize() keeps the ones that can be hidden
    read_int(j, "logs_keep", c.logs_keep);
    read_int(j, "logs_keep_days", c.logs_keep_days);
    read_int(j, "logs_keep_mb", c.logs_keep_mb);
    read_string(j, "log_level", c.log_level);
    read_int(j, "log_max_kb", c.log_max_kb);
    read_int(j, "log_keep_files", c.log_keep_files);
    read_bool(j, "intro", c.intro);
    read_bool(j, "redraw_on_demand", c.redraw_on_demand);
    read_string(j, "dev_builds_order", c.dev_builds_order);
    read_int(j, "export_format", c.export_format);
    read_string(j, "ntp_server", c.ntp_server);
    if (auto servers = j.find("custom_servers"); servers != j.end() && servers->is_array())
        for (const auto& v : *servers)
            if (v.is_string()) c.custom_servers.push_back(v.get<std::string>());
    read_string(j, "home_chart", c.home_chart);
    read_string(j, "library_view", c.library_view);
    read_string(j, "library_order", c.library_order);
    read_string(j, "home_kinds", c.home_kinds);
    read_string(j, "catalogue_servers", c.catalogue_servers);
    read_bool(j, "support_reminder", c.support_reminder);
    look_extra::read(j, c.look);   // the kit's own: Seasonal decor, Appearance
    read_bool(j, "notices_others", c.notices_others);
    read_bool(j, "notices_ack_remind", c.notices_ack_remind);
    read_strings(j, "notices_read", c.notices_read);
    read_strings(j, "notices_acked", c.notices_acked);
    read_bool(j, "link_publish", c.link_publish);
    read_bool(j, "look_shared", c.look_shared);
    read_bool(j, "keep_awake_always", c.keep_awake);
    read_bool(j, "controller_led", c.controller_led);
    read_bool(j, "haptics", c.haptics);
    // Migration (2026-12-20): "keep_awake" used to mean "awake while downloads run";
    // downloads now always hold the console awake (kit keep_awake::Guard) and the
    // key is retired for "keep_awake_always". Dropped from the kept keys so it
    // does not stay in the file; remove this line once the release after this one ships.
    s_file.erase("keep_awake");
    read_bool(j, "saves_before_update", c.saves_before_update);
    read_bool(j, "saves_at_start", c.saves_at_start);
    read_bool(j, "show_switch1_homebrew", c.show_switch1_homebrew);
    // Migration (2026-12-31): the "I have a launcher for NUP packages" switch is gone (a `nup` is shown on a Switch 2
    // alone, where a launcher is taken as there). Goes in the release after the one that ships this.
    s_file.erase("sd_launcher");
    // Migration (2026-12-21): the boolean "nup_split" (true: in parts, the default) became the choice
    // "nup_split_mode" ("auto", "always", "never"). An old true is "auto" (it was the default, and auto still
    // splits on FAT32), an old false is "never"; the old key is dropped so it does not stay in the file.
    // Remove this block once the release after this one ships.
    if (auto it = j.find("nup_split"); it != j.end() && it->is_boolean() && j.find("nup_split_mode") == j.end())
        c.nup_split = it->get<bool>() ? "auto" : "never";
    s_file.erase("nup_split");
    read_string(j, "nup_split_mode", c.nup_split);
    read_string(j, "parts_for", c.parts_for);
    read_string(j, "deposit_dir", c.deposit_dir);
    read_bool(j, "compression", c.compression);
    read_bool(j, "share_files", c.share_files);
    read_int(j, "connections", c.connections);
    read_int(j, "prefetch", c.prefetch);
    read_bool(j, "without_server", c.without_server);
    read_int(j, "give_games", c.give_games);
    read_bool(j, "take_nearby", c.take_nearby);
    read_bool(j, "direct_link", c.direct_link);
    read_bool(j, "download_tips", c.download_tips);
    read_int(j, "compress_threads", c.compress_threads);
    read_int(j, "screen_off_minutes", c.screen_off_minutes);
    read_strings(j, "title_sources", c.title_sources);
    read_bool(j, "nlib_api", c.nlib_api);
    read_string(j, "info_order", c.info_order);
    read_bool(j, "info_console", c.info_console);
    read_bool(j, "info_server", c.info_server);
    read_bool(j, "info_atlas", c.info_atlas);
    read_bool(j, "popular_online", c.popular_online);
    read_bool(j, "atlas_pictures", c.atlas_pictures);
    read_string(j, "support_reminded", c.support_reminded);
    read_string(j, "seen_version", c.seen_version);
    read_string(j, "crash_seen", c.crash_seen);
}

void load()
{
    s_config = Config{};
    s_loaded = Loaded::Missing;
    s_file = nlohmann::json::object();
    load_shared();
    sanitize(s_config);
    klog::debug("config", "loaded: state {}, {} key(s) kept from the file that this build does not know", (int)s_loaded,
                s_file.size());
}

bool write(const Snapshot& snap)
{
    const bool ok = paths::atomic_write(paths::config_file(), snap.shared);
    if (ok) klog::debug("config", "config.json written, {} byte(s)", snap.shared.size());
    else klog::warn("config", "config.json not written ({} byte(s)): the SD card refused", snap.shared.size());
    return ok;
}

bool snapshot(Snapshot& snap)
{
    // It would overwrite the unreadable file, or a newer build's.
    if (s_loaded == Loaded::Stuck || s_loaded == Loaded::Newer) {
        klog::debug("config", "nothing saved: the file on the SD card must stay as it is (state {})", (int)s_loaded);
        return false;
    }
    const auto dump = [](const nlohmann::json& j) {
        return j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n";
    };
    nlohmann::json j = s_file;   // the keys this build does not know, kept
    j["schema"]          = SCHEMA;
    j["language"]        = s_config.look.language;
    j["theme"]           = s_config.look.theme;
    j["theme_file"]      = s_config.look.theme_file;
    j["text_size"]       = s_config.look.text_size;
    j["effects"]         = s_config.look.effects;
    j["density"]         = s_config.look.density;
    j["rail"]            = s_config.look.rail;
    if (s_config.dev_mode) j["dev_mode"] = true;
    else j.erase("dev_mode");
    j["crypto"]          = s_config.crypto;
    j["frame_stats"]     = s_config.frame_stats;
    j["cpu_boost"]       = s_config.cpu_boost;
    j["cadran_glow"]     = s_config.look.glow;
    j["update_via"]      = s_config.update_via;
    j["update_daily"]    = s_config.update_daily;
    j["sphaira_entry"]   = s_config.sphaira_entry;
    j["pack_keep"]       = s_config.pack_keep;
    j["update_checked"]  = s_config.update_checked;
    j["update_latest"]   = s_config.update_latest;
    j["update_snooze_version"] = s_config.update_snooze_version;
    j["update_snooze_until"]   = s_config.update_snooze_until;
    j["start_tab"]       = s_config.start_tab;
    j["hidden_tabs"]     = s_config.hidden_tabs;
    j["logs_keep"]       = s_config.logs_keep;
    j["logs_keep_days"]  = s_config.logs_keep_days;
    j["logs_keep_mb"]    = s_config.logs_keep_mb;
    j["log_level"]       = s_config.log_level;
    j["log_max_kb"]      = s_config.log_max_kb;
    j["log_keep_files"]  = s_config.log_keep_files;
    j["intro"]           = s_config.intro;
    j["redraw_on_demand"] = s_config.redraw_on_demand;
    j["dev_builds_order"] = s_config.dev_builds_order;
    j["export_format"]    = s_config.export_format;
    j["ntp_server"]       = s_config.ntp_server;
    j["custom_servers"]   = s_config.custom_servers;
    j["home_chart"] = s_config.home_chart;
    j["library_view"] = s_config.library_view;
    j["library_order"] = s_config.library_order;
    j["home_kinds"] = s_config.home_kinds;
    j["catalogue_servers"] = s_config.catalogue_servers;
    j["support_reminder"] = s_config.support_reminder;
    look_extra::write(j, s_config.look);
    j["notices_others"]   = s_config.notices_others;
    j["notices_ack_remind"] = s_config.notices_ack_remind;
    j["notices_read"]     = s_config.notices_read;
    j["notices_acked"]    = s_config.notices_acked;
    j["link_publish"]     = s_config.link_publish;
    j["look_shared"]      = s_config.look_shared;
    j["keep_awake_always"] = s_config.keep_awake;
    j["controller_led"] = s_config.controller_led;
    j["haptics"] = s_config.haptics;
    j["saves_before_update"] = s_config.saves_before_update;
    j["saves_at_start"] = s_config.saves_at_start;
    j["show_switch1_homebrew"] = s_config.show_switch1_homebrew;
    j["nup_split_mode"] = s_config.nup_split;
    j["parts_for"] = s_config.parts_for;
    j["deposit_dir"] = s_config.deposit_dir;
    j["compression"] = s_config.compression;
    j["share_files"] = s_config.share_files;
    j["connections"] = s_config.connections;
    j["prefetch"] = s_config.prefetch;
    j["without_server"] = s_config.without_server;
    j["give_games"] = s_config.give_games;
    j["take_nearby"] = s_config.take_nearby;
    j["direct_link"] = s_config.direct_link;
    j["download_tips"] = s_config.download_tips;
    j["compress_threads"] = s_config.compress_threads;
    j["screen_off_minutes"] = s_config.screen_off_minutes;
    j["title_sources"] = s_config.title_sources;
    j["nlib_api"] = s_config.nlib_api;
    j["info_order"] = s_config.info_order;
    j["info_console"] = s_config.info_console;
    j["info_server"] = s_config.info_server;
    j["info_atlas"] = s_config.info_atlas;
    j["popular_online"] = s_config.popular_online;
    j["atlas_pictures"] = s_config.atlas_pictures;
    j["support_reminded"] = s_config.support_reminded;
    j["seen_version"]    = s_config.seen_version;
    j["crash_seen"]      = s_config.crash_seen;
    snap.shared = dump(j);
    return true;
}

}   // namespace config

// What the kit reads and writes of the settings (kit_settings.hpp).
namespace kit_settings
{

Settings& get() { return config::get(); }

std::function<bool()> snapshot()
{
    config::Snapshot snap;
    if (!config::snapshot(snap)) return {};
    return [snap]() { return config::write(snap); };
}

}   // namespace kit_settings
