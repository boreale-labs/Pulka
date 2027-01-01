// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/server_sharing_flow.hpp"
#include "action/server_backup_flow.hpp"
#include "core/sys_platform.h"

#include <aurore.hpp>
#include <algorithm>
#include <aurore/cadran/ui/live_prefs.hpp>
#include <ctime>
#include <memory>
#include <string>
#include <utility>

#include "action/app_backup_flow.hpp"
#include "action/library_flow.hpp"
#include "action/log_prefs_flow.hpp"
#include "action/not_interested.hpp"
#include "action/notices.hpp"
#include "action/popular_flow.hpp"
#include "action/registry_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/screen_flow.hpp"
#include "action/wishlist.hpp"
#include "app.hpp"
#include "bl_app.h"
#include "kit_text.hpp"
#include "lantern_kit/backup_choice.hpp"
#include "ui/ui.hpp"
#include "ui/wait_ui.hpp"
#include "util/config.hpp"
#include "util/keep_awake.hpp"
#include "util/klog.hpp"
#include "util/own_backup.hpp"

using namespace aurore::literals;

namespace server_backup_flow
{

namespace
{
// Part of what each backup is encrypted with: never changed.
constexpr const char* HOMEBREW = "dev.boreale.pulka";

// Off the UI thread. Only what the person wants in it is read, and a part of
// it that cannot be read stops the backup: ten short ones would drop the whole ones.
bool make(app_backup_flow::Made* made, std::string* why)
{
    keep_awake::Guard awake("server backup");
    struct Now
    {
        bool             read = true, newer = false;
        own_backup::Held held;
    };
    const auto now = ui::from_ui<std::shared_ptr<Now>>([parts = made->parts]() {
        auto       n      = std::make_shared<Now>();
        const auto wanted = [&parts](const char* id) { return std::ranges::contains(parts, id); };
        if (wanted(own_backup::PART_SETTINGS)) {
            config::Snapshot files;
            n->newer       = !config::snapshot(files);
            n->held.shared = files.shared;
        }
        // A list of a newer Pulka, or one the card did not give: nothing goes in its place.
        if (wanted(own_backup::PART_WISHLIST)) {
            n->newer         = n->newer || wishlist::newer();
            n->read          = n->read && !wishlist::unread();
            n->held.wishlist = wishlist::games();
            n->held.switch2  = sys_platform_get_is_switch2();
        }
        if (wanted(own_backup::PART_PUT_AWAY)) {
            n->newer         = n->newer || not_interested::newer();
            n->read          = n->read && !not_interested::unread();
            n->held.put_away = not_interested::games();
        }
        return n;
    });
    if (!now) {
        *why = "Pulka is closing";
        return false;
    }
    if (!(*now)->read || (*now)->newer) {
        *why = (*now)->newer ? "pulka/backup/newer_files"_i18n : kit_text::str("backup/not_read");
        klog::warn("backup", "own backup not made: a file here is a newer Pulka's, or not readable");
        return false;
    }
    const std::time_t t = std::time(nullptr);
    std::tm           at{};
    localtime_r(&t, &at);
    made->content = own_backup::make(at, app::version(), (*now)->held, &made->print, &made->parts);
    return !made->content.empty();
}

// What the screens are made of: changed, they are made again.
struct Look
{
    std::string              language, text_size, density;
    std::vector<std::string> hidden_tabs;
    bool                     operator==(const Look&) const = default;
};
Look look_now()
{
    const auto& l = config::get().look;
    return { l.language, l.text_size, l.density, config::get().hidden_tabs };
}

// What a backup holds, named for the screen. Any thread.
std::vector<app_backup::Item> contents(const std::string& content)
{
    std::vector<app_backup::Item> out;
    for (const own_backup::Part& part : own_backup::parts(content)) {
        std::string name;
        if (part.entry == own_backup::SETTINGS)
            name = aurore::getStr("pulka/backup/settings");
        else
            name = aurore::getStr(part.entry == own_backup::WISHLIST ? "pulka/backup/wishlist" : "pulka/backup/put_away", part.games);
        out.push_back({ name, part.size });
    }
    return out;
}

// On the UI thread: "" once all the backup has is in place; a part it does not
// have is left as it is here. The settings first, the only part that can be
// refused; the two lists are written with the rest of what Pulka saves.
std::string put_back(const own_backup::Contents& from, size_t* left_out)
{
    // Only what the backup has is written, and only that stops it.
    if ((from.wishlist && wishlist::newer()) || (from.put_away && not_interested::newer())) return "pulka/backup/newer_files"_i18n;
    size_t changes = 0;
    if (!from.settings.empty()) {
        config::Snapshot files;
        if (!config::snapshot(files)) return "pulka/backup/newer_files"_i18n;
        files.shared = own_backup::settings_into(files.shared, from.settings, sys_platform_get_is_switch2(), &changes, left_out);
        if (files.shared.empty()) return kit_text::str("backup/damaged");
        if (!config::write(files)) return "pulka/backup/not_written"_i18n;
        config::load();
    }
    if (from.wishlist) wishlist::replace(*from.wishlist);
    if (from.put_away) not_interested::replace(*from.put_away);
    klog::info("backup", "restored: {} setting(s) changed, lists put back: {} wished for, {} put away", changes,
               from.wishlist ? "yes" : "no", from.put_away ? "yes" : "no");
    return "";
}

// The settings read again are what the screens and the flows go by.
void follow_settings(const Look& before)
{
    ui::save_prefs();   // the look the other homebrews share too
    live_prefs::apply_theme();
    log_prefs_flow::apply();
    registry_flow::write(app::build(BL_APP_VERSION_MAX), config::get().link_publish ? 1 : 0);
    screen_flow::changed();
    if (config::get().popular_online) popular_flow::refresh();
    const Look now = look_now();
    klog::debug("backup", "settings taken over, screens made again: {}", now != before);
    if (now == before) return ui::refresh_shown_tab();
    live_prefs::apply_density();
    live_prefs::language_changed();
}
}   // namespace

app_backup_flow::App app_of(account_flow::Changed changed)
{
    app_backup_flow::App app;
    app.homebrew = HOMEBREW;
    app.what     = "pulka/backup/what"_i18n;
    app.make     = make;
    app.parts    = {
        { own_backup::PART_SETTINGS, "pulka/backup/part_settings"_i18n, "settings" },
        { own_backup::PART_WISHLIST, "pulka/backup/part_wishlist"_i18n, "heart" },
        { own_backup::PART_PUT_AWAY, "pulka/backup/part_put_away"_i18n, "eye" },
    };
    app.contents = contents;
    app.parts_of = own_backup::parts_of;
    auto before  = std::make_shared<Look>();
    auto left    = std::make_shared<size_t>(0);   // settings of one console model, not put back
    app.restore  = [before, left](const std::string& content, std::string* why) {
        own_backup::Contents from;
        if (const auto st = own_backup::read(content, &from); st != backup_pack::Status::Ok) {
            *why = st == backup_pack::Status::Newer ? "pulka/backup/newer"_i18n : kit_text::str("backup/damaged");
            klog::warn("backup", "a backup received is refused: status {}", (int)st);
            return false;
        }
        ui::settle_writes();   // nothing chosen before is written over what comes back
        const auto said = ui::from_ui<std::string>([from, before, left]() {
            *before = look_now();
            *left   = 0;
            return put_back(from, left.get());
        });
        *why = said ? *said : "Pulka is closing";
        if (!why->empty()) klog::error("backup", "not restored: {}", *why);
        return why->empty();
    };
    app.restored = [before, left]() {
        follow_settings(*before);
        if (*left) {
            klog::info("backup", "said: {} setting(s) of one console model left as they are", *left);
            ui::info("pulka/backup/other_model"_i18n);
        }
    };
    // Pulka's own way in: not while a download reads from it, and its catalogue read again after.
    app.sign_in_again = [changed](const lantern_kit::Server& server, std::function<void()> done) {
        account_flow::sign_in_again(server, changed, std::move(done));
    };
    return app;
}
void start()
{
    const std::string agreed = lantern_kit::load_choice().server;
    if (agreed.empty()) return klog::verbose("backup", "of the day: no server agreed to");
    for (const lantern_kit::Server& server : lantern_kit::load_servers()) {
        if (server.uid != agreed) continue;
        if (server_sharing_flow::left_alone(server)) return klog::info("backup", "of the day: not made, what its server requires is not agreed to");
        app_backup_flow::start_daily(server, app_of(), { kit_text::str("backup/title"), [server]() { open(server); } },
                                     []() { ui::refresh_shown_tab(); });
        return;
    }
    klog::debug("backup", "of the day: the server agreed to is no longer one of Pulka's");
}

bool offered_by(const lantern_kit::Server& server)
{
    if (server.uid.empty()) return false;
    if (const auto l = library_flow::loaded(server.id); l && l->fetch.status == lantern_kit::Status::Ok)
        return app_backup::shown(l->fetch.app_backups);
    return lantern_kit::load_choice().server == server.uid;
}

bool again(const lantern_kit::Server& server)
{
    const auto l = library_flow::loaded(server.id);
    return l && !server.uid.empty() && l->fetch.app_backups == app_backup::Offer::PAIR_AGAIN;
}

std::vector<lantern_kit::Server> offering()
{
    std::vector<lantern_kit::Server> out = lantern_kit::load_servers();
    std::erase_if(out, [](const lantern_kit::Server& s) { return !offered_by(s); });
    klog::verbose("backup", "{} server(s) offer encrypted backups", out.size());
    return out;
}

int64_t last()
{
    return lantern_kit::load_choice().sent;
}

void open(const lantern_kit::Server& server, account_flow::Changed changed)
{
    klog::info("backup", "encrypted backups opened");
    app_backup_flow::open(server, app_of(std::move(changed)));
}

void choose()
{
    const std::vector<lantern_kit::Server> servers = offering();
    if (servers.empty()) return;
    if (servers.size() == 1) return open(servers.front());
    std::vector<ui::Choice> lines;
    for (const lantern_kit::Server& s : servers) lines.emplace_back(s.name, [s]() { open(s); }, "server");
    safe_sheet::open(kit_text::str("backup/title"), lines);
}

}   // namespace server_backup_flow
