// Host tests for source/util/config.cpp and the ".tmp" recovery of
// library/boreale-kit/source/util/paths.cpp: every field read on its own, out-of-range values
// put back to their defaults, round trip, recovery of a save that stopped
// between its remove and its rename, a damaged file put aside
// (config.json.bad) before anything saves over it, a newer schema's file
// left as it is, keys this build does not know written back.
#include "check.h"
#include "fs.hpp"
#include "temp_dir.hpp"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/config.hpp"
#include "util/look_extra.hpp"
#include "util/paths.hpp"

// A save as the app makes one (ui::save_config_now): the content, then the
// atomic write; false when it refuses.
static bool save_config()
{
    config::Snapshot snap;
    return config::snapshot(snap) && config::write(snap);
}

static void write_config(const std::string& text)
{
    CHECK(paths::atomic_write(paths::config_file(), text));
}

// The look: Horizon for a new install, which is asked at its first starts;
// settings from before Pulka asked keep what they had, and are asked once.
static void test_first_look()
{
    using look_extra::Ask;
    const auto& look = config::get().look;
    // A new install that chose nothing yet is asked again at its next start.
    std::remove(paths::config_file().c_str());
    for (int start = 0; start < 2; start++) {
        config::load();
        CHECK(look_extra::appearance(look) == "horizon" && look.theme_file.empty() && look_extra::ask(look) == Ask::FIRST);
        CHECK(save_config());
    }
    CHECK(look_extra::set_asked(config::get().look) && save_config());   // passed
    config::load();
    CHECK(look_extra::appearance(look) == "horizon" && look_extra::ask(look) == Ask::NO);

    // An earlier build's settings: their look and their colours, saved again or not, until the answer.
    write_config(R"({"schema": 1, "theme_file": "builtin:ocean", "seen_version": "1.0.0"})");
    for (int start = 0; start < 2; start++) {
        config::load();
        CHECK(look_extra::appearance(look) == "boreale" && look.theme_file == "builtin:ocean" && look_extra::ask(look) == Ask::UPGRADE);
        CHECK(save_config());
    }
    CHECK(look_extra::set_asked(config::get().look) && save_config());
    config::load();
    CHECK(look_extra::appearance(look) == "boreale" && look.theme_file == "builtin:ocean" && look_extra::ask(look) == Ask::NO);

    // A look chosen already: kept, not asked.
    for (const char* chosen : { "boreale", "horizon", "native" }) {
        write_config(std::string(R"({"schema": 1, "theme_file": "builtin:ocean", "look_extra": {"schema": 1, "values": {"kit/appearance": ")") + chosen + "\"}}}");
        config::load();
        CHECK(look_extra::appearance(look) == chosen && look.theme_file == "builtin:ocean" && look_extra::ask(look) == Ask::NO);
    }

    // A damaged file put aside: as a new install.
    write_config("not json");
    config::load();
    CHECK(config::loaded() == config::Loaded::PutAside && look_extra::appearance(look) == "horizon" && look_extra::ask(look) == Ask::FIRST);
    std::remove(paths::config_file().c_str());
    std::remove((paths::config_file() + ".bad").c_str());
}

// The switch of the NUP launcher is gone: an older config.json loses it at the next write.
static void test_no_launcher_switch()
{
    write_config(R"({"schema":1,"sd_launcher":true})");
    config::load();
    config::Snapshot files;
    CHECK(config::snapshot(files) && config::write(files));
    CHECK(config::snapshot(files) && files.shared.find("sd_launcher") == std::string::npos);
}

