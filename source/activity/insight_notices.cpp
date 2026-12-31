// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/insight_notices.hpp"

#include <algorithm>
#include <ctime>
#include <format>
#include <set>
#include <string>
#include <vector>

#include <aurore.hpp>

#include "action/account_flow.hpp"
#include "action/changes_flow.hpp"
#include "action/dev_build_flow.hpp"
#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/library_flow.hpp"
#include "action/notices.hpp"
#include "action/pairing_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/sent_games_flow.hpp"
#include "action/wish_sync_flow.hpp"
#include "action/wishlist.hpp"
#include "action/server_backup_flow.hpp"
#include "activity/storage_activity.hpp"
#include "activity/tabs.hpp"
#include "kit_text.hpp"
#include "library/news.hpp"
#include "library/release_watch.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "tab/library_tab.hpp"
#include "ui/ui.hpp"
#include "view/game_parts.hpp"

using namespace aurore::literals;

namespace insight_notices
{

namespace
{
std::set<std::string> s_wished;   // the wishlist's entries set, to clear those gone
std::set<std::string> s_out;      // the releases told (library/release_watch), to clear those gone
std::set<std::string> s_atlas;    // the last run's new games and trends said, to clear the older

// The games told new or trending once (library/news), read at the first
// publish; news.json of a newer build is kept in memory only.
library::TellBook s_told;
bool              s_told_read = false, s_told_newer = false;

// The wished games' releases told once (library/release_watch), read at the
// first publish; releases.json of a newer build is kept in memory only.
library::ReleaseWatch s_releases;
bool                  s_releases_read = false, s_releases_newer = false;

std::string releases_file() { return paths::data_dir() + "/releases.json"; }

void read_releases()
{
    if (s_releases_read) return;
    s_releases_read = true;
    std::string text;
    if (!paths::read_file(releases_file(), text) || text.empty()) {
        klog::debug("notices", "releases.json absent or empty: nothing told yet");
        return;
    }
    if (library::ReleaseWatch::newer(text)) {
        aurore::Logger::warning("notices: {} is from a newer Pulka, left as it is", releases_file());
        s_releases_newer = true;
    } else if (!s_releases.from_json(text)) {
        aurore::Logger::warning("notices: {} not read", releases_file());
    }
}

// Today as YYYYMMDD, by the console's clock.
uint32_t today()
{
    const std::time_t t = (std::time_t)dev_build_flow::now();
    std::tm           local{};
    localtime_r(&t, &local);
    return (uint32_t)((local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday);
}

// The wished games that came out, told once each however many days later, as
// lantern-bridge tells them: in the bell while SHOWN_DAYS last and the console
// has not the game.
void publish_releases(const insights::Snapshot& s)
{
    std::set<std::string> out;
    // A wish list of a newer build reads as empty: nothing is forgotten for it.
    if (!wishlist::newer()) {
        read_releases();
        const auto wished_of = [&s](uint64_t id) -> const insights::Wished* {
            const auto it = std::ranges::find(s.wished, id, &insights::Wished::id);
            return it == s.wished.end() ? nullptr : &*it;
        };
        std::vector<library::ReleaseWatch::Wished> list;
        for (const uint64_t id : wishlist::games()) {
            const auto release = game_parts::release_of(id);
            const auto known = wished_of(id);
            list.push_back({ id, release ? release->day : 0, known && known->installed });
        }
        const uint32_t now = today();
        if (s_releases.look(list, now) && !s_releases_newer) ui::save_later("releases", releases_file(), s_releases.to_json());
        for (const auto& game : list) {
            const uint32_t day = s_releases.telling(game.id, now);
            const auto     w = wished_of(game.id);
            if (!day || game.installed || !w) continue;
            const std::string     id = std::format("out.{:016x}", game.id);
            const auto            release = game_parts::release_of(game.id);
            const std::string     url = release ? release->url : "";
            std::function<void()> open;
            std::string           label;
            if (const auto data = w->found.data) {
                open = [data, index = w->found.index]() { game_page::open(data, index); };
                label = "pulka/notices/see"_i18n;
            } else if (!url.empty()) {
                open = [name = w->name, url]() { game_parts::show_link(name, url); };
                label = "pulka/game/eshop"_i18n;
            }
            out.insert(id);
            notices::set(id, notices::Level::Info, aurore::getStr("pulka/notices/out", w->name),
                         aurore::getStr("pulka/notices/out_on", game_parts::release_period({ .day = day, .url = {} })), label, open, std::to_string(day));
        }
    }
    for (const std::string& id : s_out)
        if (!out.contains(id)) {
            klog::verbose("notices", "out notice {} cleared", id);
            notices::clear(id);
        }
    s_out = out;
    klog::debug("notices", "{} release notice(s)", out.size());
}

std::string told_file() { return paths::data_dir() + "/news.json"; }

void read_told()
{
    if (s_told_read) return;
    s_told_read = true;
    std::string text;
    if (!paths::read_file(told_file(), text) || text.empty()) {
        klog::debug("notices", "news.json absent or empty: nothing told yet");
        return;
    }
    klog::debug("notices", "news.json read: {} byte(s)", text.size());
    if (library::TellBook::newer(text)) {
        aurore::Logger::warning("notices: {} is from a newer Pulka, left as it is", told_file());
        s_told_newer = true;
    } else if (!s_told.from_json(text)) {
        aurore::Logger::warning("notices: {} not read", told_file());
    }
}

// "Ember Vale, Turbo Kart, Ink Squad…": the first names of a list.
template <typename List, typename Name>
std::string names(const List& list, Name name)
{
    std::string out;
    size_t      n = 0;
    for (const auto& item : list) {
        if (n == 3) return out + "…";
        out += (n++ ? ", " : "") + name(item);
    }
    return out;
}

// What an entry about these games is about, whatever its words, the order of the
// list and the language (notices::set's `print`): marked as read, it comes back
// for other games only.
template <typename List, typename Of>
std::string print_of(const List& list, Of of)
{
    std::set<std::string> parts;
    for (const auto& item : list) parts.insert(of(item));
    std::string out;
    for (const std::string& part : parts) out += part + ";";
    return out;
}

// `one` for 1, else `many` with the count.
std::string count_text(size_t n, const char* one, const char* many)
{
    return n == 1 ? aurore::getStr(one) : aurore::getStr(many, n);
}

void library_with(library::Filter::State state)
{
    LibraryTab::preset(state);
    ui::open_tab(tabs::library);
}
}   // namespace

void publish(const insights::Snapshot& s)
{
    const std::string see = "pulka/notices/see"_i18n;
    klog::debug("notices", "publishing: {} update(s), {} DLC(s), {} added, {} wished, {} missing", s.updates, s.dlcs, s.added.size(),
                s.wished.size(), s.missing.size());

    // The updates to get: all at once, the most played game's first.
    if (s.updates) {
        std::vector<insights::Pick> with;
        const auto installed = library_flow::installed();
        for (const insights::Pick& p : s.to_get)
            if (library::state_of(p.title(), p.data->fetch.catalog, *installed).update_available) with.push_back(p);
        klog::debug("notices", "updates notice: {} to get, {} with an update to run", s.updates, with.size());
        notices::set("updates", notices::Level::Action,
                     count_text(s.updates, "pulka/notices/updates_one", "pulka/notices/updates"),
                     names(with, [](const insights::Pick& p) { return p.title().name; }), "pulka/home/update_all"_i18n,
                     []() { insights::update_all(); });
    } else {
        notices::clear("updates");
    }
    if (s.dlcs) {
        klog::debug("notices", "DLC notice: {} missing", s.dlcs);
        notices::set("dlcs", notices::Level::Action, count_text(s.dlcs, "pulka/notices/dlcs_one", "pulka/notices/dlcs"), "",
                     see, []() { library_with(library::Filter::State::DlcsMissing); });
    } else
        notices::clear("dlcs");

    // The games new on the servers: Home shows them.
    if (!s.added.empty()) {
        klog::debug("notices", "new games notice: {} added", s.added.size());
        notices::set("new_games", notices::Level::Info,
                     count_text(s.added.size(), "pulka/notices/new_games_one", "pulka/notices/new_games"),
                     names(s.added, [](const insights::Pick& p) { return p.title().name; }), see,
                     []() { ui::open_tab(tabs::home); },
                     print_of(s.added, [](const insights::Pick& p) {
                         return p.title().id ? std::format("{:016x}", p.title().id) : p.title().name;   // no id: its name
                     }));
    } else
        notices::clear("new_games");

    // The wishlist's games a server has, the console not.
    std::set<std::string> wished;
    for (const insights::Wished& w : s.wished) {
        if (!w.found.data || w.installed) continue;
        const std::string id = std::format("wish.{:016x}", w.id);
        wished.insert(id);
        const auto   data = w.found.data;
        const size_t index = w.found.index;
        klog::verbose("notices", "wished {:016X} is on a server, not installed", w.id);
        // One notice, whoever has it
        std::string servers;
        for (const auto& l : library_flow::servers_of(data, index)) servers += (servers.empty() ? "" : ", ") + l->server.name;
        notices::set(id, notices::Level::Action, aurore::getStr("pulka/notices/wished", w.name, servers),
                     "pulka/notices/wished_detail"_i18n, see, [data, index]() { game_page::open(data, index); });
    }
    for (const std::string& id : s_wished)
        if (!wished.contains(id)) {
            klog::verbose("notices", "wishlist notice {} cleared", id);
            notices::clear(id);
        }
    s_wished = wished;
    klog::debug("notices", "{} wishlist notice(s)", wished.size());

    publish_releases(s);

    const auto     changes = changes_flow::book();
    const uint32_t run_day = changes->day_number();
    // Beyond the wishlist (library/news): the games new on the Switch of a
    // series the console's or the wishlist's games are of, or much like one
    // of them; the wishlist's games, and those of the console's series, read
    // much more lately. Each game told once, while its run is the last one.
    std::set<std::string> atlas;
    if (run_day) {
        read_told();
        std::vector<uint64_t> wished_ids;
        for (const insights::Wished& w : s.wished) wished_ids.push_back(w.id);
        bool changed = s_told.forget_older(run_day);
        for (const library::News& n : library::news_of(*changes, *popular_flow::signals(), *popular_flow::similar(),
                                                       *popular_flow::editions(), s.owned, wished_ids, s_told)) {
            const bool        fresh = n.kind == library::NewsKind::New;
            const std::string id = std::format("{}.{:016x}.{}", fresh ? "atlas_new" : "trend", n.id, run_day);
            klog::verbose("notices", "{} {:016X}, why {}", fresh ? "new game" : "trend", n.id, (int)n.why);
            atlas.insert(id);
            changed |= s_told.note(n.kind, n.id, run_day);
            const std::string     name = insights::name_of(n.id);
            const insights::Pick  found = insights::found_of(n.id);
            std::function<void()> open;
            if (found.data) open = [data = found.data, index = found.index]() { game_page::open(data, index); };
            std::string title, detail;
            if (fresh) {
                title = aurore::getStr("pulka/notices/atlas_new", name);
                detail = n.why == library::News::Why::Alike ? aurore::getStr("pulka/notices/atlas_new_like", insights::name_of(n.like))
                                                            : aurore::getStr("pulka/notices/atlas_new_series", n.series);
            } else {
                title = aurore::getStr("pulka/notices/trend", name);
                detail = n.why == library::News::Why::Wished ? aurore::getStr("pulka/notices/trend_detail", n.now)
                                                             : aurore::getStr("pulka/notices/trend_series", n.series, n.now);
            }
            notices::set(id, notices::Level::Info, title, detail, found.data ? see : "", open, std::to_string(run_day));
        }
        klog::debug("notices", "atlas news: {} notice(s), told book changed {}, newer {}", atlas.size(), changed, s_told_newer);
        if (changed && !s_told_newer) ui::save_later("news", told_file(), s_told.to_json());
    }
    for (const std::string& id : s_atlas)
        if (!atlas.contains(id)) {
            klog::verbose("notices", "atlas notice {} cleared", id);
            notices::clear(id);
        }
    s_atlas = atlas;

    // The updates no server has yet: for information.
    if (!s.missing.empty()) {
        klog::debug("notices", "missing updates notice: {}", s.missing.size());
        notices::set("missing_updates", notices::Level::Info,
                     count_text(s.missing.size(), "pulka/notices/missing_one", "pulka/notices/missing"),
                     names(s.missing, [](const insights::Missing& m) { return m.name; }), "", nullptr,
                     print_of(s.missing, [](const insights::Missing& m) { return std::format("{:016x}.{}", m.id, m.newest); }));
    } else
        notices::clear("missing_updates");

    // A server with an account, backups, messages or games to send this console signed in too
    // early for: for information, once a server. Its access works as before.
    for (const lantern_kit::Server& server : lantern_kit::load_servers()) {
        const auto l = library_flow::loaded(server.id);
        if (!l || server.uid.empty()) continue;
        // One sign-in gives them all: the first of them that is missing says so.
        std::string title, detail, print = server.uid;
        if (l->fetch.account_again) {
            title  = aurore::getStr("pulka/notices/account_again", server.name);
            detail = "pulka/notices/account_again_detail"_i18n;
        } else if (server_backup_flow::again(server)) {
            title  = aurore::getStr("pulka/notices/backups_again", server.name);
            detail = "pulka/notices/backups_again_detail"_i18n;
            print += ":backups";
        } else if (l->fetch.messages_again) {
            title  = aurore::getStr("pulka/notices/messages_again", server.name);
            detail = "pulka/notices/messages_again_detail"_i18n;
            print += ":messages";
        } else if (sent_games_flow::again(server)) {
            title  = aurore::getStr("pulka/notices/sent_again", server.name);
            detail = "pulka/notices/sent_again_detail"_i18n;
            print += ":sent";
        } else if (wish_sync_flow::again(server)) {
            title  = aurore::getStr("pulka/notices/wishes_again", server.name);
            detail = "pulka/notices/wishes_again_detail"_i18n;
            print += ":wishes";
        }
        notices::toggle_or_resolve(true, !title.empty(), std::string(pairing_flow::ACCOUNT_NOTICE) + server.id, notices::Level::Info, title,
                                   detail, kit_text::str("account/again"), [server]() { account_flow::sign_in_again(server); }, print);
    }

    // The SD card nearly full: ignored or not, over once there is room again.
    if (insights::nearly_full(s.space)) {
        klog::warn("notices", "SD card nearly full: {} free of {} byte(s)", s.space.free, s.space.total);
        notices::set("storage", notices::Level::Action, "pulka/notices/storage"_i18n,
                     aurore::getStr("pulka/storage/free_of", library_flow::size_text(s.space.free),
                                  library_flow::size_text(s.space.total)),
                     "pulka/notices/make_room"_i18n, []() { StorageActivity::open(); });
    } else if (s.space.known)
        notices::resolved("storage");
    else
        notices::clear("storage");

    // The downloads: installed (until the list is cleared), failed.
    size_t done = 0, failed = 0;
    for (const download::Job& j : download_flow::jobs()) {
        done += j.state == download::State::Done;
        failed += j.state == download::State::Failed && j.retry_at <= 0;   // else Pulka tries it again by itself
    }
    klog::debug("notices", "downloads: {} done, {} failed", done, failed);
    const auto downloads = []() { ui::open_tab(tabs::downloads); };
    if (done)
        notices::set("downloads_done", notices::Level::Info,
                     count_text(done, "pulka/notices/downloads_done_one", "pulka/notices/downloads_done"), "", see,
                     downloads, std::to_string(done));
    else
        notices::resolved("downloads_done");   // the next ones are told, be they as many
    if (failed)
        notices::set("downloads_failed", notices::Level::Action,
                     count_text(failed, "pulka/notices/downloads_failed_one", "pulka/notices/downloads_failed"), "",
                     see, downloads);
    else
        notices::clear("downloads_failed");
}

}   // namespace insight_notices
