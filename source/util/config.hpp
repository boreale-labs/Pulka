// config — small persistent settings in sd:/config/boreale/pulka/config.json.
// Every key, its values and default: docs/config.md (keep it in step).
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <iterator>
#include <string>
#include <vector>

#include <aurore/cadran/ui/prefs.hpp>

#include "kit_settings.hpp"

namespace config
{

// The title database's default sources, in their order: CyberFoil-DB's
// manifest (names, icons, packs checked by their SHA-256), then NXMeta's
// Tinfoil index (names, publishers, dates) and Ghostland's title list
// (names).
constexpr const char* CYBERFOIL_TITLE_SOURCE =
    "https://github.com/luketanti/CyberFoil-DB/releases/latest/download/offline_db_manifest.json";
constexpr const char* NXMETA_TITLE_SOURCE = "https://nx-meta.nlib.cc/index.json";
constexpr const char* GHOSTLAND_TITLE_SOURCE = "https://data.ghostland.at/nx/owned.json";
constexpr const char* DEFAULT_TITLE_SOURCES[] = { CYBERFOIL_TITLE_SOURCE, NXMETA_TITLE_SOURCE, GHOSTLAND_TITLE_SOURCE };
constexpr size_t MAX_TITLE_SOURCES = 8;

struct Config : kit_settings::Settings
{
    // The look, the update settings, the logs kept, the bell's memory and the support reminder: kit_settings::Settings.
    bool dev_mode = false;             // an earlier build's developer mode, not handed over yet (source/main.cpp); app::dev_mode() is the answer
    bool cpu_boost = true;             // Developer › CPU boost while installing (aurore::CpuBoostGuard)
    std::string start_tab = "home";   // tab shown at start-up (main.xml order: START_TABS)
    std::vector<std::string> hidden_tabs;   // sidebar tabs the user hid (Preferences › Sidebar, or Sections shown under a look without one): ids of HIDEABLE_TABS
    bool intro = true;                 // the loading screen stays 0.8 s at start-up (activity/loading_activity.hpp)
    bool redraw_on_demand = true;      // the screen is drawn when something changed (and once a second), not every frame (main.cpp)
    std::string home_chart;                    // the chart Home shows, the last one looked at (action/charts_flow): its source ("atlas", a server's id), "/" and its word; "": the first
    std::string library_view = "grid";         // the Library's games: "grid" (covers) or "list" (Ⓨ switches)
    std::string library_order = "most_played";   // the order the Library opens in (tab/shelf_choice)
    std::string home_kinds = "games";   // what Home shows of the console's titles: util/shown_kinds' words

    std::string catalogue_servers = "all";    // what the Catalogue shows with several servers (tab/shelf_choice): "all" together, "each" on a row of its own, or a server's id