static void test_defaults()
{
    std::remove(paths::config_file().c_str());
    config::load();
    const auto& c = config::get();
    CHECK(c.look.language == "system" && c.look.theme == "dark" && c.look.text_size == "auto" && c.look.effects == "full");
    CHECK(!c.dev_mode && !c.frame_stats && c.look.glow && c.intro && c.redraw_on_demand && c.support_reminder && look_extra::festive(c.look));
    CHECK(c.crypto == "auto" && c.cpu_boost);
    CHECK(c.compress_threads == 1);
    CHECK(!c.compression && c.saves_before_update);   // compression off until turned on; the saves copied before an update
    CHECK(!c.show_switch1_homebrew && c.nup_split == "auto" && c.deposit_dir.empty());   // Switch 1 homebrew hidden on a Switch 2; large NUPs in parts unless the card is exFAT
    CHECK(c.look.theme_file.empty());   // the boards' own palette
    CHECK(c.start_tab == "home" && c.logs_keep == 20 && c.logs_keep_days == 0 && c.logs_keep_mb == 0 && c.hidden_tabs.empty());
    CHECK(c.update_via.empty() && c.update_latest.empty() && !c.update_daily && c.sphaira_entry);   // the update method: asked the first time
    CHECK(c.pack_keep);   // Pulka keeps its settings and the agent when a pack is installed until told not to
    CHECK(c.log_level == "info" && c.log_max_kb == 512 && c.log_keep_files == 3);   // the journal: Info, 512 KB, 3 parts

    CHECK(config::loaded() == config::Loaded::Missing);   // a first run: nothing to tell
    for (const char* bad : { "", "not json", "[1, 2]", "42", "{\"language\": " }) {
        write_config(bad);
        config::get().dev_mode = true;
        config::load();
        CHECK(!config::get().dev_mode && config::get().look.language == "system");
        CHECK(config::loaded() == config::Loaded::PutAside);
    }
    std::remove(paths::config_file().c_str());
    std::remove((paths::config_file() + ".bad").c_str());
    std::remove((paths::config_file() + ".bad.1").c_str());
}

using fs::exists;

// A file that is there but cannot be read as settings is put aside before
// any save, the previous damaged copy kept; a missing one is a silent first run.
static void test_damaged()
{
    const std::string file = paths::config_file(), bad = file + ".bad", older = bad + ".1";
    const std::string first = R"({"dev_mode": true, "theme": "li)";
    std::string text;
    write_config(first);
    config::load();
    CHECK(config::loaded() == config::Loaded::PutAside && !config::get().dev_mode);
    CHECK(!exists(file) && paths::read_file(bad, text) && text == first);
    // The automatic saves at start-up then write a new file; the damaged one stays.
    CHECK(save_config() && exists(file));
    CHECK(paths::read_file(bad, text) && text == first);
    config::load();
    CHECK(config::loaded() == config::Loaded::Read);

    // Damaged again: the first .bad becomes .bad.1; a third drops the oldest.
    write_config("second");
    config::load();
    CHECK(config::loaded() == config::Loaded::PutAside);
    CHECK(paths::read_file(bad, text) && text == "second");
    CHECK(paths::read_file(older, text) && text == first);
    write_config("third");
    config::load();
    CHECK(paths::read_file(bad, text) && text == "third" && paths::read_file(older, text) && text == "second");

    // Only a damaged .tmp left (a save stopped before its rename): that one is put aside.
    CHECK(paths::atomic_write(file + ".tmp", "{ half"));
    std::remove(file.c_str());
    CHECK(exists(file + ".tmp"));
    config::load();
    CHECK(config::loaded() == config::Loaded::PutAside && !exists(file + ".tmp"));
    CHECK(paths::read_file(bad, text) && text == "{ half");

    // There but unreadable (a folder in its place) and it cannot be moved
    // (the .bad cannot be renamed either): saves refuse, nothing is replaced.
    CHECK(mkdir(file.c_str(), 0700) == 0);
    std::remove(older.c_str());
    CHECK(mkdir(older.c_str(), 0700) == 0);
    CHECK(paths::atomic_write(older + "/x", "keeps the folder non-empty"));
    config::load();
    CHECK(config::loaded() == config::Loaded::Stuck && exists(file));
    CHECK(!save_config());
    CHECK(paths::read_file(bad, text) && text == "{ half");
    std::remove((older + "/x").c_str());
    CHECK(rmdir(older.c_str()) == 0 && rmdir(file.c_str()) == 0);

    // Missing again: a first run, silent, and saves work.
    std::remove(bad.c_str());
    config::load();
    CHECK(config::loaded() == config::Loaded::Missing && save_config());
}

