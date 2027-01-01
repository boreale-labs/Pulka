// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/server_sharing_flow.hpp"
#include "action/library_flow.hpp"
#include "kit_text.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <format>
#include <aurore.hpp>
#include <aurore/cadran/util/text.hpp>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "action/download_flow.hpp"
#include "action/download_job.hpp"
#include "action/installed_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/library_icons.hpp"
#include "action/nlib_flow.hpp"
#include "action/open_in_flow.hpp"
#include "action/pairing_flow.hpp"
#include "action/peer_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/rebuilt.hpp"
#include "action/safe_sheet.hpp"
#include "action/server_screen_flow.hpp"
#include "action/servers_flow.hpp"
#include "action/titledb_flow.hpp"
#include "install/console_core.hpp"
#include "download/recovery.hpp"
#include "install/unpack.hpp"
#include "lantern_app/launchers.hpp"
#include "lantern_app/catalog_map.hpp"
#include "lantern_app/fetch.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_app/sd_fs.hpp"
#include "lantern_app/without_server.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "lantern_kit/system.hpp"
#include "library/digits.hpp"
#include "library/installed.hpp"
#include "library/reads.hpp"
#include "library/server_reason.hpp"
#include "core/capabilities.h"
#include "core/sysinfo.h"
#include "util/config.hpp"
#include "util/paths.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/launcher.hpp"

using namespace aurore::literals;