    bool        link_publish     = true;   // Pulka's state goes out through the Boréale agent, the registry file says so (action/link_flow, action/registry_flow)
    bool        look_shared      = true;   // the look shared with the other Boréale homebrews (action/shared_look)
    bool        share_files = false;   // this console serves its homebrew files to the other consoles of the network (action/peer_flow)
    bool        compression = false;   // the storage screen offers to compress a game (action/compress_flow)
    int         compress_threads = 1;  // threads that compress a game (action/compress_flow), 1 to 4; no screen sets it yet
    bool        saves_before_update = true;   // an update's saves are copied to the SD card before it installs (action/download_flow)
    bool        saves_at_start = false;       // every save is copied to the SD card as Pulka opens (action/local_saves_flow)
    int         connections = 4;       // a download's connections at once (install/split_stream), 1 to 8
    bool        download_tips = true;  // Downloads says in a line how to go faster (action/download_tips)
    int         screen_off_minutes = 0; // Downloads › Turn the screen off after (action/screen_flow), 0 (never) to 30
    bool        show_switch1_homebrew = false;   // on a Switch 2: the homebrew listed for a Switch 1 alone is shown too (tab/homebrew_panel)
    std::string deposit_dir;   // "" = the console's default (/Games/, or /games/ where the app cannot install); else the SD-card folder a `nup` is placed in (Preferences › Downloads, lantern_app/nup_place): "/Games/", a launcher's own, from the card's root, between slashes
    std::string nup_split = "auto";    // a `nup` over 4 GiB - 1 in parts: "auto" (parts unless the card is exFAT: lantern_app/sd_fs), "always" or "never"
    std::string parts_for = "auto";    // whose parts a large package for a launcher gets: "auto" (the launchers on the card; asked when nx2-flow and N Launcher are both there), "nx2-flow" or "n-launcher"
    int         give_games = 0;        // the games installed here given to the consoles nearby while their server is away (action/give_flow): 0 no, 1 to this account's consoles, 2 to all of the server's
    bool        take_nearby = false;   // a game taken from a console nearby when its server does not answer (action/download_sources); off until turned on
    bool        direct_link = false;   // two consoles linked by radio, with no router (action/direct_flow, Lantern § 19.8); off until turned on
    bool        without_server = true; // a server that does not answer: its games shown as last read, and had from its mirrors (action/download_sources)
    int         prefetch = 0;          // packages fetched ahead while one installs (action/download_flow), 0 to 2
    // The title databases' manifests (action/titledb_flow), the first that
    // knows a title naming it: HTTPS addresses, MAX_TITLE_SOURCES at most;
    // DEFAULT_TITLE_SOURCES unless changed, none for no database.
    std::vector<std::string> title_sources{ std::begin(DEFAULT_TITLE_SOURCES), std::end(DEFAULT_TITLE_SOURCES) };
    // Nlib API (titledb/nlib) asked, one game at a time, for the icons
    // neither a server nor the title databases have (action/library_icons)
    // and for a game's page: its details, banner, screenshots (action/nlib_flow).
    bool nlib_api = true;
    // Where a game's information comes from (library/info_order): the sources in
    // the user's order ("server,console,nlib,atlas"; "": each kind's own), and
    // whether the console's, the servers' and Atlas' are shown (Nlib API:
    // nlib_api; popular_online only says whether Atlas' files are fetched).
    std::string info_order;
    bool        info_console = true;
    bool        info_server  = true;
    bool        info_atlas   = true;
    // Atlas' files (the charts, the suggestions) fetched again once a day; off,
    // the ones Pulka came with, and no chart.
    bool popular_online = true;
    // IGDB's wide picture on a game's page, asked of wsrv.nl (only with popular_online too).
    bool atlas_pictures = true;
    // The newest crash file (logs/crashes/) already said: a newer one means
    // Pulka closed unexpectedly since.
    std::string crash_seen;
};

// "schema" in config.json (none counts as 1): one more when a key changes
// meaning. The keys this build does not know are written back as they were.
constexpr int    SCHEMA             = 1;
// The time server (kit_settings ntp_server) and the ones saved (custom_servers): a DNS name, ten at most.
constexpr size_t MAX_HOST           = 253;
constexpr size_t MAX_CUSTOM_SERVERS = 10;
constexpr size_t MAX_HOME_CHART     = 128;   // home_chart: a source and the chart's word
constexpr size_t MAX_SERVER_ID      = 64;    // catalogue_servers: a server's id
// The languages Pulka is translated into, after "system" (the console's
// own): Aurore's Cadran's (ui::LANGUAGES), each with
// resources/i18n/<code>/pulka.json here. tools/check_resources.py
// checks it.
inline constexpr const auto& LANGUAGES = ui::LANGUAGES;
// What theme may be, in the pickers' order: the console's own, then the two
// forced ones. Dark unless chosen otherwise (ui::Prefs::theme).
inline constexpr const auto& THEMES = ui::THEMES;
// What text_size may be: the default first.
inline constexpr const auto& TEXT_SIZES = ui::TEXT_SIZES;
// What effects may be: the default first.
inline constexpr const auto& EFFECTS = ui::EFFECTS;
// What start_tab may be, in the sidebar's order.
constexpr const char* START_TABS[] = { "home", "library", "catalogue", "connections", "preferences", "about" };
// The tabs the sidebar may hide: all but Home (where the app opens) and
// Preferences (where they come back).
constexpr const char* HIDEABLE_TABS[] = { "library", "catalogue", "downloads", "connections", "about" };
// What Help and about › Logs and reports offers for the reports and crash files kept.
constexpr int LOGS_KEEP[]      = { 0, 5, 10, 20, 50 };
constexpr int LOGS_KEEP_DAYS[] = { 0, 7, 30, 90, 365 };
constexpr int LOGS_KEEP_MB[]   = { 0, 1, 5, 20 };
// What Help and about › Logs and reports offers for the journal's rotation: the size a file
// is cut at (KB, boreale-link's 256-2048) and the older files kept (1-10).
// What log_level may be, weakest threshold last (Debug and Verbose with developer mode).
constexpr const char* LOG_LEVELS[] = { "error", "warn", "info", "debug", "verbose" };
constexpr int LOG_MAX_KB[]     = { 256, 512, 1024, 2048 };
constexpr int LOG_KEEP_FILES[] = { 1, 2, 3, 5, 10 };

// What the last load() found. A config.json that is there but cannot be read
// or parsed (not one wrong field: those keep their default alone) is put
// aside as config.json.bad (paths::put_aside: the previous .bad is kept as
// .bad.1), and the defaults are used. When it cannot be moved, snapshot()
// refuses to write for the rest of the session rather than replace it.
// Newer: a file of a newer schema than SCHEMA (a newer Pulka's, before
// going back to this one): the defaults are used and snapshot() refuses to
// write, so the file stays as that build left it.
enum class Loaded { Missing, Read, PutAside, Stuck, Newer };

Config& get();
void    load();          // never throws; missing / broken file => defaults, per field
Loaded  loaded();
// A save in two steps, so the write can be left to another thread: the
// file's content now (false: Loaded::Stuck, nothing may be written), then
// writing it. write() touches no config state: callable from any thread.
struct Snapshot
{
    std::string shared;
};
bool    snapshot(Snapshot& snap);
bool    write(const Snapshot& snap);
// Puts every out-of-range value back to its default (load() calls it).
void    sanitize(Config& c);

}   // namespace config