// The encryption setting: its three names; anything else is auto.
static void test_crypto()
{
    for (const char* name : { "auto", "software", "hardware" }) {
        write_config(std::string("{\"crypto\": \"") + name + "\"}");
        config::load();
        CHECK(config::get().crypto == name);
    }
    write_config(R"({"crypto": "quantum"})");
    config::load();
    CHECK(config::get().crypto == "auto");
    write_config(R"({"crypto": 3})");
    config::load();
    CHECK(config::get().crypto == "auto");
}

// Each field on its own: a value of the wrong type keeps that field's
// default, the others are still read; a value out of its range goes back to
// its default (sanitize).
static void test_fields()
{
    write_config(R"({"language": "fr", "theme": 3, "text_size": "largest", "effects": "reduced", "density": "dense", "rail": "icons", "dev_mode": "yes",
                    "frame_stats": true, "intro": false, "start_tab": "about", "logs_keep": 5, "logs_keep_days": 7,
                    "logs_keep_mb": "20", "update_daily": true, "sphaira_entry": false, "pack_keep": false, "update_via": "sphaira", "connections": 8, "prefetch": 2, "download_tips": false, "crypto": "software"})");
    config::load();
    const auto& c = config::get();
    CHECK(config::loaded() == config::Loaded::Read);
    CHECK(c.look.language == "fr" && c.look.theme == "dark" && c.look.text_size == "largest" && c.look.effects == "reduced");
    CHECK(c.look.density == "dense" && c.look.rail == "icons");
    CHECK(!c.dev_mode && c.frame_stats && !c.intro && c.start_tab == "about");
    CHECK(c.logs_keep == 5 && c.logs_keep_days == 7 && c.logs_keep_mb == 0);
    CHECK(!c.pack_keep);
    CHECK(c.update_daily && !c.sphaira_entry && c.update_via == "sphaira" && c.connections == 8 && c.prefetch == 2 && !c.download_tips);
    CHECK(c.crypto == "software");
    // No title_sources: CyberFoil-DB's, NXMeta's, then Ghostland's.
    CHECK(c.title_sources == (std::vector<std::string>{ config::CYBERFOIL_TITLE_SOURCE, config::NXMETA_TITLE_SOURCE,
                                                        config::GHOSTLAND_TITLE_SOURCE }));
    CHECK(c.nlib_api && c.popular_online && c.atlas_pictures);

    // Out of range: back to the default, one field at a time.
    write_config(R"({"language": "xx", "theme": "blue", "text_size": "huge", "effects": "wild", "density": "tight", "rail": "gone",
                    "log_level": "trace", "log_max_kb": 100, "log_keep_files": 11,
                    "start_tab": "dashboard", "logs_keep": 7, "logs_keep_days": 2, "logs_keep_mb": 3,
                    "update_via": "ftp", "dev_builds_order": "random", "export_format": 4, "library_view": "wall", "catalogue_servers": "", "home_chart": 7, "update_checked": "yesterday",
                    "update_snooze_version": "1.2.0", "update_snooze_until": "soon",
                    "support_reminded": "2026-13", "seen_version": "1234567890123456789012345678901234567890",
                    "connections": 9, "prefetch": 3, "screen_off_minutes": 31,
                    "title_sources": ["http://a/m.json", "https://b/m.json", 4, "https://b/m.json", "https://c/m.json"]})");
    config::load();
    CHECK(c.look.language == "system" && c.look.theme == "dark" && c.look.text_size == "auto" && c.look.effects == "auto");
    CHECK(c.look.density == "auto" && c.look.rail == "auto");
    CHECK(c.start_tab == "home" && c.logs_keep == 20 && c.logs_keep_days == 0 && c.logs_keep_mb == 0);
    CHECK(c.log_level == "info" && c.log_max_kb == 512 && c.log_keep_files == 3);
    CHECK(c.update_via.empty() && c.dev_builds_order == "newest" && c.export_format == 0 && c.library_view == "grid" && c.catalogue_servers == "all" && c.home_chart.empty() && c.update_checked.empty());
    CHECK(c.update_snooze_version.empty() && c.update_snooze_until.empty());
    CHECK(c.support_reminded.empty() && c.seen_version.empty() && c.connections == 4 && c.prefetch == 0 && c.screen_off_minutes == 0);
    // Only HTTPS, each once, in order.
    CHECK(c.title_sources == (std::vector<std::string>{ "https://b/m.json", "https://c/m.json" }));

    // The chart of Home: another version's, or a source's this one does not have, is kept; one too long is not.
    write_config(R"({"home_chart": "server/most-downloaded"})");
    config::load();
    CHECK(c.home_chart == "server/most-downloaded");
    write_config("{\"home_chart\": \"" + std::string(config::MAX_HOME_CHART + 1, 'x') + "\"}");
    config::load();
    CHECK(c.home_chart.empty());

    // Hidden tabs: only the ones that can be, once each, in the sidebar's order; Home and Preferences stay.
    write_config(R"({"hidden_tabs": ["about", "connections", "home", "catalogue", "catalogue", "preferences", "nowhere", 7]})");
    config::load();
    CHECK(config::get().hidden_tabs == std::vector<std::string>({ "catalogue", "connections", "about" }));
    write_config(R"({"hidden_tabs": "about"})");
    config::load();
    CHECK(config::get().hidden_tabs.empty());   // not a list: none hidden
    // An empty list stays empty: no database.
    write_config(R"({"title_sources": []})");
    config::load();
    CHECK(c.title_sources.empty());

    // An integer out of int's reach is refused, not narrowed.
    write_config(R"({"logs_keep": 4294967301, "logs_keep_days": -4294967266})");
    config::load();
    CHECK(c.logs_keep == 20 && c.logs_keep_days == 0);
}

