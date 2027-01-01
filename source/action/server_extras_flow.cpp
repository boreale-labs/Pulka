// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/server_extras_flow.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <format>
#include <aurore.hpp>
#include <cstdio>
#include <mutex>
#include <map>
#include <set>
#include <utility>

#include "action/game_page.hpp"
#include "action/installed_flow.hpp"
#include "action/library_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/titledb_flow.hpp"
#include "core/saves.h"
#include "action/save_restore_flow.hpp"
#include "action/save_sync_flow.hpp"
#include "action/services_flow.hpp"
#include "lantern_app/services.hpp"
#include "lantern_kit/servers.hpp"
#include "library/catalog.hpp"
#include "library/installed.hpp"
#include "library/server_reason.hpp"
#include "library/services.hpp"
#include "library/titles.hpp"
#include "saves/archive.hpp"
#include "saves/local_backups.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/number.hpp"
#include "util/paths.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;

namespace server_extras_flow
{
namespace
{
using Loaded = std::shared_ptr<const library_flow::Loaded>;
using Choice = ui::Choice;

long ms_since(std::chrono::steady_clock::time_point t0)
{
    return (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
}

// A game's name: the catalogue's, the title databases', else `fallback`,
// else its title id.
std::string game_name(const library_flow::Loaded& l, uint64_t id, const std::string& fallback = "")
{
    for (const library::Title& t : l.titles)
        if (t.id == id && !t.name.empty()) return t.name;
    if (const auto t = titledb_flow::title(id); t && !t->name.empty()) return t->name;
    return fallback.empty() ? title_id::text(id) : fallback;
}

// The version of the game as the console runs it (its update's, else its own); 0 when it is not known.
uint32_t installed_version(uint64_t title_id)
{
    if (const auto games = installed_flow::games())
        for (const installed_flow::Game& g : *games)
            if (g.game.id == title_id && g.game.base) return library::running_version(g.game);
    return 0;
}

// A dialog while something runs in the background: its line below says how
// far it got; a Cancel button when it may be stopped.
struct Busy
{
    aurore::Dialog*                      dialog = nullptr;
    aurore::Label*                       line = nullptr;
    std::shared_ptr<std::atomic<bool>> cancel = std::make_shared<std::atomic<bool>>(false);
    int                                shown = -1;   // the percentage on its line
};

std::shared_ptr<Busy> busy(const std::string& text, bool cancellable)
{
    auto b = std::make_shared<Busy>();
    b->line = new aurore::Label();
    b->line->setHorizontalAlign(aurore::HorizontalAlign::CENTER);
    b->line->setText(" ");
    b->dialog = ui::dialog(text, b->line);
    if (cancellable) {
        auto cancel = b->cancel;
        ui::add_cancel(b->dialog, [cancel]() { *cancel = true; });
    }
    b->dialog->open();
    return b;
}

// From any thread: the line says `done` of `total` (a percentage).
void show_progress(const std::shared_ptr<Busy>& b, uint64_t done, uint64_t total)
{
    if (!total) return;
    const int pct = (int)std::min<uint64_t>(100, done * 100 / total);
    aurore::sync([b, pct, done, total]() {
        if (*b->cancel || pct == b->shown) return;
        b->shown = pct;
        b->line->setText(std::format("{} %  ·  {} / {}", pct, library_flow::size_text(done), library_flow::size_text(total)));
    });
}

// Closes the dialog; false when it was cancelled (closed already).
bool finish(const std::shared_ptr<Busy>& b)
{
    if (*b->cancel) return false;
    b->dialog->close();
    return true;
}

// ---------------------------------------------------------------- cheats

void cheat_sheet(const Loaded& l, uint64_t title_id, const std::vector<library::Cheat>& builds);

// What was asked of the server failed: its agreement leads to the screen of it, then `retry`.
void say_failed(const lantern_kit::Server& server, const std::string& title, const std::string& why, std::function<void()> retry,
                const std::string& before = "")
{
    if (server_sharing_flow::failed(server, why, std::move(retry))) return;
    ui::error(title, (before.empty() ? "" : before + "\n\n") + library_flow::reason_text(why));
}

// `chosen` installed (fetched, then written whole); `after` then.
void install_cheats(const Loaded& l, const std::vector<library::Cheat>& chosen, const std::function<void()>& after)
{
    if (ui::refuse_read_only() || chosen.empty()) {
        klog::debug("cheats", "install: nothing done (read-only refusal or {} chosen)", chosen.size());
        return;
    }
    const lantern_kit::Server link = l->server;
    klog::info("cheats", "installing {} cheat build(s)", chosen.size());
    auto                b = busy("pulka/services/cheats_installing"_i18n, false);
    ui::in_background("cheats", [b, link, chosen, after, l]() {
        size_t                 done = 0;
        std::string            why;
        const auto             t0 = std::chrono::steady_clock::now();
        for (const library::Cheat& c : chosen) {
            std::string text;
            const std::string path = library::cheat_path(paths::sd_root(), c.title_id, c.build_id);
            if (!lantern_app::fetch_cheat(link, c, &text, &why)) {
                klog::warn("cheats", "fetch of {:016X} build {} failed: {}", c.title_id, c.build_id, why);
                break;
            }
            klog::verbose("cheats", "fetched {:016X} build {}: {} bytes -> {}", c.title_id, c.build_id, text.size(), path);
            if (path.empty() || !paths::ensure_dir(path.substr(0, path.find_last_of('/'))) ||
                !paths::atomic_write(path, text, &why)) {
                if (why.empty()) why = "the SD card refused the file";
                klog::warn("cheats", "write of {:016X} build {} failed: {}", c.title_id, c.build_id, why);
                break;
            }
            done++;
            show_progress(b, done, chosen.size());
        }
        klog::debug("cheats", "install over: {} of {} written in {} ms", done, chosen.size(), ms_since(t0));
        aurore::sync([b, done, total = chosen.size(), why, after, l, chosen]() {
            finish(b);
            const std::vector<library::Cheat> left(chosen.begin() + (std::ptrdiff_t)done, chosen.end());
            if (done < total && server_sharing_flow::failed(l->server, why, [l, left, after]() { install_cheats(l, left, after); })) return;
            if (done < total) ui::error("pulka/services/cheats_failed"_i18n, library_flow::reason_text(why));
            else ui::notify(total == 1 ? "pulka/services/cheat_installed"_i18n
                                       : aurore::getStr("pulka/services/cheats_installed", total));
            if (after) after();
        });
    });
}

// A screen's worth of a build's codes, line by line: they are no reading matter.
void show_codes(const std::string& build_id, const std::string& text)
{
    std::string shown;
    size_t      at = 0, lines = 0;
    while (at < text.size() && lines < 80) {
        const size_t end = text.find('\n', at);
        shown += library::display_text(text.substr(at, end == std::string::npos ? std::string::npos : end - at), 160) + "\n";
        at = end == std::string::npos ? text.size() : end + 1;
        lines++;
    }
    if (at < text.size()) shown += "…";
    ui::info(aurore::getStr("pulka/services/build", build_id) + "\n\n" + shown);
}

void view_cheat(const Loaded& l, const library::Cheat& c)
{
    const lantern_kit::Server link = l->server;
    auto                b = busy("pulka/services/cheat_reading"_i18n, true);
    klog::debug("cheats", "view {:016X} build {}", c.title_id, c.build_id);
    ui::in_background("cheat", [b, link, c, l]() {
        std::string            text, why;
        const bool             ok = lantern_app::fetch_cheat(link, c, &text, &why);
        klog::debug("cheats", "view fetch {}: {} bytes{}", ok ? "ok" : "failed", text.size(), ok ? "" : " (" + why + ")");
        aurore::sync([b, ok, text, why, c, l]() {
            if (!finish(b)) {
                klog::debug("cheats", "view cancelled");
                return;
            }
            if (!ok) {
                say_failed(l->server, "pulka/services/cheat_failed"_i18n, why, [l, c]() { view_cheat(l, c); });
                return;
            }
            show_codes(c.build_id, text);
        });
    });
}

void remove_cheat(uint64_t title_id, const std::string& build_id, const std::function<void()>& after)
{
    if (ui::refuse_read_only()) {
        klog::debug("cheats", "remove: refused, read-only mode");
        return;
    }
    ui::confirm_danger(aurore::getStr("pulka/services/cheat_remove_body", build_id), "pulka/services/cheat_remove"_i18n,
                       [title_id, build_id, after]() {
                           const std::string path = library::cheat_path(paths::sd_root(), title_id, build_id);
                           if (path.empty() || std::remove(path.c_str()) != 0) {
                               klog::warn("cheats", "remove {:016X} build {} failed ({})", title_id, build_id, path);
                               ui::error("pulka/services/cheat_remove_failed"_i18n);
                           } else {
                               klog::info("cheats", "removed {:016X} build {}", title_id, build_id);
                               ui::notify("pulka/services/cheat_removed"_i18n);
                           }
                           if (after) after();
                       });
}

void build_sheet(const Loaded& l, uint64_t title_id, const std::vector<library::Cheat>& builds, const library::Cheat& c)
{
    const auto have = library::installed_cheats(paths::sd_root(), title_id);
    const bool installed = std::ranges::contains(have, c.build_id);
    klog::debug("cheats", "build sheet {:016X} build {}: {}", title_id, c.build_id, installed ? "on the console" : "not installed");
    auto       again = [l, title_id, builds]() { cheat_sheet(l, title_id, builds); };
    std::vector<Choice> choices;
    choices.emplace_back(installed ? "pulka/services/cheat_reinstall"_i18n : "pulka/services/cheat_install"_i18n,
                         [l, c, again]() { install_cheats(l, { c }, again); }, "download");
    choices.emplace_back("pulka/services/cheat_view"_i18n, [l, c]() { view_cheat(l, c); }, "eye");
    if (installed)
        choices.emplace_back("pulka/services/cheat_remove"_i18n,
                             [title_id, c, again]() { remove_cheat(title_id, c.build_id, again); }, "trash", "", "",
                             Choice::Tone::DANGER);
    safe_sheet::open(aurore::getStr("pulka/services/build", c.build_id), choices,
                     c.note.empty() ? game_name(*l, title_id, c.title_name) : c.note);
}

// A build the server does not have: its codes, read from the SD card, or removed.
void console_build_sheet(uint64_t title_id, const std::string& build_id, const std::string& game, const std::function<void()>& again)
{
    klog::debug("cheats", "build sheet {:016X} build {}: on the console only", title_id, build_id);
    std::vector<Choice> choices;
    choices.emplace_back("pulka/services/cheat_view"_i18n, [title_id, build_id]() {
        std::string text;
        if (paths::read_file(library::cheat_path(paths::sd_root(), title_id, build_id), text)) return show_codes(build_id, text);
        klog::warn("cheats", "codes of {:016X} build {} not read from the SD card", title_id, build_id);
        ui::error("pulka/services/cheat_failed"_i18n);
    }, "eye");
    choices.emplace_back("pulka/services/cheat_remove"_i18n, [title_id, build_id, again]() { remove_cheat(title_id, build_id, again); }, "trash", "",
                         "", Choice::Tone::DANGER);
    safe_sheet::open(aurore::getStr("pulka/services/build", build_id), choices, game);
}

// A game's builds on the server, and those the SD card has of it besides.
void cheat_sheet(const Loaded& l, uint64_t title_id, const std::vector<library::Cheat>& builds)
{
    const auto           have = library::installed_cheats(paths::sd_root(), title_id);
    std::vector<Choice>  choices;
    std::vector<library::Cheat> missing;
    for (const library::Cheat& c : builds)
        if (!std::ranges::contains(have, c.build_id)) missing.push_back(c);
    klog::debug("cheats", "sheet {:016X}: {} server build(s), {} on the SD card, {} missing", title_id, builds.size(), have.size(),
                missing.size());
    if (missing.size() > 1)
        choices.emplace_back("pulka/services/cheats_install_all"_i18n,
                             [l, missing, title_id, builds]() { install_cheats(l, missing, [l, title_id, builds]() { cheat_sheet(l, title_id, builds); }); },
                             "download", aurore::getStr("pulka/services/cheats_count", missing.size()));
    for (const library::Cheat& c : builds) {
        const bool on = std::ranges::contains(have, c.build_id);
        choices.emplace_back(aurore::getStr("pulka/services/build", c.build_id),
                             [l, title_id, builds, c]() { build_sheet(l, title_id, builds, c); }, "code",
                             on ? "pulka/services/cheat_on_console"_i18n : c.note,
                             "pulka/services/group_server_builds"_i18n, on ? Choice::Tone::ON : Choice::Tone::PLAIN);
    }
    for (const std::string& bid : have) {
        if (std::any_of(builds.begin(), builds.end(), [&](const library::Cheat& c) { return c.build_id == bid; })) continue;
        choices.emplace_back(aurore::getStr("pulka/services/build", bid),
                             [title_id, bid, l, builds]() {
                                 console_build_sheet(title_id, bid, game_name(*l, title_id), [l, title_id, builds]() { cheat_sheet(l, title_id, builds); });
                             },
                             "code", "pulka/services/cheat_on_console"_i18n, "pulka/services/group_console_builds"_i18n, Choice::Tone::ON);
    }
    if (choices.empty()) {
        klog::debug("cheats", "sheet {:016X}: nothing to show", title_id);
        ui::info("pulka/services/cheats_none_game"_i18n);
        return;
    }
    const std::string fallback = builds.empty() ? "" : builds.front().title_name;
    safe_sheet::open(game_name(*l, title_id, fallback), choices, title_id::text(title_id) + " · " + "pulka/services/cheats_note"_i18n);
}

// ---------------------------------------------------------------- saves

struct SaveData
{
    CoreSaveUser                     user{};
    std::set<uint64_t>               local;     // the games this user has a save of
    bool                             local_read = false;
    std::vector<library::SaveBackup> backups;   // the server's
    std::string                      why;       // the server's list could not be read
};

void open_saves(const Loaded& l, const CoreSaveUser& user, uint64_t only);
void game_saves(const Loaded& l, const std::shared_ptr<const SaveData>& d, uint64_t title_id);

// On a worker thread: the games `user` has a save of, and the server's backups.
std::shared_ptr<const SaveData> read_saves(const lantern_kit::Server& link, const CoreSaveUser& user)
{
    auto d = std::make_shared<SaveData>();
    d->user = user;
    std::vector<u64> ids(4096);
    const auto       t0 = std::chrono::steady_clock::now();
    const int        n = core_save_titles(&user, ids.data(), (int)ids.size());
    d->local_read = n >= 0;
    for (int i = 0; i < n; i++) d->local.insert(ids[(size_t)i]);
    klog::debug("saves", "console saves read: {} game(s) (core_save_titles returned {})", d->local.size(), n);
    if (!lantern_app::list_saves(link, &d->backups, &d->why)) {
        if (library::in_maintenance(d->why)) klog::info("saves", "server backups not listed: it is in maintenance");
        else klog::warn("saves", "server backups not listed: {}", d->why);
        d->backups.clear();
    } else {
        klog::debug("saves", "server backups listed: {}", d->backups.size());
    }
    klog::verbose("saves", "read_saves took {} ms", ms_since(t0));
    return d;
}

std::string backup_label(const library::SaveBackup& s)
{
    const std::string when = s.created ? ui::moment_text(ui::time_text((uint64_t)s.created)) : s.created_at;
    const std::string label = s.note.empty() ? when : when + " · " + s.note;
    return s.encrypted ? label + " · " + "pulka/services/save_encrypted"_i18n : label;
}

void send_backup(const Loaded& l, const CoreSaveUser& user, uint64_t title_id, const std::string& note);

// The yes to send this server saves, asked the first time (SPEC.md § 5.12).
void back_up(const Loaded& l, const CoreSaveUser& user, uint64_t title_id, const std::string& note)
{
    services_flow::ask_saves(l->server, [l, user, title_id, note](bool yes) {
        if (yes) send_backup(l, user, title_id, note);
    });
}

void send_backup(const Loaded& l, const CoreSaveUser& user, uint64_t title_id, const std::string& note)
{
    const lantern_kit::Server link = l->server;
    const uint32_t        version = installed_version(title_id);
    klog::info("saves", "backup of {:016X} started (game version {}, note {})", title_id, version, note.empty() ? "no" : "yes");
    auto                  b = busy(aurore::getStr("pulka/services/save_sending", game_name(*l, title_id)), true);
    ui::in_background("save backup", [b, link, user, title_id, note, l, version]() {
        const auto        t0 = std::chrono::steady_clock::now();
        std::string       why;
        const std::string zip = paths::cache_dir() + "/save_upload.zip";
        paths::ensure_dir(paths::cache_dir());
        char root[512];
        std::unique_lock mounted(save_restore_flow::mount_lock());
        bool ok = R_SUCCEEDED(core_save_mount(&user, title_id, false, root, sizeof root));
        if (!ok) why = "pulka/services/save_mount_failed"_i18n;
        klog::debug("saves", "backup {:016X}: save mount {}", title_id, ok ? "ok" : "failed");
        if (ok) {
            ok = save_archive::zip_dir(root, zip, nullptr, &why);
            core_save_unmount();
            mounted.unlock();
            klog::debug("saves", "backup {:016X}: zipped {} in {} ms{}", title_id, ok ? "ok" : "failed", ms_since(t0),
                        ok ? "" : " (" + why + ")");
        }
        if (ok && !*b->cancel) {
            ok = lantern_app::upload_save(link, title_id, zip, note, version, user.name,
                                      [b](uint64_t done, uint64_t total) { show_progress(b, done, total); },
                                      b->cancel.get(), &why,
                                      [uid = link.uid](const lantern::Client& client) { return services_flow::may_send_save(client, uid); });
            klog::debug("saves", "backup {:016X}: upload {} ({}), {} ms since start", title_id, ok ? "ok" : "failed", why,
                        ms_since(t0));
        }
        std::remove(zip.c_str());
        // The game's backups again, in the same go (no other dialog opening
        // while this one closes).
        const auto d = ok ? read_saves(link, user) : nullptr;
        aurore::sync([b, ok, why, l, d, title_id, user, note]() {
            if (!finish(b)) {
                klog::info("saves", "backup of {:016X} cancelled", title_id);
                return;
            }
            if (!ok) {
                klog::warn("saves", "backup of {:016X} failed: {}", title_id, why);
                say_failed(l->server, "pulka/services/save_send_failed"_i18n, why, [l, user, title_id, note]() { send_backup(l, user, title_id, note); });
                return;
            }
            klog::info("saves", "backup of {:016X} sent", title_id);
            ui::notify("pulka/services/save_sent"_i18n);
            game_saves(l, d, title_id);
        });
    });
}

// The save on the console replaced by `backup`: the archive fetched and
// checked, then written by save_restore_flow (the save in place kept first,
// put back should anything fail).
void restore(const Loaded& l, const CoreSaveUser& user, const library::SaveBackup& backup)
{
    if (save_restore_flow::refused()) return;
    const lantern_kit::Server link = l->server;
    const std::string   name = game_name(*l, backup.title_id, backup.title_name);
    klog::info("saves", "restore of {:016X} started ({} bytes)", backup.title_id, backup.size);
    auto                b = busy(aurore::getStr("pulka/services/save_restoring", name), false);
    ui::in_background("save restore", [b, link, user, backup, l, name]() {
        std::string       why, kept;
        const auto        t0 = std::chrono::steady_clock::now();
        const std::string zip = paths::cache_dir() + "/save_restore.zip";
        paths::ensure_dir(paths::cache_dir());
        std::vector<save_archive::Entry> entries;
        bool ok = lantern_app::download_save(link, backup, zip, [b](uint64_t d, uint64_t n) { show_progress(b, d, n); },
                                         nullptr, &why) &&
                  save_archive::read_entries(zip, &entries, &why);
        klog::debug("saves", "restore {:016X}: archive {} ({} entries) in {} ms{}", backup.title_id, ok ? "downloaded and read" : "failed",
                    entries.size(), ms_since(t0), ok ? "" : " (" + why + ")");
        bool put_back = false;
        if (ok) {
            const std::string dir = local_backups::dir_of(paths::data_dir(), backup.title_id);
            const std::string path = dir + "/" + local_backups::safety_name(ui::today_date(), ui::now_hms(),
                                                                          local_backups::user_tag(user.uid[0], user.uid[1]));
            ok = paths::ensure_dir(paths::data_dir() + "/saves") && paths::ensure_dir(dir);
            if (!ok) why = aurore::getStr("pulka/services/save_keep_failed", dir);
            if (ok) {
                const auto outcome = save_restore_flow::run(user, backup.title_id, name, zip, path, &why);
                ok = outcome == save_restore::Outcome::Done;
                put_back = outcome == save_restore::Outcome::PutBack;
                if (ok) save_sync_flow::restored(backup.title_id, user.uid[0], user.uid[1], "");
                if (paths::exists_or_pending(path)) kept = path;
                klog::debug("saves", "restore {:016X}: {}", backup.title_id, ok ? "ok" : "failed (" + why + ")");
            }
        }
        std::remove(zip.c_str());
        klog::debug("saves", "restore {:016X} over in {} ms", backup.title_id, ms_since(t0));
        aurore::sync([b, ok, why, kept, put_back, name, l, user, backup]() {
            finish(b);
            if (ok) klog::info("saves", "restore done, previous save kept in {}", kept);
            if (!ok) {
                std::string before;
                if (put_back) before = "pulka/services/save_put_back"_i18n;
                else if (!kept.empty()) before = aurore::getStr("pulka/services/save_kept_at", kept);
                say_failed(l->server, "pulka/services/save_restore_failed"_i18n, why, [l, user, backup]() { restore(l, user, backup); }, before);
                return;
            }
            ui::info(aurore::getStr("pulka/services/save_restored", name, kept));
        });
    });
}

void remove_backup(const Loaded& l, const CoreSaveUser& user, const library::SaveBackup& backup)
{
    ui::confirm_danger(aurore::getStr("pulka/services/save_delete_body", backup_label(backup)),
                       "pulka/services/save_delete"_i18n, [l, user, backup]() {
                           const lantern_kit::Server link = l->server;
                           klog::info("saves", "deleting a server backup of {:016X}", backup.title_id);
                           auto                b = busy("pulka/services/save_deleting"_i18n, false);
                           ui::in_background("save delete", [b, link, backup, l, user]() {
                               std::string            why;
                               const bool             ok = lantern_app::delete_save(link, backup, &why);
                               klog::debug("saves", "delete backup of {:016X}: {}{}", backup.title_id, ok ? "ok" : "failed ", why);
                               const auto             d = ok ? read_saves(link, user) : nullptr;
                               aurore::sync([b, ok, why, l, d, backup, user]() {
                                   finish(b);
                                   if (!ok) say_failed(l->server, "pulka/services/save_delete_failed"_i18n, why, [l, user, backup]() { remove_backup(l, user, backup); });
                                   else game_saves(l, d, backup.title_id);
                               });
                           });
                       });
}

void game_saves(const Loaded& l, const std::shared_ptr<const SaveData>& d, uint64_t title_id)
{
    std::vector<Choice> choices;
    const bool          here = d->local.contains(title_id);
    const CoreSaveUser  user = d->user;
    if (here) {
        choices.emplace_back("pulka/services/save_send"_i18n, [l, user, title_id]() { back_up(l, user, title_id, ""); },
                             "upload", "", "pulka/services/group_console"_i18n);
        // The keyboard closes first (a dialog of its own on the desktop).
        choices.emplace_back("pulka/services/save_send_note"_i18n,
                             [l, user, title_id]() {
                                 ui::prompt_text("pulka/services/save_note"_i18n, "", (int)library::MAX_NOTE,
                                                 [l, user, title_id](const std::string& note) {
                                                     aurore::sync([l, user, title_id, note]() { back_up(l, user, title_id, note); });
                                                 });
                             },
                             "pencil", "", "pulka/services/group_console"_i18n);
    } else
        choices.emplace_back("pulka/services/save_none_here"_i18n, nullptr, "info", "", "pulka/services/group_console"_i18n);
    std::string fallback;
    size_t      count = 0;
    klog::debug("saves", "game {:016X}: save on the console={}, {} server backup(s) in all", title_id, here, d->backups.size());
    for (const library::SaveBackup& s : d->backups) {
        if (s.title_id != title_id) continue;
        fallback = s.title_name;
        count++;
        choices.emplace_back(backup_label(s),
                             [l, user, s, here]() {
                                 std::vector<Choice> what;
                                 // Sealed with the person's key by the sync: listed and erased, not put back from here.
                                 if (s.encrypted)
                                     what.emplace_back("pulka/services/save_encrypted_help"_i18n, nullptr, "info");
                                 else if (here)
                                     what.emplace_back("pulka/services/save_restore"_i18n, [l, user, s]() {
                                         std::string body = aurore::getStr("pulka/services/save_restore_body", game_name(*l, s.title_id, s.title_name),
                                                                           user.name, backup_label(s));
                                         const uint32_t have = installed_version(s.title_id);
                                         if (library::backup_is_newer(s, have))
                                             body += "\n\n" + aurore::getStr("pulka/services/save_newer_game", s.game_version, have);
                                         ui::confirm_danger(body,
                                                            "pulka/services/save_restore"_i18n, [l, user, s]() { restore(l, user, s); });
                                     }, "restore");
                                 else
                                     what.emplace_back("pulka/services/save_play_first"_i18n, nullptr, "info");
                                 what.emplace_back("pulka/services/save_delete"_i18n, [l, user, s]() { remove_backup(l, user, s); },
                                                   "trash", "", "", Choice::Tone::DANGER);
                                 safe_sheet::open(backup_label(s), what, library_flow::size_text(s.size));
                             },
                             "save", library_flow::size_text(s.size), "pulka/services/group_server"_i18n,
                             s.latest ? Choice::Tone::ON : Choice::Tone::PLAIN);
    }
    if (!count)
        choices.emplace_back(d->why.empty() ? "pulka/services/save_none_server"_i18n : library_flow::reason_text(d->why), nullptr, "info", "",
                             "pulka/services/group_server"_i18n);
    safe_sheet::open(game_name(*l, title_id, fallback), choices, aurore::getStr("pulka/services/save_user", d->user.name));
}

void games_with_saves(const Loaded& l, const std::shared_ptr<const SaveData>& d)
{
    std::map<uint64_t, size_t> backups;
    for (const library::SaveBackup& s : d->backups)
        backups[s.title_id]++;
    std::set<uint64_t> ids = d->local;
    for (const auto& kv : backups) ids.insert(kv.first);
    klog::debug("saves", "games with saves: {} on the console, {} with backups, {} in all", d->local.size(), backups.size(),
                ids.size());
    if (ids.empty()) {
        ui::info(d->why.empty() ? "pulka/services/saves_none"_i18n : aurore::getStr("pulka/services/saves_failed", library_flow::reason_text(d->why)));
        return;
    }
    std::vector<std::pair<std::string, uint64_t>> games;
    for (uint64_t id : ids) {
        std::string fallback;
        for (const library::SaveBackup& s : d->backups)
            if (s.title_id == id) fallback = s.title_name;
        games.emplace_back(game_name(*l, id, fallback), id);
    }
    library::sort_folded(games, [](const auto& g) -> const std::string& { return g.first; });
    const std::string        unread = aurore::getStr(library::in_maintenance(d->why) ? "pulka/downloads/cause/maintenance" : "pulka/downloads/cause/server");
    std::vector<std::string> names, details;
    for (const auto& [name, id] : games) {
        names.push_back(name);
        const size_t n = backups.count(id) ? backups.at(id) : 0;
        std::string  detail = d->local.count(id) ? "pulka/services/save_here"_i18n : "pulka/services/save_not_here"_i18n;
        // Not read: "no backup" would be said of a server that may have some
        detail += " · " + (!d->why.empty() ? unread
                           : n == 0 ? "pulka/services/no_backup"_i18n
                           : n == 1 ? "pulka/services/backups_one"_i18n
                                    : aurore::getStr("pulka/services/backups", n));
        details.push_back(detail);
    }
    ui::pick(aurore::getStr("pulka/services/saves_of", d->user.name), names, 0,
             [l, d, games](int i) { game_saves(l, d, games[(size_t)i].second); }, false, details);
}

void open_saves(const Loaded& l, const CoreSaveUser& user, uint64_t only)
{
    const lantern_kit::Server link = l->server;
    auto                b = busy("pulka/services/saves_reading"_i18n, true);
    klog::debug("saves", "open saves (game filter {:016X})", only);
    ui::in_background("saves", [b, link, user, only, l]() {
        const auto d = read_saves(link, user);
        aurore::sync([b, d, l, only, user]() {
            if (!finish(b)) {
                klog::debug("saves", "open saves cancelled");
                return;
            }
            // Refused or held: the agreement first; else the console's saves are shown all the same.
            if (server_sharing_flow::failed(l->server, d->why, [l, user, only]() { open_saves(l, user, only); })) return;
            if (only) game_saves(l, d, only);
            else games_with_saves(l, d);
        });
    });
}

// ---------------------------------------------------------------- requests

void ask_for(const Loaded& l, uint64_t id)
{
    const lantern_kit::Server link = l->server;
    auto                b = busy("pulka/services/request_sending"_i18n, false);
    klog::info("services", "requesting title {:016X} from the server", id);
    ui::in_background("request", [b, link, id, l]() {
        std::string            message, why;
        const bool             ok = lantern_app::request_title(link, id, &message, &why);
        if (ok) klog::info("services", "request for {:016X} sent", id);
        else klog::warn("services", "request for {:016X} failed: {}", id, why);
        aurore::sync([b, ok, message, why, id, l]() {
            finish(b);
            if (!ok) say_failed(l->server, "pulka/services/request_failed"_i18n, why, [l, id]() { ask_for(l, id); });
            else ui::notify(message.empty() ? "pulka/services/request_sent"_i18n : message);
        });
    });
}

// The other servers read in this run.
std::vector<Loaded> others_of(const Loaded& l)
{
    std::vector<Loaded> out;
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (Loaded other = s.id == l->server.id ? nullptr : library_flow::loaded(s.id)) out.push_back(std::move(other));
    return out;
}

// The first of them that has the game already, and where in its catalogue.
std::pair<Loaded, size_t> elsewhere(const std::vector<Loaded>& others, uint64_t id)
{
    for (const Loaded& other : others)
        if (const long at = library::title_of(other->titles, id); at >= 0) return { other, (size_t)at };
    return {};
}

// Asked of `l`'s server, unless it has the game; when another one has it, that is said first.
// `sure`: the game was picked in a list, no question then.
void ask_unless_there(const Loaded& l, uint64_t id, const std::string& name, bool sure)
{
    if (library::title_of(l->titles, id) >= 0) {
        ui::info("pulka/services/request_there_body"_i18n);
        return;
    }
    if (const auto [other, at] = elsewhere(others_of(l), id); other) {
        klog::info("services", "request of {:016X}: another server has it already", id);
        safe_sheet::open(name, {
            Choice("pulka/services/request_see"_i18n, [other, at]() { game_page::open(other, at); }, "gamepad", other->server.name),
            Choice("pulka/services/request_anyway"_i18n, [l, id]() { ask_for(l, id); }, "plus", l->server.name),
        }, aurore::getStr("pulka/services/request_on", other->server.name));
        return;
    }
    if (sure) return ask_for(l, id);
    ui::confirm(aurore::getStr("pulka/services/request_body", name), "pulka/services/request"_i18n, [l, id]() { ask_for(l, id); });
}

void search_and_ask(const Loaded& l)
{
    ui::prompt_text("pulka/services/request_search"_i18n, "", 64, [l](const std::string& query) {
        // A title id typed as it is.
        const uint64_t typed = query.size() == 16 ? number::parse<uint64_t>(query, 16).value_or(0) : 0;
        klog::debug("services", "request search: {} chars, {}", query.size(), typed ? "typed as a title id" : "searching titledb");
        if (typed) {
            const uint64_t base = library::base_of(typed);
            ask_unless_there(l, base, game_name(*l, base), false);
            return;
        }
        auto b = busy("pulka/services/request_searching"_i18n, true);
        ui::in_background("title search", [b, l, query]() {
            const auto found = titledb_flow::search(query, 60);
            klog::debug("services", "request search: {} result(s)", found.size());
            aurore::sync([b, l, found]() {
                if (!finish(b)) return;
                if (found.empty()) {
                    ui::info("pulka/services/request_nothing"_i18n);
                    return;
                }
                const std::vector<Loaded> others = others_of(l);
                std::vector<std::string>  names, details;
                for (const auto& [id, name] : found) {
                    names.push_back(name);
                    const Loaded other = elsewhere(others, id).first;
                    details.push_back(library::title_of(l->titles, id) >= 0 ? "pulka/services/request_there"_i18n
                                      : other                                ? aurore::getStr("pulka/services/request_on", other->server.name)
                                                                             : title_id::text(id));
                }
                ui::pick("pulka/services/request_pick"_i18n, names, 0, [l, found](int i) {
                    const auto& [id, name] = found[(size_t)i];
                    ask_unless_there(l, id, name, true);
                }, false, details);
            });
        });
    });
}

std::string status_text(const library::TitleRequest& r)
{
    switch (library::request_state(r.status)) {
        case library::RequestState::Open: return "pulka/services/request_open"_i18n;
        case library::RequestState::Done: return "pulka/services/request_done"_i18n;
        case library::RequestState::Declined: return "pulka/services/request_declined"_i18n;
        case library::RequestState::Other: break;
    }
    return r.status;
}

Choice::Tone status_tone(const library::TitleRequest& r)
{
    switch (library::request_state(r.status)) {
        case library::RequestState::Done: return Choice::Tone::ON;
        case library::RequestState::Declined: return Choice::Tone::WARN;
        default: return Choice::Tone::PLAIN;
    }
}

using Requests = std::shared_ptr<const std::vector<library::TitleRequest>>;
void requests_sheet(const Loaded& l, const Requests& list);

// The server's word on a request, whole: a line of the sheet has no room for
// it. The sheet again then.
void answer_dialog(const Loaded& l, const Requests& list, const library::TitleRequest& r)
{
    klog::debug("services", "answer to the request for {:016X}: {}, {} byte(s)", r.title_id, r.status, r.reason.size());
    auto* dialog = ui::dialog(game_name(*l, r.title_id, r.title_name) + " · " + status_text(r) + "\n\n" + r.reason);
    dialog->addButton("hints/ok"_i18n, [l, list]() { requests_sheet(l, list); });
    dialog->open();
}

void requests_sheet(const Loaded& l, const Requests& list)
{
    std::vector<Choice> choices;
    choices.emplace_back("pulka/services/request_new"_i18n, [l]() { search_and_ask(l); }, "plus");
    for (const library::TitleRequest& r : *list) {
        std::function<void()> open;
        std::string           detail = status_text(r);
        if (!r.reason.empty()) {
            detail += " · " + library::display_text(r.reason, library::MAX_REASON);   // on one line
            open = [l, list, r]() { answer_dialog(l, list, r); };
        }
        choices.emplace_back(game_name(*l, r.title_id, r.title_name), open, "gamepad", detail,
                             "pulka/services/group_requests"_i18n, status_tone(r));
    }
    safe_sheet::open("pulka/services/requests"_i18n, choices, list->empty() ? "pulka/services/requests_none"_i18n : "");
}
}   // namespace

bool offered(const library_flow::Loaded& l)
{
    return l.fetch.status == lantern_kit::Status::Ok && (l.fetch.cheats || l.fetch.saves || l.fetch.requests);
}

std::vector<Choice> game_choices(const Loaded& l, uint64_t title_id)
{
    std::vector<Choice> out;
    if (l && !l->servers.empty()) {
        // Several servers' catalogue: each one's that has the game, by its name when there are several
        const long at = library::title_of(l->titles, title_id);
        const auto servers = at < 0 ? std::vector<Loaded>{} : library_flow::servers_of(l, (size_t)at);
        for (const Loaded& one : servers)
            for (Choice& line : game_choices(one, title_id)) {
                if (servers.size() > 1) line.detail = one->server.name;
                out.push_back(std::move(line));
            }
        return out;
    }
    if (!l || !title_id || !offered(*l)) {
        klog::verbose("services", "game_choices {:016X}: none (server has no service or no title)", title_id);
        return out;
    }
    if (l->fetch.cheats)
        out.emplace_back("pulka/services/cheats"_i18n, [l, title_id]() { cheats(l, title_id); }, "code", "",
                         "pulka/services/group_server_more"_i18n);
    if (l->fetch.saves)
        out.emplace_back("pulka/services/saves"_i18n, [l, title_id]() { saves(l, title_id); }, "save", "",
                         "pulka/services/group_server_more"_i18n);
    return out;
}

void cheats(const Loaded& l, uint64_t title_id)
{
    if (!l) return;
    klog::info("cheats", "opening the cheats of {}", title_id ? title_id::text(title_id) : std::string("all games"));
    const lantern_kit::Server link = l->server;
    auto                b = busy("pulka/services/cheats_reading"_i18n, true);
    ui::in_background("cheats", [b, link, l, title_id]() {
        std::vector<library::Cheat> list;
        std::string                 why;
        const bool                  ok = lantern_app::list_cheats(link, title_id, &list, &why);
        klog::debug("cheats", "list: {} ({} build(s)){}", ok ? "ok" : "failed", list.size(), ok ? "" : " " + why);
        aurore::sync([b, ok, list, why, l, title_id]() {
            if (!finish(b)) return;
            if (!ok) {
                say_failed(l->server, "pulka/services/cheats_failed_list"_i18n, why, [l, title_id]() { cheats(l, title_id); });
                return;
            }
            if (title_id) {
                std::vector<library::Cheat> mine;
                for (const library::Cheat& c : list)
                    if (c.title_id == title_id) mine.push_back(c);
                cheat_sheet(l, title_id, mine);
                return;
            }
            // By game: a list of them, each with how many builds.
            std::map<uint64_t, std::vector<library::Cheat>> by_game;
            for (const library::Cheat& c : list) by_game[c.title_id].push_back(c);
            if (by_game.empty()) {
                ui::info("pulka/services/cheats_none"_i18n);
                return;
            }
            std::vector<std::pair<std::string, uint64_t>> games;
            for (const auto& [id, builds] : by_game) games.emplace_back(game_name(*l, id, builds.front().title_name), id);
            library::sort_folded(games, [](const auto& g) -> const std::string& { return g.first; });
            std::vector<std::string> names, details;
            for (const auto& [name, id] : games) {
                names.push_back(name);
                const size_t n = by_game[id].size();
                details.push_back(n == 1 ? "pulka/services/builds_one"_i18n : aurore::getStr("pulka/services/builds", n));
            }
            ui::pick("pulka/services/cheats"_i18n, names, 0, [l, games, by_game](int i) {
                const uint64_t id = games[(size_t)i].second;
                cheat_sheet(l, id, by_game.at(id));
            }, false, details);
        });
    });
}

void saves(const Loaded& l, uint64_t title_id)
{
    if (!l) return;
    klog::info("saves", "opening the saves of {}", title_id ? title_id::text(title_id) : std::string("all games"));
    ui::in_background("users", [l, title_id]() {
        std::vector<CoreSaveUser> users(CORE_SAVE_USERS_MAX);
        const int                 n = core_save_users(users.data(), (int)users.size());
        users.resize(n > 0 ? (size_t)n : 0);
        klog::debug("saves", "console users: {} (core_save_users returned {})", users.size(), n);
        aurore::sync([l, title_id, users]() {
            if (users.empty()) {
                ui::error("pulka/services/saves_no_user"_i18n);
                return;
            }
            if (users.size() == 1) {
                open_saves(l, users[0], title_id);
                return;
            }
            std::vector<std::string> names;
            for (const CoreSaveUser& u : users) names.push_back(u.name[0] ? u.name : "?");
            ui::pick("pulka/services/saves_user_pick"_i18n, names, 0,
                     [l, title_id, users](int i) { open_saves(l, users[(size_t)i], title_id); }, false);
        });
    });
}

void requests(const Loaded& l)
{
    if (!l) return;
    klog::info("services", "opening the title requests");
    const lantern_kit::Server link = l->server;
    auto                b = busy("pulka/services/requests_reading"_i18n, true);
    ui::in_background("requests", [b, link, l]() {
        std::vector<library::TitleRequest> list;
        std::string                        why;
        const bool                         ok = lantern_app::list_requests(link, &list, &why);
        klog::debug("services", "requests list: {} ({} request(s)){}", ok ? "ok" : "failed", list.size(), ok ? "" : " " + why);
        aurore::sync([b, ok, list, why, l]() {
            if (!finish(b)) return;
            if (!ok) {
                say_failed(l->server, "pulka/services/requests_failed"_i18n, why, [l]() { requests(l); });
                return;
            }
            requests_sheet(l, std::make_shared<const std::vector<library::TitleRequest>>(list));
        });
    });
}

}   // namespace server_extras_flow
