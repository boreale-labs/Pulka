// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/local_saves_flow.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <format>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <aurore.hpp>

#include "action/installed_flow.hpp"
#include "action/save_restore_flow.hpp"
#include "action/save_sync_flow.hpp"
#include "app.hpp"
#include "core/install.h"
#include "core/platform.h"
#include "core/saves.h"
#include "core/sysinfo.h"
#include "saves/archive.hpp"
#include "saves/foreign.hpp"
#include "saves/history.hpp"
#include "saves/local_backups.hpp"
#include "saves/pending.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/developer_mode.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace local_saves_flow
{

namespace
{
constexpr int      MAX_TITLES = 2048;
constexpr uint64_t ROOM_LEFT = 256ull * 1024 * 1024;   // what a copy leaves free on the card

// The console's users, then the two saves that belong to no account (the shared one and the system's
// downloads), the latter named for people.
int read_users(CoreSaveUser* users)
{
    const int count = core_save_users_all(users, CORE_SAVE_USERS_MAX);
    klog::debug("saves", "{} save user(s) read", count);
    for (int i = 0; i < count; i++) {
        const int         shared = core_save_shared_kind(&users[i]);
        const std::string name = shared == CORE_SAVE_DEVICE ? "pulka/saves_local/user_device"_i18n
                               : shared == CORE_SAVE_BCAT   ? "pulka/saves_local/user_bcat"_i18n
                                                            : std::string();
        if (!name.empty()) std::snprintf(users[i].name, sizeof users[i].name, "%s", name.c_str());
    }
    return count;
}

// The games `user` has a save of.
std::set<uint64_t> games_of(const CoreSaveUser& user)
{
    std::vector<u64> titles(MAX_TITLES);
    const int        n = core_save_titles(&user, titles.data(), MAX_TITLES);
    klog::verbose("saves", "a user has {} title(s) with a save", n);
    return n > 0 ? std::set<uint64_t>(titles.begin(), titles.begin() + n) : std::set<uint64_t>();
}

const char* kind_of(const CoreSaveUser& user)
{
    const int shared = core_save_shared_kind(&user);
    return shared == CORE_SAVE_DEVICE ? "device" : shared == CORE_SAVE_BCAT ? "bcat" : "account";
}

uint64_t size_of(const std::string& path)
{
    struct stat st;
    return ::stat(path.c_str(), &st) == 0 ? (uint64_t)st.st_size : 0;
}

// Copies made before the history was kept, or cut off before it was written: entered from what they hold.
void adopt(save_history::Index& index, const std::string& dir, const CoreSaveUser* users, int count)
{
    for (const local_backups::Copy& c : local_backups::copies(paths::list_files(dir, ".zip"))) {
        if (c.before_restore || save_history::knows(index, c.name)) continue;
        save_archive::Content content;
        std::string           why;
        if (!save_archive::content_of_zip(dir + "/" + c.name, &content, &why)) {
            klog::warn("saves", "history: copy {} not entered: {}", c.name, why);
            continue;
        }
        save_history::Entry e{ .file = c.name, .date = c.date, .time = c.time, .tag = c.tag, .kind = "account",
                               .content_sha256 = content.sha256, .size = size_of(dir + "/" + c.name), .source = c.from };
        for (int i = 0; i < count; i++) {
            if (local_backups::user_tag(users[i].uid[0], users[i].uid[1]) != c.tag) continue;
            e.kind = kind_of(users[i]);
            if (!core_save_shared_kind(&users[i])) e.person = users[i].name;
        }
        save_history::add(index, e);
        klog::debug("saves", "history: copy {} entered", c.name);
    }
}

// The save of `user` for the game copied to `dir`, unless the newest copy of them holds the same.
// The copy is read back before it counts.
void copy_save(const CoreSaveUser& user, uint64_t title_id, const About& about, const std::string& dir, save_history::Index& index, Outcome& out)
{
    const std::string tag = local_backups::user_tag(user.uid[0], user.uid[1]);
    const std::string date = ui::today_date(), time = ui::now_hms();
    const std::string name = local_backups::file_name(date, time, tag);
    const std::string part = dir + "/" + name + ".part", path = dir + "/" + name;
    const auto        failed = [&](const std::string& why) {
        klog::warn("saves", "backup of {:016X} failed: {}", title_id, why);
        if (out.error.empty()) out.error = why;
    };

    char                  root[512];
    std::string           why;
    save_archive::Content live, kept;
    {
        const std::lock_guard mounted(save_restore_flow::mount_lock());
        const Result          rc = core_save_mount(&user, title_id, false, root, sizeof root);
        klog::debug("saves", "backup: mount rc 0x{:08X}", (unsigned)rc);
        if (R_FAILED(rc)) return failed("pulka/services/save_mount_failed"_i18n);
        bool ok = save_archive::content_of_dir(root, &live, &why);
        if (ok && live.sha256 == save_history::latest(index, tag)) {
            core_save_unmount();
            out.unchanged++;
            klog::debug("saves", "backup of {:016X}: nothing new", title_id);
            return;
        }
        // The card keeps room for the rest of what writes to it.
        u64 free = 0;
        if (ok && R_SUCCEEDED(core_free_space(&free)) && free < live.bytes + ROOM_LEFT) {
            ok = false;
            why = "pulka/saves_local/no_room"_i18n;
        }
        ok = ok && save_archive::zip_dir(root, part, nullptr, &why);
        core_save_unmount();
        if (!ok) {
            std::remove(part.c_str());
            return failed(why);
        }
    }
    // Written beside, read back, then put in place: a cut leaves no half copy under a name that counts.
    if (!save_archive::content_of_zip(part, &kept, &why) || kept.sha256 != live.sha256 || std::rename(part.c_str(), path.c_str()) != 0) {
        std::remove(part.c_str());
        return failed("pulka/saves_local/write_failed"_i18n);
    }
    out.copies++;
    const std::string before = save_history::latest_id(index, tag);
    save_history::add(index, { .file = name, .date = date, .time = time, .tag = tag, .kind = kind_of(user),
                               .person = core_save_shared_kind(&user) ? std::string() : std::string(user.name),
                               .version = about.version, .content_sha256 = kept.sha256, .size = size_of(path), .id = save_history::new_id(),
                               .parents = before.empty() ? std::vector<std::string>{} : std::vector<std::string>{ before } });
    klog::debug("saves", "backup: {} written", name);
}

// One writer of a game's folder at a time: the copy before an update may meet the copy of
// everything, or the copies taken from other apps.
std::mutex s_writing;

// The saves of `owners` for one game, the history kept and the copies past the last few deleted.
// `careful`: nothing at all beside a history a newer version wrote, as nobody is there to see it.
void back_up_owners(uint64_t title_id, const About& about, const std::vector<CoreSaveUser>& owners, const CoreSaveUser* users, int count,
                    bool careful, Outcome& out)
{
    const std::string dir = local_backups::dir_of(paths::data_dir(), title_id);
    if (owners.empty()) return;
    if (!paths::ensure_dir(paths::data_dir() + "/saves") || !paths::ensure_dir(dir)) {
        klog::warn("saves", "backup: folder {} not created", dir);
        if (out.error.empty()) out.error = "pulka/saves_local/write_failed"_i18n;
        return;
    }
    const std::lock_guard writer(s_writing);
    for (const std::string& name : paths::list_files(dir, ".part")) std::remove((dir + "/" + name).c_str());   // a copy cut off
    save_history::Index index = save_history::read(dir);
    if (index.newer && careful) return;
    if (!index.newer) {
        save_history::prune(index, paths::list_files(dir, ".zip"));
        adopt(index, dir, users, count);
    }
    const size_t before = out.copies;
    for (const CoreSaveUser& user : owners) {
        if (ui::quitting()) break;
        // A save a restore was cut in may be half written: no automatic copy of it.
        if (careful && save_pending::has(paths::data_dir(), title_id, user.uid[0], user.uid[1])) continue;
        copy_save(user, title_id, about, dir, index, out);
    }
    if (index.newer) return;   // nor its copies counted out
    // The oldest beyond the last few of each user go; only what this makes is ever counted.
    if (out.copies > before)
        for (const std::string& name : local_backups::expired(paths::list_files(dir, ".zip"))) {
            std::remove((dir + "/" + name).c_str());
            klog::verbose("saves", "backup: expired copy {} removed", name);
        }
    save_history::prune(index, paths::list_files(dir, ".zip"));
    if (!save_history::write(dir, index, title_id, about.game) && out.error.empty()) out.error = "pulka/saves_local/write_failed"_i18n;
}

// Every game with a save, every user (not the data the system downloads again by itself).
// `progress` before each game; false from `go_on` stops before the next.
Outcome back_up_all(const std::map<uint64_t, About>& known, const std::function<void(size_t, size_t)>& progress, const std::atomic<bool>* cancel)
{
    Outcome      out;
    CoreSaveUser users[CORE_SAVE_USERS_MAX];
    const int    count = read_users(users);
    if (count < 0) {
        out.error = "pulka/saves_local/users_failed"_i18n;
        return out;
    }
    std::map<uint64_t, std::vector<CoreSaveUser>> games;
    for (int i = 0; i < count; i++) {
        if (core_save_shared_kind(&users[i]) == CORE_SAVE_BCAT) continue;
        for (const uint64_t id : games_of(users[i])) games[id].push_back(users[i]);
    }
    klog::info("saves", "copy of every save starts: {} game(s)", games.size());
    const auto t0 = std::chrono::steady_clock::now();
    size_t     done = 0;
    for (const auto& [id, owners] : games) {
        if (ui::quitting() || (cancel && *cancel)) break;
        if (progress) progress(done, games.size());
        const auto it = known.find(id);
        back_up_owners(id, it == known.end() ? About{} : it->second, owners, users, count, true, out);
        done++;
    }
    klog::info("saves", "copy of every save: {} of {} game(s), {} cop(ies), {} unchanged, {} ms, {}", done, games.size(), out.copies,
               out.unchanged, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(),
               out.error.empty() ? "no error" : "with an error");
    return out;
}

std::map<uint64_t, About> about_of(const std::vector<installed_flow::Game>& games)
{
    std::map<uint64_t, About> out;
    for (const installed_flow::Game& g : games)
        if (g.game.base) out[g.game.id] = { g.name, library::running_version(g.game) };
    return out;
}

// A game left open on the HOME menu (applet mode): its save is not read.
bool game_open()
{
    SysInfo sys = {};
    sysinfo_get(&sys);
    return sys.applet_mode && platform_game_open(nullptr);
}

std::atomic<bool> s_all{ false };   // one copy of every save, or one import, at a time

const char* why_key(save_foreign::Why why)
{
    using save_foreign::Why;
    switch (why) {
        case Why::UnknownGame: return "pulka/saves_local/why_unknown_game";
        case Why::UnknownOwner: return "pulka/saves_local/why_unknown_owner";
        case Why::OtherProfile: return "pulka/saves_local/why_other_profile";
        case Why::Unreadable: return "pulka/saves_local/why_unreadable";
        case Why::Empty: return "pulka/saves_local/why_empty";
        case Why::NoRoom: return "pulka/saves_local/no_room";
        case Why::NewerHistory: return "pulka/saves_local/why_newer";
        case Why::NotWritten: break;
    }
    return "pulka/saves_local/write_failed";
}

// What an import made, and the first copies it left out with why (all are in the log).
std::string import_text(const save_foreign::Report& r)
{
    constexpr size_t SHOWN = 4;
    if (r.imported == 0 && r.already == 0 && r.skipped.empty()) return "pulka/saves_local/import_none"_i18n;
    std::string text = aurore::getStr("pulka/saves_local/import_done", r.imported, r.already);
    if (r.skipped.empty()) return text;
    text += "\n\n" + aurore::getStr("pulka/saves_local/import_left", r.skipped.size());
    for (size_t i = 0; i < r.skipped.size() && i < SHOWN; i++)
        text += "\n" + r.skipped[i].path + ": " + aurore::getStr(why_key(r.skipped[i].why));
    if (r.skipped.size() > SHOWN) text += "\n" + aurore::getStr("pulka/saves_local/import_more", r.skipped.size() - SHOWN);
    return text;
}
}   // namespace

About about(uint64_t title_id)
{
    if (const auto games = installed_flow::games())
        for (const installed_flow::Game& g : *games)
            if (g.game.id == title_id && g.game.base) return { g.name, library::running_version(g.game) };
    return {};
}

Outcome back_up_game(uint64_t title_id, const About& about)
{
    Outcome    out;
    const auto t_start = std::chrono::steady_clock::now();
    klog::info("saves", "local backup of {:016X} starts", title_id);
    CoreSaveUser users[CORE_SAVE_USERS_MAX];
    const int    count = read_users(users);
    if (count < 0) {
        klog::warn("saves", "backup: users not readable ({})", count);
        out.error = "pulka/saves_local/users_failed"_i18n;
        return out;
    }
    std::vector<CoreSaveUser> owners;
    for (int i = 0; i < count; i++)
        if (games_of(users[i]).contains(title_id)) owners.push_back(users[i]);
    back_up_owners(title_id, about, owners, users, count, false, out);
    klog::info("saves", "local backup of {:016X}: {} cop(ies) made, {} unchanged, {}", title_id, out.copies, out.unchanged,
               out.error.empty() ? "no error" : "with an error");
    klog::debug("saves", "backup took {} ms",
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
    return out;
}

void open_all(const std::function<void()>& after)
{
    if (ui::refuse_read_only()) {
        klog::info("saves", "copy of every save refused: read-only mode");
        return;
    }
    if (game_open()) {
        klog::info("saves", "copy of every save refused: a game is open");
        ui::info("pulka/saves_local/refused_game"_i18n);
        return;
    }
    if (s_all.exchange(true)) {
        ui::info("pulka/saves_local/all_running"_i18n);
        return;
    }
    auto  cancel = std::make_shared<std::atomic<bool>>(false);
    auto* line = new aurore::Label();
    line->setHorizontalAlign(aurore::HorizontalAlign::CENTER);
    line->setText(" ");
    aurore::Dialog* dialog = ui::dialog("pulka/saves_local/all_working"_i18n, line);
    ui::add_cancel(dialog, [cancel]() { *cancel = true; });
    dialog->open();
    const auto known = about_of(installed_flow::games() ? *installed_flow::games() : std::vector<installed_flow::Game>());
    ui::in_background("copy every save", [known, cancel, dialog, line, after]() {
        const Outcome o = back_up_all(known, [cancel, line](size_t done, size_t total) {
            aurore::sync([cancel, line, done, total]() {
                if (!*cancel) line->setText(aurore::getStr("pulka/saves_local/all_progress", done + 1, total));
            });
        }, cancel.get());
        s_all = false;
        aurore::sync([o, cancel, dialog, after]() {
            if (!*cancel) dialog->close();
            if (after) after();
            save_sync_flow::send_quietly();
            const std::string made = aurore::getStr("pulka/saves_local/all_done", o.copies, o.unchanged);
            if (!o.error.empty()) ui::error("pulka/saves_local/all_action"_i18n, made + "\n\n" + o.error);
            else if (!*cancel) ui::info(made);
        });
    });
}

void import_other(const std::function<void()>& after)
{
    if (ui::refuse_read_only()) {
        klog::info("saves", "import refused: read-only mode");
        return;
    }
    CoreSaveUser users[CORE_SAVE_USERS_MAX];
    const int    count = read_users(users);
    if (count < 0) {
        ui::error("pulka/saves_local/import_action"_i18n, "pulka/saves_local/users_failed"_i18n);
        return;
    }
    if (s_all.exchange(true)) {
        ui::info("pulka/saves_local/all_running"_i18n);
        return;
    }
    save_foreign::Env env{ .sd = paths::sd_root(), .data = paths::data_dir(), .users = {}, .games = {} };
    for (int i = 0; i < count; i++) {
        const int shared = core_save_shared_kind(&users[i]);
        if (shared == CORE_SAVE_BCAT) continue;
        env.users.push_back({ users[i].uid[0], users[i].uid[1], users[i].name, shared == CORE_SAVE_DEVICE });
    }

    auto  cancel = std::make_shared<std::atomic<bool>>(false);
    auto* line = new aurore::Label();
    line->setHorizontalAlign(aurore::HorizontalAlign::CENTER);
    line->setText(" ");
    aurore::Dialog* dialog = ui::dialog("pulka/saves_local/import_working"_i18n, line);
    ui::add_cancel(dialog, [cancel]() { *cancel = true; });
    dialog->open();
    env.writing = &s_writing;
    env.room = [](uint64_t bytes) {
        u64 free = 0;
        return !R_SUCCEEDED(core_free_space(&free)) || free >= bytes + ROOM_LEFT;
    };
    env.stop = [cancel]() { return *cancel || ui::quitting(); };
    env.progress = [cancel, line](size_t done, size_t total) {
        aurore::sync([cancel, line, done, total]() {
            if (!*cancel) line->setText(aurore::getStr("pulka/saves_local/import_progress", done + 1, total));
        });
    };
    // With the console's games read: a JKSV folder is often known only by its game's name.
    const auto start = [env, cancel, dialog, after](const std::shared_ptr<const std::vector<installed_flow::Game>>& games) {
        save_foreign::Env all = env;
        if (games)
            for (const installed_flow::Game& g : *games)
                if (g.game.base) all.games[g.game.id] = g.name;
        ui::in_background("import saves", [all, cancel, dialog, after]() {
            const save_foreign::Report report = save_foreign::run(all);
            s_all = false;
            aurore::sync([report, cancel, dialog, after]() {
                if (!*cancel) dialog->close();
                if (after) after();
                ui::info(import_text(report));
            });
        });
    };
    if (const auto games = installed_flow::games()) start(games);
    else installed_flow::read(start);
}

void copy_all(const std::shared_ptr<std::atomic<bool>>& cancel, const std::function<void(const Outcome&)>& done)
{
    // Once the console's games are read, for their names and versions.
    const auto start = [cancel, done](const std::shared_ptr<const std::vector<installed_flow::Game>>& games) {
        if (game_open()) return done({});
        if (s_all.exchange(true)) return done({});
        const auto known = about_of(games ? *games : std::vector<installed_flow::Game>());
        ui::in_background("copy every save", [known, cancel, done]() {
            const Outcome o = back_up_all(known, {}, cancel.get());
            s_all = false;
            aurore::sync([o, done]() { done(o); });
        });
    };
    if (const auto games = installed_flow::games()) start(games);
    else installed_flow::read(start);
}

void at_start()
{
    static bool done = false;
    if (done || !(config::get().saves_at_start || save_sync_flow::on())) return;
    done = true;
    if (app::read_only() || game_open()) {
        klog::info("saves", "no copy as Pulka opens: read-only mode or a game open");
        return;
    }
    copy_all(std::make_shared<std::atomic<bool>>(false), [](const Outcome& o) {
        if (o.copies > 0) ui::notify(aurore::getStr("pulka/saves_local/start_done", o.copies));
        if (!o.error.empty()) ui::notify("pulka/saves_local/start_failed"_i18n);
        save_sync_flow::send_quietly();
    });
}

namespace
{
// The copy `file` of the game's folder put back into `user`'s save.
void restore_picked(uint64_t title_id, const std::string& name, const CoreSaveUser& user, const std::string& file)
{
    const std::string dir = local_backups::dir_of(paths::data_dir(), title_id);
    const std::string zip = dir + "/" + file;
    const std::string kept = dir + "/" + local_backups::safety_name(ui::today_date(), ui::now_hms(),
                                                                    local_backups::user_tag(user.uid[0], user.uid[1]));
    klog::info("saves", "restore of {:016X} from {} starts", title_id, file);
    ui::in_background("local saves restore", [title_id, name, user, zip, kept]() {
        const auto  t_start = std::chrono::steady_clock::now();
        std::string why;
        const auto  outcome = save_restore_flow::run(user, title_id, name, zip, kept, &why);
        const bool  ok = outcome == save_restore::Outcome::Done;
        const bool  put_back = outcome == save_restore::Outcome::PutBack;
        if (ok) save_sync_flow::restored(title_id, user.uid[0], user.uid[1], zip.substr(zip.rfind('/') + 1));
        if (!ok) klog::error("saves", "restore of {:016X} failed: {}", title_id, why);
        klog::debug("saves", "restore took {} ms",
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count());
        aurore::sync([ok, why, put_back, kept, name]() {
            if (!ok) {
                std::string before;
                if (put_back) before = "pulka/services/save_put_back"_i18n;
                else if (paths::exists_or_pending(kept)) before = aurore::getStr("pulka/services/save_kept_at", kept);
                ui::error("pulka/services/save_restore_failed"_i18n, before.empty() ? why : before + "\n\n" + why);
                return;
            }
            klog::info("saves", "restore done, previous save kept");
            ui::info(aurore::getStr("pulka/services/save_restored", name, kept));
        });
    });
}

// A restore that was cut, asked about: nothing is written unless the person picks it.
void ask_about(const save_pending::Note& note, const CoreSaveUser& user)
{
    const std::string name = note.game.empty() ? std::format("{:016X}", note.title_id) : note.game;
    aurore::Dialog* dialog = ui::dialog(aurore::getStr("pulka/saves_local/cut_title", name, user.name, ui::moment_text(note.date + " " + note.time)));
    // "Later" first, where the focus opens: it changes nothing, as B does.
    dialog->addButton("pulka/saves_local/cut_later"_i18n, []() { klog::info("saves", "cut restore: later"); });
    dialog->addButton("pulka/saves_local/cut_leave"_i18n, [note]() {
        klog::info("saves", "cut restore: left as it is");
        save_pending::remove(paths::data_dir(), note);
    });
    dialog->addButton("pulka/saves_local/cut_put_back"_i18n, [note, name, user]() {
        klog::info("saves", "cut restore: put back");
        if (!save_restore_flow::refused()) restore_picked(note.title_id, name, user, note.kept);
    });
    dialog->open();
}
}   // namespace

void recover_at_start()
{
    static bool done = false;
    if (done) return;
    done = true;
    // Read-only mode: nothing could be put back, so it is asked another time; a game open: its save
    // is not read.
    if (app::read_only() || game_open()) return;
    const std::vector<save_pending::Note> notes = save_pending::list(paths::data_dir());
    if (notes.empty()) return;
    klog::warn("saves", "{} restore(s) were cut", notes.size());
    ui::in_background("cut restore", [notes]() {
        CoreSaveUser users[CORE_SAVE_USERS_MAX];
        const int    count = read_users(users);
        for (const save_pending::Note& note : notes) {
            for (int i = 0; i < count; i++) {
                if (users[i].uid[0] != note.uid0 || users[i].uid[1] != note.uid1) continue;
                const std::string kept = local_backups::dir_of(paths::data_dir(), note.title_id) + "/" + note.kept;
                const save_restore::Left left = save_restore_flow::look(users[i], note.title_id, kept, note.target_sha);
                klog::info("saves", "cut restore of {:016X}: state {}", note.title_id, (int)left);
                if (left == save_restore::Left::Restored || left == save_restore::Left::AsBefore ||
                    left == save_restore::Left::NoCopy) {
                    save_pending::remove(paths::data_dir(), note);
                    break;
                }
                // One at a time: the others at the next start.
                aurore::sync([note, user = users[i]]() { ask_about(note, user); });
                return;
            }
        }
    });
}

void open_restore(uint64_t title_id, const std::string& name)
{
    klog::debug("saves", "restore menu asked for {:016X}", title_id);
    if (save_restore_flow::refused()) return;
    CoreSaveUser users[CORE_SAVE_USERS_MAX];
    const int    count = read_users(users);
    if (count < 0) {
        klog::warn("saves", "restore menu: users not readable ({})", count);
        ui::error("pulka/saves_local/restore_action"_i18n, "pulka/saves_local/users_failed"_i18n);
        return;
    }
    const std::string dir = local_backups::dir_of(paths::data_dir(), title_id);
    // Only a copy of a user this console still has can be put back.
    std::vector<local_backups::Copy> shown;
    std::vector<CoreSaveUser>        owners;
    std::vector<std::string>         labels;
    for (const local_backups::Copy& c : local_backups::copies(paths::list_files(dir, ".zip"))) {
        for (int i = 0; i < count; i++) {
            if (local_backups::user_tag(users[i].uid[0], users[i].uid[1]) != c.tag) continue;
            if (core_save_shared_kind(&users[i]) == CORE_SAVE_BCAT) break;   // the system's own data is never put back
            shown.push_back(c);
            owners.push_back(users[i]);
            labels.push_back(ui::moment_text(c.date + " " + c.time) + "  ·  " + users[i].name +
                             (c.before_restore ? "  ·  " + "pulka/saves_local/before_restore"_i18n : std::string()) +
                             (c.from == "jksv" ? "  ·  JKSV" : c.from == "checkpoint" ? "  ·  Checkpoint" : ""));
            break;
        }
    }
    klog::debug("saves", "restore menu: {} copy(ies) can be put back", shown.size());
    if (shown.empty()) {
        klog::info("saves", "restore menu: no copy for {:016X}", title_id);
        ui::info(aurore::getStr("pulka/saves_local/restore_none", name));
        return;
    }
    ui::pick("pulka/saves_local/restore_pick"_i18n, labels, 0, [title_id, name, shown, owners](int i) {
        const local_backups::Copy& copy = shown[(size_t)i];
        const CoreSaveUser         user = owners[(size_t)i];
        klog::info("saves", "restore copy picked: {} of {}", i + 1, shown.size());
        if (save_restore_flow::refused()) return;
        ui::confirm_danger(aurore::getStr("pulka/services/save_restore_body", name, user.name, ui::moment_text(copy.date + " " + copy.time)),
                           "pulka/services/save_restore"_i18n, [title_id, name, user, copy]() { restore_picked(title_id, name, user, copy.name); });
    });
}

void open(uint64_t title_id, const std::string& name)
{
    klog::debug("saves", "local saves asked for {:016X}", title_id);
    if (ui::refuse_read_only()) {
        klog::info("saves", "local saves refused: read-only mode");
        return;
    }
    const About kept = about(title_id);
    ui::in_background("local saves", [title_id, name, kept]() {
        const Outcome o = back_up_game(title_id, kept);
        aurore::sync([o, name]() {
            if (o.copies > 0) save_sync_flow::send_quietly();
            if (!o.error.empty()) {
                ui::error("pulka/saves_local/action"_i18n, aurore::getStr("pulka/saves_local/failed", name, o.error));
                return;
            }
            if (o.copies == 0 && o.unchanged > 0) ui::info(aurore::getStr("pulka/saves_local/unchanged", name));
            else if (o.copies == 0) ui::info(aurore::getStr("pulka/saves_local/none", name));
            else ui::info(aurore::getStr("pulka/saves_local/done", name));
        });
    });
}

}   // namespace local_saves_flow