// What is saved reads back the same.
// The time server (ntp_server) and the saved ones (custom_servers): read,
// the empty, too long and surplus entries left out, written back.
static void test_ntp_servers()
{
    std::string many;
    for (int i = 0; i < 12; i++) many += (i ? ",\"s" : "\"s") + std::to_string(i) + ".example.org\"";
    write_config("{\"ntp_server\":\"ntp.nict.jp\",\"custom_servers\":[\"\",\"a.example.org\",3,\"" + std::string(300, 'x') + "\"," + many + "]}");
    config::load();
    const auto& c = config::get();
    CHECK(c.ntp_server == "ntp.nict.jp");
    CHECK(c.custom_servers.size() == config::MAX_CUSTOM_SERVERS);
    CHECK(c.custom_servers.front() == "a.example.org");

    write_config("{\"ntp_server\":\"" + std::string(300, 'x') + "\"}");
    config::load();
    CHECK(config::get().ntp_server.empty() && config::get().custom_servers.empty());

    write_config("{\"ntp_server\":\"europe.pool.ntp.org\",\"custom_servers\":[\"a.example.org\"]}");
    config::load();
    CHECK(save_config());
    config::load();
    CHECK(config::get().ntp_server == "europe.pool.ntp.org" && config::get().custom_servers.size() == 1);
}