namespace library_flow
{
namespace
{
// The UI thread's only.
std::map<std::string, std::shared_ptr<const Loaded>> s_loaded;
std::map<std::string, double>                        s_speed;   // bytes a second, by server: what its downloads ran at
using Done = std::function<void(std::shared_ptr<const Loaded>, std::string)>;
library::Reads<Done>                                 s_reads;      // each until its `done`s are called: a question to sign in included
std::set<std::string>                                s_insist;     // of those, the ones asked for with Ask::Always
std::map<std::string, std::function<void()>>         s_questions;  // the sign-ins to ask for, once no other is on screen
std::set<std::string>                                s_declined;   // the servers whose sign-in was declined, until one is read
std::shared_ptr<const Installed>                     s_installed = std::make_shared<Installed>();

// The catalogues as one, as last made: of which ones, and for a console that takes what.
struct Joined
{
    std::vector<std::shared_ptr<const Loaded>> of;
    bool                                       installs = false;
    std::shared_ptr<const Loaded>              all;
};
Joined s_joined;
// Each on its own, while a screen shows them so.
std::vector<std::shared_ptr<const Loaded>> s_apart_of;
std::weak_ptr<const Loaded>                s_apart;

// The servers that could not be read, why, and when.
struct Failure
{
    std::string                           why;
    std::chrono::steady_clock::time_point at;
};
std::map<std::string, Failure> s_failed;

// On a worker thread: what is installed, read now.
std::shared_ptr<const Installed> read_installed()
{
    const auto t_start = std::chrono::steady_clock::now();
    auto       got = install::installed_versions();
    if (!got) {
        klog::warn("library", "installed versions not read: {}", got.error());
        aurore::Logger::warning("library: what is installed could not be read: {}", got.error());
        return std::make_shared<Installed>();
    }
    klog::debug("library", "installed versions read: {} title(s) in {} ms", got->size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    return std::make_shared<Installed>(std::move(*got));
}

void read(const lantern_kit::Server& server, const Done& all);
void read_more();

void fetched(const lantern_kit::Server& server, const std::shared_ptr<Loaded>& l, std::shared_ptr<const Installed> now, const Done& done)
{
    s_installed = std::move(now);
    rebuilt::prune(*s_installed);
    maintenance_flow::tick();   // what its answer said of one is told now
    const lantern_app::Fetched& f = l->fetch;
    klog::debug("library", "fetched: status {}, {} item(s), {} title(s), on LAN {}", (int)f.status,
                f.catalog.items.size(),
                l->titles.size(), f.on_lan);
    server_sharing_flow::note_held(server.uid, f.terms);
    if (f.status == lantern_kit::Status::Ok) {
        klog::info("library", "server read: {} item(s), {} game(s), {}", f.catalog.items.size(), l->titles.size(),
                   l->away ? "as kept, it does not answer" : l->kept ? "as kept, it is in maintenance" : f.on_lan ? "on this network" : "remote");
        // The server's own sheets: its games' facts and icons.
        for (const lantern_app::ServerTitle& t : f.titles) nlib_flow::offer(t.base, t.facts);
        nlib_flow::offered(server.id);
        library_icons::offer(server.id, f.catalog.items);
        s_loaded[server.id] = l;
        s_joined = {};
        s_declined.erase(server.id);
        s_failed.erase(server.id);
        if (l->away) s_failed[server.id] = { l->away_why, std::chrono::steady_clock::now() };
        download_flow::sources_changed();   // it may have what a download waits for
        done(l, l->away_why);
        return;
    }
    if (f.status == lantern_kit::Status::NotPaired || f.status == lantern_kit::Status::Closed) {
        // The server was added, its credentials were forgotten, or it no
        // longer takes them: sign in again, then read it.
        const bool closed = f.status == lantern_kit::Status::Closed;
        const std::string left = aurore::getStr(closed ? "pulka/pairing/closed" : "pulka/pairing/not_paired");
        if (!s_insist.contains(server.id) && s_declined.contains(server.id)) {
            klog::info("library", "not signed in to the server, and declined before: not asked again");
            done(nullptr, left);
            return;
        }
        klog::info("library", "{}: asking to sign in", closed ? "session closed by the server" : "not signed in to the server");
        lantern_kit::Server copy = server;
        if (!f.uid.empty() && copy.uid.empty()) copy.uid = f.uid;
        const auto question = [copy, done, left, closed]() { ui::confirm(
            aurore::getStr(closed ? "pulka/pairing/closed_body" : "pulka/pairing/needed_body", copy.name),
            aurore::getStr(closed ? "pulka/pairing/again" : "pulka/pairing/needed"),
            [copy, done, left]() {
                pairing_flow::start(copy, [copy, done, left](bool paired) {
                    s_reads.answered(copy.id);
                    klog::info("library", "sign-in {}", paired ? "done, reading the server again" : "not done");
                    if (!paired) {
                        s_declined.insert(copy.id);
                        done(nullptr, left);
                        return;
                    }
                    for (const lantern_kit::Server& s : lantern_kit::load_servers())
                        if (s.id == copy.id) {
                            read(s, done);   // the same read goes on
                            return;
                        }
                    done(nullptr, "");
                });
            },
            [done, left, id = copy.id]() {
                klog::info("library", "sign-in declined");
                s_declined.insert(id);
                done(nullptr, left);
            });
        };
        // The player takes the time they want: the other servers are read meanwhile, none asks before this one's answer
        if (s_reads.ask(server.id)) question();
        else {
            klog::debug("library", "another server's sign-in is on screen: this one's after it");
            s_questions[server.id] = question;
        }
        read_more();
        return;
    }
    if (f.terms) {
        // Nothing to show of it until the person agrees: nor what was read before, nor its mirrors.
        lantern_app::drop_catalogue(server.id);
        lantern_app::drop_permit(server.id);
        s_loaded.erase(server.id);
        s_joined = {};
        s_failed[server.id] = { f.why, std::chrono::steady_clock::now() };
        download_flow::sources_changed();
        done(nullptr, f.why);
        return;
    }
    if (f.closed) {
        klog::info("library", "server not read: in maintenance, and no catalogue kept");
        done(nullptr, f.why);
        return;
    }
    klog::warn("library", "server not read: {}", f.why);
    aurore::Logger::warning("library: {} could not be read: {}", server.name, f.why);
    s_failed[server.id] = { f.why, std::chrono::steady_clock::now() };
    done(nullptr, f.why);
}
}   // namespace

namespace
{
// What `l`'s server has of its game `t`.
Source source_of(const Loaded& l, const library::Title& t)
{
    const std::vector<library::Item>& items = l.fetch.catalog.items;
    Source src;
    src.server_id = l.server.id;
    src.server = l.server.name;
    const long game = library::game_item(t);   // what this console takes as the game itself
    src.base = game >= 0;
    src.updates = t.updates.size();
    src.dlcs = t.dlcs.size();
    const library::Item* newest = t.updates.empty() ? nullptr : &items[t.updates.front()];
    if (newest) src.newest = newest->version;
    if (src.base)
        if (const library::Item& file = items[(size_t)game]; !file.sha256.empty()) src.file = std::format("{} {}", file.sha256, file.size);
    const auto add = [](std::string& to, const std::string& part) { to += (to.empty() ? "" : " · ") + part; };
    if (t.base >= 0) add(src.what, "pulka/game/source_base"_i18n);
    if (library::edition_item(t) >= 0) add(src.what, "pulka/library/edition"_i18n);
    if (src.updates == 1) add(src.what, aurore::getStr("pulka/game/source_update_one", src.newest));
    else if (src.updates) add(src.what, aurore::getStr("pulka/game/source_update", src.updates, src.newest));
    if (src.dlcs == 1) add(src.what, "pulka/game/source_dlc_one"_i18n);
    else if (src.dlcs) add(src.what, aurore::getStr("pulka/game/source_dlc", src.dlcs));
    if (src.base) add(src.brief, "pulka/shore/source_game"_i18n);
    if (newest) add(src.brief, !src.base ? update_text(*newest) : newest->version_name.empty() ? std::format("v{}", src.newest) : newest->version_name);
    if (src.dlcs) add(src.brief, src.dlcs == 1 ? "pulka/library/dlc_count_one"_i18n : aurore::getStr("pulka/library/dlc_count", src.dlcs));
    klog::verbose("library", "source {:016X}: base {}, edition {}, {} update(s), {} add-on(s)", t.id, t.base >= 0, t.edition >= 0, src.updates, src.dlcs);
    return src;
}
}   // namespace

std::vector<Source> sources(uint64_t title_id)
{
    std::vector<Source> out;
    if (!title_id) {
        klog::verbose("library", "sources: no title id");
        return out;
    }
    for (const lantern_kit::Server& s : lantern_kit::load_servers()) {
        const auto l = loaded(s.id);
        if (!l) {
            klog::verbose("library", "sources {:016X}: a server is not read yet", title_id);
            continue;
        }
        const long at = library::title_of(l->titles, title_id);
        if (at >= 0) out.push_back(source_of(*l, l->titles[(size_t)at]));
    }
    klog::debug("library", "sources {:016X}: {} server(s) have it", title_id, out.size());
    return out;
}

std::vector<Source> sources_of(const std::shared_ptr<const Loaded>& data, size_t index)
{
    std::vector<Source> out;
    if (!data || index >= data->titles.size()) return out;
    const uint64_t id = data->titles[index].id;
    if (data->servers.empty()) out.push_back(source_of(*data, data->titles[index]));
    else if (!id) {
        // A file nothing names: its server, no more
        Source src;
        src.server_id = server_of(*data, index).server.id;
        src.server = server_of(*data, index).server.name;
        out.push_back(std::move(src));
    } else
        for (const auto& l : data->servers)
            if (const long at = library::title_of(l->titles, id); at >= 0) out.push_back(source_of(*l, l->titles[(size_t)at]));
    return out;
}

bool same_file(const std::vector<Source>& sources)
{
    return sources.size() > 1 && !sources.front().file.empty() &&
           std::ranges::all_of(sources, [&](const Source& s) {
               const Source& one = sources.front();
               return s.file == one.file && s.newest == one.newest && s.dlcs == one.dlcs;
           });
}

std::string update_text(const library::Item& item)
{
    return item.version_name.empty() ? aurore::getStr("pulka/library/update", item.version)
                                     : aurore::getStr("pulka/shore/update_named", item.version_name);
}

std::string game_text(const library::Title& t, size_t i)
{
    return (long)i == t.edition ? "pulka/library/edition"_i18n : "pulka/library/base"_i18n;
}

std::string games_count(size_t games)
{
    return games == 1 ? "pulka/library/shelf_games_one"_i18n : aurore::getStr("pulka/library/shelf_games", games);
}

std::string no_games_text(const Loaded& l)
{
    if (l.fetch.no_library) return "pulka/library/no_library"_i18n;
    return l.fetch.games_off ? "pulka/library/games_off"_i18n : "";
}

std::string games_text(const Loaded& l, size_t games)
{
    if (const std::string none = no_games_text(l); !none.empty()) return none;
    return aurore::getStr(l.fetch.on_lan ? "pulka/library/has_lan" : "pulka/library/has_wan", games_count(games));
}

std::string size_text(uint64_t bytes)
{
    double mb = (double)bytes / (1024.0 * 1024.0);
    if (bytes) mb = std::max(mb, 0.1);   // never "0,0 MB" of something
    // A decimal while the figure is small: "0,1 MB", "4,2 GB", "734 MB".
    std::string text = mb >= 1024.0 ? std::format("{:.1f}", mb / 1024.0) : mb < 10.0 ? std::format("{:.1f}", mb) : std::format("{:.0f}", mb);
    const size_t dot = text.find('.');
    if (dot != std::string::npos) text.replace(dot, 1, kit_text::str("games/decimal_mark"));
    return aurore::getStr(mb >= 1024.0 ? "pulka/library/size_gb" : "pulka/library/size_mb", text);
}

std::string count_text(uint64_t n)
{
    // The group separator is the one the decimal mark is not: a comma beside a point, a no-break space beside a comma.
    return library::group_digits(n, kit_text::str("games/decimal_mark") == "," ? "\xC2\xA0" : ",");
}

std::shared_ptr<const Installed> installed()
{
    return s_installed;
}

std::shared_ptr<const Loaded> loaded(const std::string& server_id)
{
    const auto it = s_loaded.find(server_id);
    return it == s_loaded.end() ? nullptr : it->second;
}

std::shared_ptr<const lantern::KeptPermit> without_server(const lantern_kit::Server& server)
{
    if (!lantern_app::without_wanted(config::get().without_server) || !lantern_app::may_go_without(server.uid)) return nullptr;
    auto permit = lantern_app::known_permit(server.id);
    return permit && std::string_view(permit->uid) == server.uid && lantern_app::opens_some(permit, std::time(nullptr)) ? permit : nullptr;
}

bool without_server(const download::Job& job)
{
    const auto                 servers = lantern_kit::load_servers();
    const lantern_kit::Server* server = lantern_kit::find_server(servers, job.server_id);
    return server && lantern_app::opens(without_server(*server), job.sha256, std::time(nullptr));
}

bool stale(const lantern_kit::Server& server)
{
    const auto l = loaded(server.id);
    return l && l->kept && !maintenance_flow::closed(server);
}

void forget(const std::string& server_id)
{
    klog::debug("library", "server forgotten ({} read before)", s_loaded.size());
    s_loaded.erase(server_id);
    s_joined = {};
    s_declined.erase(server_id);
    s_failed.erase(server_id);
}

std::string failed(const std::string& server_id)
{
    const auto it = s_failed.find(server_id);
    return it == s_failed.end() || std::chrono::steady_clock::now() - it->second.at > std::chrono::seconds(FAILED_S) ? "" : it->second.why;
}

bool loading()
{
    return s_reads.any();
}

bool reading(const std::string& server_id)
{
    return s_reads.has(server_id);
}

std::string reason_text(const std::string& why)
{
    const std::string key = library::reason_key(why);
    return key.empty() ? why : aurore::getStr(key);
}

void load(const lantern_kit::Server& server, const Done& done, Ask ask)
{
    if (ask == Ask::Always) s_insist.insert(server.id);
    if (!s_reads.add(server.id, done)) klog::debug("library", "load: this server is being read already");
    read_more();
}

namespace
{
// Those whose turn it is, started.
void read_more()
{
    const std::vector<lantern_kit::Server> servers = lantern_kit::load_servers();
    for (const std::string& id : s_reads.start()) {
        const Done all = [id](const std::shared_ptr<const Loaded>& l, const std::string& why) {
            const std::vector<Done> told = s_reads.end(id);
            s_insist.erase(id);
            if (const std::string next = s_reads.next_question(); !next.empty())
                if (const auto question = s_questions.extract(next)) question.mapped()();
            for (const Done& d : told) d(l, why);   // each one that asked for it
            read_more();
        };
        const lantern_kit::Server* server = lantern_kit::find_server(servers, id);
        if (server) read(*server, all);
        else aurore::sync([all]() { all(nullptr, ""); });   // removed meanwhile
    }
}

// `all` is told once, at the end: after the sign-in when the server asks for one.
void read(const lantern_kit::Server& server, const Done& all)
{
    klog::info("library", "reading a server");
    const auto        atlas = popular_flow::signals();
    ui::in_background("library", [server, all, atlas]() {
        const auto            t_start = std::chrono::steady_clock::now();
        lantern_kit::Platform platform;
        auto                  l = std::make_shared<Loaded>();
        l->server = server;
        l->fetch = lantern_app::fetch(server, platform.env(), platform.store(), lantern_app::kept_permit(server.id, server.uid));
        if (l->fetch.took_back) {
            lantern_app::drop_permit(server.id);
            aurore::sync([]() { peer_flow::permit_changed(); });
        }
        if (l->fetch.status == lantern_kit::Status::Ok) {
            // Read without its games (none there, or turned off): what was kept of them stays as it was.
            if (!l->fetch.games_off && !l->fetch.no_library) (void)lantern_app::keep_catalogue(server.id, l->fetch);
            // Those of the servers gone since.
            std::vector<std::string> ids;
            for (const lantern_kit::Server& s : lantern_kit::load_servers()) ids.push_back(s.id);
            lantern_app::drop_other_catalogues(ids);
            aurore::sync([]() { peer_flow::permit_changed(); });   // what it lets its consoles give may have changed
        } else if (l->fetch.closed) {
            // In maintenance: as it was last read, nothing downloads until it is over.
            if (auto kept = lantern_app::kept_catalogue(server.id, server.uid)) {
                l->fetch = std::move(*kept);
                l->kept = true;
            }
        } else if (l->fetch.status == lantern_kit::Status::NotPaired || l->fetch.status == lantern_kit::Status::Closed)
            lantern_app::drop_catalogue(server.id);   // signed out of it: what it showed is not kept
        else if (download::no_answer(download::cause_of(l->fetch.why)) && without_server(server)) {
            // Away: as last read too, and its mirrors may give it.
            if (auto kept = lantern_app::kept_catalogue(server.id, server.uid)) {
                l->away_why = l->fetch.why;
                l->fetch = std::move(*kept);
                l->kept = l->away = true;
                lantern_app::note_away(server.uid, true);
            }
        }
        // What was read before a switch was turned off shows no more of it.
        if (l->kept) lantern_app::apply_switches(l->fetch, services::load(l->fetch.uid).off);
        if (l->fetch.status == lantern_kit::Status::Ok) {
            library::keep_runnable(l->fetch.catalog);
            l->titles = library::group_titles(l->fetch.catalog);
            klog::debug("library", "{} item(s) grouped in {} title(s)", l->fetch.catalog.items.size(),
                        l->titles.size());
            size_t renamed = 0;
            // A game's name: the title database's when it has one, else
            // titledb's as Atlas tells it (games.json), else the server's.
            for (library::Title& t : l->titles) {
                if (!t.id) continue;
                if (const auto local = titledb_flow::title(t.id); local && !local->name.empty()) {
                    t.name = local->name;
                    renamed++;
                } else if (const library::GameSignals* g = atlas->find(t.id); g && !g->name.empty()) {
                    t.name = g->name;
                    renamed++;
                }
            }
            klog::debug("library", "{} of {} title(s) named by the title database or Atlas", renamed, l->titles.size());
        } else {
            klog::debug("library", "fetch status {}: {}", (int)l->fetch.status, l->fetch.why);
        }
        klog::debug("library", "server read in {} ms",
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
        const auto now = read_installed();
        aurore::sync([server, l, now, all]() { fetched(server, l, now, all); });
    });
}
}   // namespace

namespace
{
// The kit's own add, then what the screen it was asked from does with the server.
std::function<void(const std::string&)> added(std::function<void(const std::string&)> saved)
{
    return [saved = std::move(saved)](const std::string& id) {
        klog::info("library", "a server added from a library screen");
        forget(id);
        server_screen_flow::look();
        if (saved) saved(id);
    };
}
}   // namespace

void add(const std::function<void(const std::string&)>& saved)
{
    servers_flow::add_typed(added(saved));
}

void discover(const std::function<void(const std::string&)>& saved)
{
    servers_flow::add_found(added(saved));
}

void reread_installed(const std::function<void()>& after)
{
    klog::debug("library", "installed titles read again");
    ui::in_background("installed", [after]() {
        const auto now = read_installed();
        aurore::sync([now, after]() {
            klog::debug("library", "installed: {} -> {} title(s)", s_installed->size(), now->size());
            s_installed = now;
            rebuilt::prune(*now);
            if (after) after();
        });
    });
}

void note_speed(const std::string& server_id, double bytes_per_second)
{
    if (server_id.empty() || bytes_per_second <= 0) {
        klog::verbose("library", "speed ignored: {:.0f} B/s", bytes_per_second);
        return;
    }
    double& known = s_speed[server_id];
    const double before = known;
    known = known > 0 ? known * 0.8 + bytes_per_second * 0.2 : bytes_per_second;
    klog::debug("library", "server speed {:.1f} -> {:.1f} MB/s (last {:.1f} MB/s)", before / 1e6, known / 1e6,
                bytes_per_second / 1e6);
}

namespace
{
const char* install_missing_reason()
{
    SysPlatformFacts facts;
    sys_platform_facts(&facts);
    return sys_cap_missing_reason(&facts, SysCap_Installer);
}

// `l`'s item `i` where it comes from: its server's catalogue, and its place there.
std::pair<const Loaded*, size_t> origin_of(const Loaded& l, size_t i)
{
    if (l.servers.empty()) return { &l, i };
    const library::Origin& o = l.from[i];
    return { l.servers[o.catalogue].get(), o.item };
}

// How good a server is to get a package from: one on this network first,
// then the fastest its downloads ran (an unknown one as a slow one).
double rank_of(const Loaded& l)
{
    if (maintenance_flow::closed(l.server)) return -2;   // any other: it could not start now
    if (l.away) return -1;                               // one that answers, before the mirrors of one that does not
    const auto it = s_speed.find(l.server.id);
    return (l.fetch.on_lan ? 1e12 : 0) + (it == s_speed.end() ? 0 : it->second);
}

// The catalogue to get `asked`'s item `index` from: another server with the same
// package (library::same_package) when it ranks better, else its own.
std::pair<const Loaded*, size_t> best_source(const Loaded& asked, size_t index)
{
    const auto [own, i] = origin_of(asked, index);
    const Loaded&                    l = *own;
    const library::Item&             it = l.fetch.catalog.items[i];
    std::pair<const Loaded*, size_t> best{ &l, i };
    double                           best_rank = rank_of(l);
    if ((!it.title_id || !it.has_version) && it.sha256.empty()) return best;
    for (const auto& [id, other] : s_loaded) {
        if (!other || id == l.server.id) continue;
        const double rank = rank_of(*other);
        if (rank <= best_rank) {
            klog::verbose("library", "source: another server ranks {:.0f}, not above {:.0f}", rank, best_rank);
            continue;
        }
        const auto& items = other->fetch.catalog.items;
        for (size_t k = 0; k < items.size(); k++)
            if (library::same_package(items[k], it)) {
                best = { other.get(), k };
                best_rank = rank;
                klog::debug("library", "source: item {} found on a better server (rank {:.0f})", i, rank);
                break;
            }
    }
    return best;
}

// Packages that ask for a newer system than this console's, gathered until
// the next frame: updating everything asks once.
struct TooNew
{
    std::vector<download::Job> jobs;      // can be downloaded if the user says so
    std::vector<std::string>   warned, refused;   // a line for each game or lone item
    bool                       shown = true;
};
TooNew s_too_new;

// "NSZ, XCZ": formats as a screen names them.
std::string upper_of(const std::set<std::string>& formats)
{
    std::string out;
    for (std::string f : formats) {
        std::ranges::transform(f, f.begin(), [](unsigned char c) { return (char)std::toupper(c); });
        out += (out.empty() ? "" : ", ") + f;
    }
    return out;
}

bool for_launcher_package(const download::Job& j) { return j.place && j.place_format != "nup"; }

// Whether a file that large, placed, is written in parts: the setting, and under "auto" the card's file system,
// asked only when it matters.
void place_split_for(download::Job& j)
{
    const std::string& split = config::get().nup_split;
    const uint64_t     size = j.place_convert ? std::max(j.size, j.unpacked_size) : j.size;
    // A conversion's result may pass the limit whatever the catalogue says: the card is asked.
    j.place_split = j.place && (j.place_convert || size >= lantern_app::FAT32_FILE_LIMIT - 1) && split == "auto"
                        ? lantern_app::nup_split_wanted(split, lantern_app::sd_fs())
                        : lantern_app::nup_split_wanted(split, lantern_app::SdFs::Unknown);
}

// "1.2 GB to download, 2.0 GB once converted", over every job of `jobs` to convert.
std::string convert_room(const std::vector<download::Job>& jobs)
{
    uint64_t download = 0, result = 0;
    bool     known = true;
    for (const download::Job& j : jobs) {
        if (!j.place || (j.place_format != "nsz" && j.place_format != "xcz")) continue;
        download += j.size;
        result += j.unpacked_size;
        known = known && j.unpacked_size;
    }
    return known ? aurore::getStr("pulka/library/convert_room", size_text(download), size_text(result), size_text(download + result))
                 : aurore::getStr("pulka/library/convert_room_unknown", size_text(download));
}

// The queue, with what is placed for a launcher said once when some of it is added.
size_t add_and_say_room(std::vector<download::Job> jobs)
{
    const bool   room = std::ranges::any_of(jobs, for_launcher_package);
    const size_t added = download_flow::add(std::move(jobs));
    if (added && room) ui::notify("pulka/library/place_room"_i18n);
    return added;
}

void say_added(size_t added)
{
    if (added) ui::notify(aurore::getStr("pulka/downloads/added", added));
    else ui::notify("pulka/downloads/already"_i18n);
}

// Adds `jobs` to the queue. What is placed for a launcher first gets the form
// of its parts from the launchers on the card (L-A.1-4), and, before anything
// is downloaded, the user is asked when two launchers read them differently,
// or told that none of them reads a format (NSZ, XCZ...). `waits`: a question
// is on the screen, nothing is queued yet.
size_t queue_jobs(std::vector<download::Job> jobs, bool* waits, bool as_is = false)
{
    *waits = false;
    if (std::ranges::none_of(jobs, [](const download::Job& j) { return j.place; })) return download_flow::add(std::move(jobs));
    const std::vector<lantern_app::Launcher> found = lantern_app::installed_launchers(paths::sd_root());
    const lantern_app::PartsChoice           choice = lantern_app::parts_choice(found, config::get().parts_for);
    const auto in_parts = [](const download::Job& j) {
        return j.place && j.place_split && (j.place_convert ? std::max(j.size, j.unpacked_size) : j.size) >= lantern_app::FAT32_FILE_LIMIT;
    };
    if (choice.ask && std::ranges::any_of(jobs, in_parts)) {
        klog::info("library", "large package(s) for a launcher: nx2-flow and N Launcher are both there, asking");
        *waits = true;
        ui::pick("pulka/library/parts_for_title"_i18n, { "nx2-flow", "N Launcher" }, 0, [jobs = std::move(jobs), as_is](int i) {
            config::get().parts_for = i == 0 ? "nx2-flow" : "n-launcher";
            klog::info("library", "parts made for {}", config::get().parts_for);
            ui::save_config();
            bool         again = false;
            const size_t added = queue_jobs(jobs, &again, as_is);
            if (!again) say_added(added);
        });
        return 0;
    }
    std::set<std::string> unread, to_convert;   // formats no launcher reads; of those, the ones whose result one does
    for (download::Job& j : jobs) {
        if (!j.place) continue;
        // A converted job's parts: its result may be large even when the download is not.
        j.place_folder = (j.place_convert ? j.place_split : in_parts(j)) && choice.folder;
        if (j.place_format == "nup" || j.place_convert) continue;
        const auto reads = [&](const std::string& format) {
            return std::ranges::any_of(found, [&](const lantern_app::Launcher& l) {
                return lantern_app::launcher_takes(l.id, format, in_parts(j), j.place_folder);
            });
        };
        if (reads(j.place_format)) continue;
        unread.insert(j.place_format);
        const std::string result = install::unpacked_format(j.place_format);
        if (!result.empty() && reads(result)) to_convert.insert(j.place_format);
    }
    if (unread.empty()) return add_and_say_room(std::move(jobs));
    // NSZ or XCZ that a launcher reads once converted: the user chooses, before anything is downloaded.
    if (!as_is && !to_convert.empty()) {
        const std::string from = upper_of(to_convert);
        std::set<std::string> results;
        for (const std::string& f : to_convert) results.insert(install::unpacked_format(f));
        klog::info("library", "no launcher on the card reads {}: asking whether to convert", from);
        *waits = true;
        const auto converted = [jobs]() {
            std::vector<download::Job> made = jobs;
            for (download::Job& j : made) {
                if (!j.place || (j.place_format != "nsz" && j.place_format != "xcz")) continue;
                j.place_convert = true;
                place_split_for(j);
            }
            klog::info("library", "converted once downloaded: {} job(s)", made.size());
            bool         again = false;
            const size_t added = queue_jobs(std::move(made), &again);
            if (!again) say_added(added);
        };
        const auto kept = [jobs]() {
            bool         again = false;
            const size_t added = queue_jobs(jobs, &again, true);
            if (!again) say_added(added);
        };
        safe_sheet::open("pulka/library/convert_title"_i18n,
                         { ui::Choice(aurore::getStr("pulka/library/convert_yes", upper_of(results)), converted, "refresh"),
                           ui::Choice("pulka/library/convert_as_is"_i18n, kept, "download") },
                         aurore::getStr("pulka/library/convert_body", from, upper_of(results)) + "\n" + convert_room(jobs));
        return 0;
    }
    if (as_is && !to_convert.empty()) return add_and_say_room(std::move(jobs));
    const std::string formats = upper_of(unread);
    klog::info("library", "no launcher on the card reads {} ({} launcher(s) found): asking", formats, found.size());
    *waits = true;
    ui::confirm(aurore::getStr("pulka/library/no_reader_body", formats), "pulka/library/no_reader_yes"_i18n,
                [jobs = std::move(jobs)]() { say_added(add_and_say_room(jobs)); },
                []() { klog::info("library", "no launcher reads it: not downloaded"); });
    return 0;
}

// "NSZ, XCZ": the formats of `files`, each once.
std::string formats_of(const std::vector<std::string>& files)
{
    std::string out;
    for (const std::string& file : files) {
        std::string f = lantern_app::placed_form(file).format;
        std::ranges::transform(f, f.begin(), [](unsigned char c) { return (char)std::toupper(c); });
        if (!f.empty() && out.find(f) == std::string::npos) out += (out.empty() ? "" : ", ") + f;
    }
    return out;
}

// The lines a dialog has room for, then how many are left.
std::string few(const std::vector<std::string>& lines)
{
    constexpr size_t MOST = 6;
    std::string      out;
    for (size_t i = 0; i < std::min(lines.size(), MOST); i++) out += "\n" + lines[i];
    if (lines.size() > MOST) out += std::format("\n… (+{})", lines.size() - MOST);
    return out;
}

void show_too_new()
{
    TooNew all = std::move(s_too_new);
    s_too_new  = {};
    const std::string fw = ui::hos_text(sysinfo_hos_version());
    klog::info("library", "newer system asked for: {} to confirm, refused: {}", all.jobs.size(), !all.refused.empty());
    if (!all.jobs.empty())
        ui::confirm(aurore::getStr("pulka/library/system_warn", fw, few(all.warned)), "pulka/library/system_yes"_i18n, [jobs = std::move(all.jobs)]() {
            bool         waits = false;
            const size_t added = queue_jobs(jobs, &waits);
            klog::info("library", "newer system: confirmed, {} added to the queue", added);
            if (!waits) say_added(added);
        }, []() { klog::info("library", "newer system: declined"); });
    if (!all.refused.empty()) ui::info(aurore::getStr("pulka/library/system_refused", fw, few(all.refused)));
}
}   // namespace

namespace
{
// Those read, the servers' order.
std::vector<std::shared_ptr<const Loaded>> every_loaded()
{
    std::vector<std::shared_ptr<const Loaded>> of;
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (auto l = loaded(s.id)) of.push_back(std::move(l));
    return of;
}

std::vector<library::Shelf> shelves_of(const std::vector<std::shared_ptr<const Loaded>>& of)
{
    std::vector<library::Shelf> shelves;
    for (const auto& l : of) shelves.push_back({ &l->fetch.catalog, &l->titles });
    return shelves;
}

std::shared_ptr<Loaded> made_of(library::OneShelf made, const std::vector<std::shared_ptr<const Loaded>>& of)
{
    auto all = std::make_shared<Loaded>();
    all->fetch.status = lantern_kit::Status::Ok;
    all->fetch.catalog = std::move(made.catalog);
    all->titles = std::move(made.titles);
    all->servers = of;
    all->from = std::move(made.from);
    all->first = std::move(made.first);
    return all;
}
}   // namespace

std::shared_ptr<const Loaded> together()
{
    Joined now;
    now.of = every_loaded();
    if (now.of.empty()) return nullptr;
    if (now.of.size() == 1) return now.of.front();
    now.installs = sys_capable(SysCap_Installer);
    if (s_joined.all && now.of == s_joined.of && now.installs == s_joined.installs) return s_joined.all;

    library::OneShelf made = library::together(shelves_of(now.of), [&now](const library::Item& it) {
        return it.placed() ? 1 : now.installs ? 2 : 0;
    });
    auto all = made_of(std::move(made), now.of);
    klog::info("library", "{} servers' catalogues together: {} item(s), {} game(s)", now.of.size(), all->fetch.catalog.items.size(),
               all->titles.size());
    now.all = std::move(all);
    s_joined = std::move(now);
    return s_joined.all;
}

std::shared_ptr<const Loaded> apart()
{
    auto of = every_loaded();
    if (of.empty()) return nullptr;
    if (auto made = s_apart.lock(); made && of == s_apart_of) return made;
    auto all = made_of(library::apart(shelves_of(of)), of);
    all->apart = true;
    klog::info("library", "{} servers' catalogues side by side: {} item(s), {} game(s)", of.size(), all->fetch.catalog.items.size(), all->titles.size());
    s_apart = all;
    s_apart_of = std::move(of);
    return all;
}

std::pair<std::shared_ptr<const Loaded>, size_t> own_place(const std::shared_ptr<const Loaded>& data, size_t index)
{
    if (!data || !data->apart || index >= data->titles.size()) return { data, index };
    return { data->servers[data->first[index]], library::place_apart(data->first, index) };
}

const Loaded& server_of(const Loaded& data, size_t index)
{
    return data.servers.empty() ? data : *data.servers[data.first[index]];
}

std::vector<std::shared_ptr<const Loaded>> servers_of(const std::shared_ptr<const Loaded>& data, size_t index)
{
    if (!data || index >= data->titles.size()) return {};
    if (data->servers.empty()) return { data };
    if (data->apart) return { data->servers[data->first[index]] };
    std::vector<std::shared_ptr<const Loaded>> out;
    const uint64_t                             id = data->titles[index].id;
    for (size_t s = 0; s < data->servers.size(); s++)
        if (id ? library::title_of(data->servers[s]->titles, id) >= 0 : s == data->first[index]) out.push_back(data->servers[s]);
    return out;
}

namespace
{
// The catalogues read of the servers that may take over from the job's, the best server first.
std::vector<const Loaded*> helpers_of(const download::Job& job)
{
    const std::vector<lantern_kit::Server> servers = lantern_kit::load_servers();
    const lantern_kit::Server*             its = lantern_kit::find_server(servers, job.server_id);
    std::vector<const Loaded*>             out;
    if (!its) return out;
    for (const lantern_kit::Server& s : servers) {
        const auto l = s.id == job.server_id ? nullptr : loaded(s.id);
        if (l && (!l->kept || (l->away && without_server(s))) && !maintenance_flow::closed(s) && lantern_kit::may_help(*its, s)) out.push_back(l.get());
    }
    std::ranges::stable_sort(out, std::greater{}, [](const Loaded* l) { return rank_of(*l); });
    return out;
}
}   // namespace

std::vector<download::Place> places(const download::Job& job)
{
    std::vector<download::Place> out;
    if (job.sha256.empty() || !job.size) return out;
    for (const Loaded* l : helpers_of(job)) {
        const auto& items = l->fetch.catalog.items;
        const auto  it = std::ranges::find_if(items, [&job](const library::Item& i) {
            return i.size == job.size && i.sha256 == job.sha256 && i.placed() == job.place && !i.url.empty();
        });
        if (it != items.end() && l->away && !lantern_app::opens(without_server(l->server), job.sha256, std::time(nullptr))) continue;
        if (it != items.end()) out.push_back({ l->server.id, l->server.name, it->url, it->chunks });
    }
    klog::verbose("library", "places: job {}: the same file on {} other server(s)", job.id, out.size());
    return out;
}

std::optional<OtherPackage> other_package(const download::Job& job, const std::function<bool(const std::string&)>& avoided)
{
    if (!job.title_id || !job.version) return std::nullopt;
    auto from = helpers_of(job);
    if (const auto own = loaded(job.server_id); own && !own->kept && !maintenance_flow::closed(own->server)) from.push_back(own.get());
    for (const Loaded* l : from) {
        if (avoided(l->server.id) || l->away) continue;
        for (const library::Item& i : l->fetch.catalog.items) {
            if (i.title_id != job.title_id || !i.has_version || i.version != *job.version || i.placed() != job.place) continue;
            if (job.place && i.format != job.place_format) continue;   // the file's name ends in its format
            if (i.sha256.empty() || !i.size || i.url.empty() || i.sha256 == job.sha256 || std::ranges::contains(job.packages, i.sha256)) continue;
            klog::info("library", "other package: job {}: the same version in another file, {} bytes", job.id, i.size);
            return OtherPackage{ { l->server.id, l->server.name, i.url, i.chunks }, i.sha256, i.size };
        }
    }
    klog::debug("library", "other package: job {}: none", job.id);
    return std::nullopt;
}

Queued install(const Loaded& from, const std::vector<size_t>& items, bool repair)
{
    klog::info("library", "install asked: {} item(s){}", items.size(), repair ? ", repair" : "");
    if (ui::refuse_read_only()) {
        klog::info("library", "install refused: read-only mode");
        return {};
    }
    std::vector<download::Job> jobs;
    Queued                     out;
    const std::string          fw = ui::hos_text(sysinfo_hos_version());
    // The games of this batch that ask for a newer system: their updates and
    // add-ons are of no use without them, so they share the game's fate.
    std::map<uint64_t, const library::Item*> held_games;
    for (size_t asked : items) {
        if (asked >= from.fetch.catalog.items.size()) continue;
        const auto [source, i] = best_source(from, asked);
        const library::Item& it = source->fetch.catalog.items[i];
        if (it.kind == library::Kind::Base && it.title_id && lantern_app::system_fit(it, fw) != lantern_app::SystemFit::Ok)
            held_games[library::base_of(it.title_id)] = &it;
    }
    for (size_t asked : items) {
        if (asked >= from.fetch.catalog.items.size()) {
            klog::warn("library", "install: item {} out of the catalogue ({} item(s))", asked,
                       from.fetch.catalog.items.size());
            continue;
        }
        // From the best server that has it (on this network, the fastest).
        const auto [source, i] = best_source(from, asked);
        const Loaded& l = *source;
        const Loaded& own = *origin_of(from, asked).first;
        if (&l != &own)
            aurore::Logger::info("library: {} from {} rather than {}", l.fetch.catalog.items[i].name, l.server.name, own.server.name);
        const library::Item& it = l.fetch.catalog.items[i];
        // Never offered there, but a game sent to the console or an old list can still name it.
        if (library::is_edition(it.title_id) && !library::console_switch2()) {
            klog::warn("library", "install: item {} {:016X} is a Switch 2 Edition and this console is not a Switch 2: left out", i, it.title_id);
            out.other_console++;
            continue;
        }
        if (!it.placed() && !sys_capable(SysCap_Installer)) {
            klog::info("library", "install: item {} left out, this console cannot install ({})", i,
                       install_missing_reason());
            continue;
        }
        klog::verbose("library", "install: item {} {:016X} v{} {} byte(s), {}", i, it.title_id, it.version, it.size,
                      &l != &own ? "from another server" : "from the same server");
        download::Job        j;
        // Its game's name, and which item of it ("Update 1.2.0", an
        // add-on's own name).
        j.name = library::clean_name(it.name);
        j.label = j.name;
        // As the catalogue shown names it: the server it comes from may have the add-on alone.
        for (const library::Title& t : from.titles) {
            const bool update = std::ranges::contains(t.updates, asked);
            const bool dlc = std::ranges::contains(t.dlcs, asked);
            if (!update && !dlc && !library::is_game_item(t, asked)) continue;
            j.game = t.name;
            j.game_id = t.id;
            j.label = update ? update_text(it)
                    : dlc    ? library::clean_name(it.name)
                             : game_text(t, asked);
            j.name = update || dlc ? t.name + " · " + j.label : t.name;
        }
        j.url = it.url;
        j.server_id = l.server.id;
        j.title_id = it.title_id;
        if (it.has_version) j.version = it.version;
        j.size = it.size;
        j.sha256 = it.sha256;
        j.chunks = it.chunks;
        j.icon_url = it.icon_url;
        j.force = repair;
        // A `nup` is placed under /Games/ for the user's launcher, never installed (SPEC.md Annex A.1).
        j.place = it.placed();
        // Decided now and kept in the job, so a resume finds the parts it wrote. The card is asked (once per
        // run) only for a package placed under "auto" that is large enough to matter.
        if (j.place) j.place_format = it.format;
        if (j.place) j.unpacked_size = it.installed_size;
        place_split_for(j);
        lantern_app::SystemFit fit = lantern_app::system_fit(it, fw);
        bool                   with_game = false;   // its game's line says it all
        if (const auto game = held_games.find(library::base_of(it.title_id)); it.title_id && game != held_games.end())
            if (const auto its = lantern_app::system_fit(*game->second, fw); its >= fit) {
                with_game = it.kind != library::Kind::Base;
                fit = its;
            }
        if (fit != lantern_app::SystemFit::Ok) {
            klog::info("library", "install: item {} asks for system {} ({}), this console has {}", i, with_game ? "its game's" : it.min_system,
                       fit == lantern_app::SystemFit::Refuse ? "refused" : "to confirm", fw);
            const bool refused = fit == lantern_app::SystemFit::Refuse;
            out.asked++;
            if (!with_game)
                (refused ? s_too_new.refused : s_too_new.warned).push_back(aurore::getStr("pulka/library/system_line", j.name, it.min_system));
            if (!refused) {
                s_too_new.jobs.push_back(std::move(j));
            }
            if (std::exchange(s_too_new.shown, false)) aurore::sync(show_too_new);
            continue;
        }
        jobs.push_back(std::move(j));
    }
    const size_t queued = jobs.size();
    bool waits = false;
    out.added = queue_jobs(std::move(jobs), &waits);
    if (waits) out.asked += queued;
    klog::info("library", "install: {} job(s) made, {} added to the queue, {} held for the system", queued, out.added, out.asked);
    return out;
}

Installed placed()
{
    lantern_app::PlacedBook book;
    Installed               out;
    if (!book.load(download_job::placed_book_file()) || book.newer) return out;
    for (const auto& [id, rec] : book.all()) {
        if (id.size() != 16) continue;
        const uint64_t title = std::strtoull(id.c_str(), nullptr, 16);
        if (title) out[title] = (uint32_t)std::clamp<int64_t>(rec.version_code, 0, UINT32_MAX);
    }
    klog::verbose("library", "placed: {} game(s) in Games", out.size());
    return out;
}

namespace
{
// The files placed for the game `id` itself (its base, or its edition).
std::vector<std::string> placed_files(uint64_t id)
{
    lantern_app::PlacedBook book;
    if (!book.load(download_job::placed_book_file()) || book.newer) return {};
    char app[17];
    std::snprintf(app, sizeof app, "%016llX", (unsigned long long)id);
    const lantern_app::PlacedRecord* rec = book.find(app);
    return rec ? rec->files : std::vector<std::string>{};
}
}   // namespace

std::string remove_placed(uint64_t title_id)
{
    // With its update and add-ons placed beside it; a Switch 2 Edition is one of its own.
    std::vector<uint64_t> ids{ title_id };
    if (!library::is_edition(title_id))
        for (const auto& [other, version] : placed())
            if (other != title_id && !library::is_edition(other) && library::base_of(other) == title_id) ids.push_back(other);
    std::string first;
    for (const uint64_t one : ids) {
        char id[17];
        std::snprintf(id, sizeof id, "%016llX", (unsigned long long)one);
        std::string why;
        const auto  left = lantern_app::remove_placed(download_job::placed_book_file(), paths::sd_root(), id, &why);
        klog::info("library", "placed game {} removed: {} file(s) left, {}", id, left.size(), why.empty() ? "ok" : why);
        if (why.empty() && !left.empty()) why = "some files could not be removed";
        if (first.empty()) first = why;
    }
    return first;
}

namespace
{
// What the console has, and what was placed under /Games/ for a launcher: both count as "there".
std::shared_ptr<const Installed> there()
{
    auto merged = std::make_shared<Installed>(*installed());
    for (const auto& [id, version] : placed()) {
        auto& v = (*merged)[id];
        v = std::max(v, version);
    }
    return merged;
}

// What `have` lacks of a game: the base game, its newest update (when newer than the one installed), its add-ons.
struct Lacking
{
    std::vector<size_t> all, dlcs;
    bool                latest = false;   // the newest update is one of them
};

Lacking lacking(const library::Title& t, const library::Catalog& catalog, const Installed& have)
{
    Lacking out;
    const library::TitleState st = library::state_of(t, catalog, have);
    // The game itself: its Switch 2 Edition on a Switch 2 when the server has it, the user can still ask for the other.
    if (const long game = library::game_item(t); game >= 0 && !st.base) out.all.push_back((size_t)game);
    const long latest = library::latest_update(t);
    out.latest = latest >= 0 && !library::is_installed(catalog.items[(size_t)latest], have) && (!st.base || st.update_available);
    if (out.latest) out.all.push_back((size_t)latest);
    for (size_t i : t.dlcs)
        if (!library::is_installed(catalog.items[i], have)) out.dlcs.push_back(i);
    out.all.insert(out.all.end(), out.dlcs.begin(), out.dlcs.end());
    return out;
}
}   // namespace

std::vector<size_t> missing_of(const Loaded& data, size_t index)
{
    if (index >= data.titles.size()) return {};
    return lacking(data.titles[index], data.fetch.catalog, *there()).all;
}

uint64_t size_of(const Loaded& data, const std::vector<size_t>& items)
{
    uint64_t n = 0;
    for (size_t i : items) n += data.fetch.catalog.items[i].size;
    return n;
}

void take(const Loaded& data, const std::vector<size_t>& items, bool said)
{
    klog::info("library", "action chosen: install {} item(s)", items.size());
    const size_t nups = std::ranges::count_if(items, [&](size_t i) { return data.fetch.catalog.items[i].placed(); });
    const auto [added, asked, other_console] = install(data, items);
    if (added && said) return;
    if (added) {
        // The game's name when they are all of one; the page or the button says how many
        const auto one = std::ranges::find_if(data.titles, [&](const library::Title& t) {
            return std::ranges::all_of(items, [&](size_t i) {
                return library::is_game_item(t, i) || std::ranges::contains(t.updates, i) || std::ranges::contains(t.dlcs, i);
            });
        });
        ui::notify(one == data.titles.end() ? aurore::getStr("pulka/downloads/added", added) : aurore::getStr("pulka/downloads/added_game", one->name));
    } else if (asked) return;   // a dialog says why
    else if (other_console) ui::notify("pulka/library/edition_elsewhere"_i18n);
    else if (!sys_capable(SysCap_Installer) && nups < items.size()) ui::notify("pulka/library/install_unavailable"_i18n);
    else if (!items.empty()) ui::notify("pulka/downloads/already"_i18n);
}

GameLines game_lines(const std::shared_ptr<const Loaded>& data, size_t index, const std::vector<ui::Choice>& more)
{
    GameLines out;
    if (!data || index >= data->titles.size()) {
        klog::warn("library", "game_lines: no such title (index {})", index);
        return out;
    }
    const library::Title&             t = data->titles[index];
    const std::vector<library::Item>& items = data->fetch.catalog.items;
    using Choice = ui::Choice;
    const std::shared_ptr<const Installed> have = there();
    auto       add = [data](const std::vector<size_t>& chosen) { return [data, chosen]() { take(*data, chosen); }; };
    const library::TitleState st = library::state_of(t, data->fetch.catalog, *have);
    // Its line's end: its size, or that the console has it.
    auto line = [&](std::vector<Choice>& to, size_t i, const char* icon, const std::string& label) {
        const bool has = library::is_installed(items[i], *have);
        // What is placed goes to Games, never installed; one the console has installed says so.
        const bool        in_games = items[i].placed() && !(has && library::is_installed(items[i], *installed()));
        const std::string end = !has ? size_text(items[i].size) : in_games ? "pulka/library/placed"_i18n : "pulka/library/installed"_i18n;
        to.emplace_back(label, add({ i }), in_games ? "folder" : icon, end, "", has ? Choice::Tone::ON : Choice::Tone::PLAIN);
        return has;
    };

    // Everything at once, what the console does not have of it.
    const Lacking              lack = lacking(t, data->fetch.catalog, *have);
    const std::vector<size_t>& missing = lack.all;
    const std::vector<size_t>& dlcs_missing = lack.dlcs;
    const long                 latest = library::latest_update(t);
    if (missing.size() > 1 || (st.base && !missing.empty()))
        out.main.emplace_back(st.base ? "pulka/library/install_missing"_i18n : "pulka/library/install_all"_i18n,
                              add(missing), "download", size_text(size_of(*data, missing)));
    // The game itself. A Switch 2 chooses between the first Switch game and its Switch 2 Edition when the server
    // has both; a Switch 1 is shown the first one alone.
    const long edition = library::edition_item(t);
    if (t.base >= 0) line(out.main, (size_t)t.base, "gamepad", game_text(t, (size_t)t.base));
    if (edition >= 0) line(out.main, (size_t)edition, "gamepad", game_text(t, (size_t)edition));
    const long game = library::game_item(t);
    if (game >= 0) out.base_size = items[(size_t)game].size;
    klog::verbose("library", "game lines {:016X}: base {}, edition {} ({}), installed edition {}", t.id, t.base >= 0, t.edition >= 0,
                  library::console_switch2() ? "offered" : "not offered", st.edition);

    // Its updates: the newest at once when the console has an older one.
    if (lack.latest && st.base)
        out.updates.emplace_back("pulka/game/install_latest"_i18n, add({ (size_t)latest }), "download",
                                 size_text(items[(size_t)latest].size));
    for (size_t i : t.updates) {
        // Its number (the version's high half) before the version itself.
        std::string label = aurore::getStr("pulka/game/update_line", items[i].version >> 16, items[i].version);
        if (!items[i].version_name.empty()) label += " · " + items[i].version_name;
        line(out.updates, i, "refresh", label);
        out.updates_size += items[i].size;
    }
    out.update_count = t.updates.size();
    if (latest >= 0) {
        out.latest_version = items[(size_t)latest].version;
        out.latest_version_name = items[(size_t)latest].version_name;
    }
    if (game >= 0) out.installed_size = items[(size_t)game].installed_size;

    // Its add-ons: the missing ones at once, when there are several.
    if (dlcs_missing.size() > 1)
        out.dlcs.emplace_back("pulka/game/install_missing_dlcs"_i18n, add(dlcs_missing), "download",
                              size_text(size_of(*data, dlcs_missing)));
    for (size_t i : t.dlcs) {
        if (line(out.dlcs, i, "plus", library::clean_name(items[i].name))) out.dlcs_installed++;
        out.dlcs_size += items[i].size;
    }
    out.dlc_count = t.dlcs.size();

    out.more = more;
    std::string unread;   // the formats placed that no launcher on the card reads
    // What was placed in Games for a launcher can be taken out again (the launcher's own saves stay).
    // Its Switch 2 Edition first when both were placed: the other one is offered once that is gone.
    // An update or add-on placed without its base game is taken out here too.
    const auto done = placed();
    const auto alone = [&]() {
        return std::ranges::any_of(done, [&](const auto& other) {
            return !library::is_edition(other.first) && library::base_of(other.first) == t.id;
        });
    };
    if (library::has_game(done, t.id) || alone()) {
        const uint64_t placed_edition = library::installed_edition(done, t.id);
        const uint64_t id = placed_edition ? placed_edition : t.id;
        const std::string name = t.name;
        const std::vector<lantern_app::Launcher> launchers = lantern_app::installed_launchers(paths::sd_root());
        std::vector<std::string>                 files = placed_files(id);
        if (files.empty() && !library::is_edition(id))
            for (const auto& [other, version] : done)
                if (!library::is_edition(other) && library::base_of(other) == id)
                    for (std::string& f : placed_files(other)) files.push_back(std::move(f));
        if (!launchers.empty() && lantern_app::launchers_taking(launchers, files).empty()) unread = formats_of(files);
        if (launcher::can_launch() && !launchers.empty())
            out.more.emplace_back("pulka/library/open_in"_i18n, [name, files]() { open_in_flow::open(name, files); }, "bolt");
        out.more.emplace_back("pulka/library/remove_placed"_i18n, [id, name]() {
            if (ui::refuse_read_only()) return;
            ui::confirm_danger(aurore::getStr("pulka/library/remove_placed_body", name), "pulka/library/remove_placed_yes"_i18n,
                        [id]() {
                            const std::string why = remove_placed(id);
                            if (!why.empty()) ui::error("pulka/library/remove_placed_failed"_i18n, why);
                            else ui::notify("pulka/library/remove_placed_done"_i18n);
                        });
        }, "trash", "", "", Choice::Tone::DANGER);
    }
    out.installed = st.base;
    out.installed_version = st.base ? st.version : 0;
    // Where it stands: installed (and a newer update to get), then its size. Its id is in Details.
    if (st.base && !library::has_game(*installed(), t.id) && library::has_game(placed(), t.id)) {
        // Only placed in Games for a launcher: not on the console.
        out.facts = "pulka/library/placed"_i18n + " · " + size_text(t.size);
        if (!unread.empty()) out.facts += " · " + aurore::getStr("pulka/game/no_launcher_reads", unread);
    } else if (st.base) {
        const std::string version = installed_flow::version_of(t.id);
        out.facts = version.empty() ? "pulka/library/installed"_i18n : aurore::getStr("pulka/library/installed_version", version);
        if (out.latest_version > st.version) out.facts += " · " + "pulka/library/update_available"_i18n;
        out.facts += " · " + size_text(t.size);
    } else {
        out.facts = size_text(t.size);
        // What it takes once installed, when the server knows (the package is smaller when compressed).
        if (out.installed_size > t.size) out.facts += " · " + aurore::getStr("pulka/game/installed_size", size_text(out.installed_size));
    }
    // Installed from a package rebuilt for the console's own compression: Nintendo's updates do not go over it.
    if (st.rebuilt) out.facts += " · " + aurore::getStr("pulka/game/rebuilt");
    klog::debug("library",
                "game_lines {:016X}: installed {}, {} missing, {} update(s), {} add-on(s) ({} installed), rebuilt {}", t.id,
                st.base, missing.size(), out.update_count, out.dlc_count, out.dlcs_installed, st.rebuilt);
    return out;
}

}   // namespace library_flow