static void test_round_trip()
{
    config::get() = config::Config{};
    auto& c = config::get();
    c.look.language = "ja";
    c.look.theme = "light";
    c.look.theme_file = "builtin:ocean";
    c.look.text_size = "normal";
    c.look.effects = "full";
    c.look.density = "compact";
    c.look.rail = "open";
    c.dev_mode = true;
    c.frame_stats = true;
    c.crypto = "hardware";
    c.cpu_boost = false;
    c.look.glow = false;
    c.update_via = "inplace";
    c.update_daily = true;
    c.update_checked = "2026-10-24";
    c.update_latest = "1.2.0";
    c.update_snooze_version = "1.2.0";
    c.update_snooze_until = "2026-11-01";
    c.start_tab = "preferences";
    c.logs_keep = 50;
    c.logs_keep_days = 30;
    c.logs_keep_mb = 5;
    c.intro = false;
    c.redraw_on_demand = false;
    c.dev_builds_order = "number";
    c.export_format = 3;
    c.library_view = "list";
    c.catalogue_servers = "each";
    c.home_chart = "atlas/gems";
    c.notices_read = { "new_games:0123abcd", "" };   // an empty key is dropped
    c.notices_acked = { "storage::2026-10-20" };
    c.notices_ack_remind = false;
    c.notices_others = false;
    c.support_reminder = false;
    look_extra::set_festive(c.look, false);
    look_extra::set_appearance(c.look, "native");
    c.support_reminded = "2026-10-01";
    c.seen_version = "1.1.0";
    c.crash_seen = "crash_20261024_101010.txt";
    c.connections = 2;
    c.prefetch = 1;
    c.screen_off_minutes = 15;
    c.title_sources = { "https://mine.test/m.json", config::CYBERFOIL_TITLE_SOURCE };
    c.nlib_api = false;
    c.popular_online = false;
    c.atlas_pictures = false;
    const config::Config before = c;
    CHECK(save_config());
    c = config::Config{};
    config::load();
    CHECK(c.look.language == before.look.language && c.look.theme == before.look.theme && c.look.text_size == before.look.text_size);
    CHECK(c.look.density == "compact" && c.look.rail == "open");
    CHECK(c.look.effects == before.look.effects && c.dev_mode && c.frame_stats && !c.look.glow);
    CHECK(c.crypto == "hardware" && !c.cpu_boost);
    CHECK(c.look.theme_file == "builtin:ocean");
    CHECK(c.update_via == "inplace" && c.update_daily && c.update_checked == "2026-10-24");
    CHECK(c.update_latest == "1.2.0" && c.update_snooze_version == "1.2.0" && c.update_snooze_until == "2026-11-01");
    CHECK(c.start_tab == "preferences" && c.logs_keep == 50 && c.logs_keep_days == 30 && c.logs_keep_mb == 5);
    CHECK(!c.intro && !c.redraw_on_demand && c.dev_builds_order == "number" && c.export_format == 3 && c.library_view == "list" && c.catalogue_servers == "each" && c.home_chart == "atlas/gems" && !c.support_reminder && !look_extra::festive(c.look) && c.support_reminded == "2026-10-01");
    CHECK(look_extra::appearance(c.look) == "native");
    CHECK(c.notices_read.size() == 1 && c.notices_read[0] == "new_games:0123abcd" && c.notices_acked == before.notices_acked);
    CHECK(!c.notices_ack_remind && !c.notices_others);
    CHECK(c.seen_version == "1.1.0" && c.crash_seen == "crash_20261024_101010.txt" && c.connections == 2 && c.prefetch == 1 && c.screen_off_minutes == 15);
    CHECK(c.title_sources == before.title_sources && !c.nlib_api && !c.popular_online && !c.atlas_pictures);
    std::string text;
    CHECK(paths::read_file(paths::config_file(), text) && text.find("\"schema\": 1") != std::string::npos);
}

// The kit's own look settings, once keys of config.json: taken over into
// look_extra, the old keys gone at the next save.
static void test_look_extra()
{
    auto& c = config::get();
    c = config::Config{};
    write_config(R"({"schema":1,"festive":false,"appearance":"native"})");
    config::load();
    CHECK(!look_extra::festive(c.look) && look_extra::appearance(c.look) == "native");
    CHECK(save_config());
    std::string text;
    CHECK(paths::read_file(paths::config_file(), text));
    const auto j = nlohmann::json::parse(text);
    CHECK(!j.contains("festive") && !j.contains("appearance") && j.contains("look_extra"));
    c = config::Config{};
    config::load();
    CHECK(!look_extra::festive(c.look) && look_extra::appearance(c.look) == "native");
}

// The schema: none counts as 1; a newer one gives the defaults and the file
// is never written over; keys this build does not know are written back.
static void test_schema()
{
    const std::string file = paths::config_file();
    write_config(R"({"theme": "light", "mascot": {"name": "Pip"}})");
    config::load();
    CHECK(config::loaded() == config::Loaded::Read && config::get().look.theme == "light");
    config::get().dev_mode = true;
    CHECK(save_config());
    std::string text;
    CHECK(paths::read_file(file, text) && text.find("\"mascot\"") != std::string::npos && text.find("\"Pip\"") != std::string::npos);
    CHECK(text.find("\"schema\": 1") != std::string::npos && text.find("\"dev_mode\": true") != std::string::npos);
    // The developer mode is every Boréale app's (util/developer_mode): once handed over, or off, it is said here no more.
    config::load();
    CHECK(config::get().dev_mode);
    config::get().dev_mode = false;
    CHECK(save_config() && paths::read_file(file, text) && text.find("dev_mode") == std::string::npos);
    write_config(R"({"schema": 1, "dev_mode": false})");
    config::load();
    CHECK(save_config() && paths::read_file(file, text) && text.find("dev_mode") == std::string::npos);

    const std::string newer = R"({"schema": 2, "theme": "light", "dev_mode": true})";
    write_config(newer);
    config::load();
    CHECK(config::loaded() == config::Loaded::Newer);
    CHECK(config::get().look.theme == "dark" && !config::get().dev_mode);
    config::get().look.theme = "system";
    CHECK(!save_config());
    CHECK(paths::read_file(file, text) && text == newer && !exists(file + ".bad"));
    std::remove(file.c_str());
    config::load();
}

static void test_tmp_recovery()
{
    // Stopped after removing config.json, before renaming config.json.tmp.
    config::get() = config::Config{};
    config::get().look.theme = "dark";
    CHECK(save_config());
    const std::string file = paths::config_file();
    CHECK(std::rename(file.c_str(), (file + ".tmp").c_str()) == 0);
    config::get() = config::Config{};
    config::load();
    CHECK(config::get().look.theme == "dark");

    // The next save must not truncate that .tmp, the only good copy: it is
    // promoted first, and a save that fails afterwards still leaves it.
    std::string text;
    CHECK(paths::atomic_write(file, R"({"theme": "light"})"));
    CHECK(paths::read_file(file, text) && text == R"({"theme": "light"})");
    CHECK(std::rename(file.c_str(), (file + ".tmp").c_str()) == 0);
    CHECK(paths::atomic_write(file, R"({"theme": "dark"})"));
    CHECK(paths::read_file(file, text) && text == R"({"theme": "dark"})");
    struct stat st;
    CHECK(stat((file + ".tmp").c_str(), &st) != 0);
    // Same, but the write fails (file size limit): the old content survives.
    CHECK(std::rename(file.c_str(), (file + ".tmp").c_str()) == 0);
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit saved;
    CHECK(getrlimit(RLIMIT_FSIZE, &saved) == 0);
    rlimit small = saved;
    small.rlim_cur = 64;
    CHECK(setrlimit(RLIMIT_FSIZE, &small) == 0);
    const bool wrote = paths::atomic_write(file, std::string(4096, ' '));
    CHECK(setrlimit(RLIMIT_FSIZE, &saved) == 0);
    CHECK(!wrote);
    CHECK(paths::read_file(file, text) && text == R"({"theme": "dark"})");

    // A leftover .tmp never wins over the file itself.
    write_config(R"({"theme": "light"})");
    CHECK(paths::atomic_write(file + ".tmp", R"({"theme": "dark"})"));
    config::load();
    CHECK(config::get().look.theme == "light");

    // Both missing: nothing to read.
    std::remove(file.c_str());
    std::remove((file + ".tmp").c_str());
    CHECK(!paths::read_file(file, text));

    // A first write cut short (no file before it) leaves a ".part", never a
    // ".tmp": nothing is read in its place, it is not taken for a damaged
    // file, and the next write drops it.
    fs::write(file + ".part", "{\"theme\": \"da");
    CHECK(!paths::read_file(file, text) && !paths::exists_or_pending(file) && !paths::file_exists(file));
    config::get() = config::Config{};
    config::load();
    CHECK(config::loaded() == config::Loaded::Missing && config::get().look.theme == "dark");
    CHECK(paths::atomic_write(file, R"({"theme": "dark"})"));
    CHECK(paths::read_file(file, text) && text == R"({"theme": "dark"})");
    CHECK(!exists(file + ".part") && !exists(file + ".tmp"));
    // The same write failing (file size limit) leaves no ".tmp" either.
    std::remove(file.c_str());
    CHECK(setrlimit(RLIMIT_FSIZE, &small) == 0);
    const bool first = paths::atomic_write(file, std::string(4096, ' '));
    CHECK(setrlimit(RLIMIT_FSIZE, &saved) == 0);
    CHECK(!first && !exists(file) && !exists(file + ".tmp") && !exists(file + ".part"));
    CHECK(!paths::exists_or_pending(file));
    // A file and an older ".tmp" next to it (a write stopped before its last
    // step): the next write replaces both with its own content.
    write_config(R"({"theme": "light"})");
    fs::write(file + ".tmp", "{\"theme\": \"dark\"}");
    CHECK(paths::atomic_write(file, R"({"theme": "system"})"));
    CHECK(paths::read_file(file, text) && text == R"({"theme": "system"})" && !exists(file + ".tmp"));
}

// `nup_split`: auto / always / never; the old boolean (true: auto, false: never) is read once and saved back as the new key.
static void test_nup_split()
{
    for (auto [text, want] : { std::pair<const char*, const char*>{ R"({"nup_split_mode": "always"})", "always" },
                               { R"({"nup_split_mode": "never"})", "never" },
                               { R"({"nup_split": true})", "auto" },
                               { R"({"nup_split": false})", "never" },
                               { R"({"nup_split": false, "nup_split_mode": "always"})", "always" },
                               { R"({"nup_split_mode": "sometimes"})", "auto" },
                               { R"({"nup_split_mode": 3})", "auto" },
                               { R"({})", "auto" } }) {
        write_config(text);
        config::load();
        CHECK(config::get().nup_split == want);
    }
    write_config(R"({"nup_split": false})");
    config::load();
    CHECK(save_config());
    std::string text;
    CHECK(paths::read_file(paths::config_file(), text) && text.find("\"nup_split_mode\": \"never\"") != std::string::npos
          && text.find("\"nup_split\"") == std::string::npos);
}

int main()
{
    TempDir tmp("config", TempDir::Enter);   // paths::data_dir() is ./pulka_data on the host

    test_defaults();
    test_no_launcher_switch();
    test_first_look();
    test_damaged();
    test_fields();
    test_crypto();
    test_ntp_servers();
    test_nup_split();
    test_round_trip();
    test_look_extra();
    test_schema();
    test_tmp_recovery();

    CHECK(tmp.remove());
    return CHECK_DONE("config fields, ranges, round trip, .tmp recovery and damaged-file assertions passed");
}
