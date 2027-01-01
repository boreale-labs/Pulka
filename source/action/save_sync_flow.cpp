// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/save_sync_flow.hpp"

#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#include <aurore.hpp>

#include "action/account_flow.hpp"
#include "action/library_flow.hpp"
#include "action/local_saves_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/server_extras_flow.hpp"
#include "action/services_flow.hpp"
#include "activity/recovery_phrase_activity.hpp"
#include "app.hpp"
#include "kit_text.hpp"
#include "lantern_app/save_sync.hpp"
#include "lantern_kit/key_vault.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "lantern_kit/system.hpp"
#include "library/server_reason.hpp"
#include "saves/local_backups.hpp"
#include "saves/sync_book.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/services.hpp"

using namespace aurore::literals;

namespace save_sync_flow
{

namespace
{
using lantern_app::SyncGot;
using lantern_app::SyncReport;

// One writer of the book at a time. A sending holds it from end to end: who
// else writes asks it to stop first.
std::mutex        s_book;
std::atomic<int>  s_waiting{ 0 };
std::atomic<bool> s_sending{ false };
std::atomic<bool> s_again{ false };   // copies were made while one ran

// `change` applied to the book, a sending under way stopped for it.
template <typename Change>
void with_book(Change change)
{
    s_waiting++;
    const std::lock_guard hold(s_book);
    s_waiting--;
    sync_book::Book book = sync_book::read(paths::data_dir());
    if (book.newer) return;
    change(book);
    (void)sync_book::write(paths::data_dir(), book);
}

bool chosen(lantern_kit::Server* out)
{
    const std::string uid = sync_book::server(sync_book::read(paths::data_dir()));
    if (uid.empty()) return false;
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (s.uid == uid) {
            if (out) *out = s;
            return true;
        }
    return false;
}

std::string why_text(const SyncReport& r)
{
    switch (r.got) {
        case SyncGot::CLOSED: return library_flow::reason_text(library::SAVES_CLOSED);
        case SyncGot::FULL: return "pulka/saves_sync/full"_i18n;
        case SyncGot::NO_RIGHT: return "pulka/saves_sync/no_right"_i18n;
        case SyncGot::NOT_OFFERED: return "pulka/saves_sync/not_offered"_i18n;
        default: break;
    }
    return r.why;
}

// The person's yes to send `uid` saves, as a server's page reads it.
bool allowed(const std::string& uid) { return services::load(uid).saves; }

bool allow(const std::string& uid)
{
    services::Record record = services::load(uid);
    record.saves            = true;
    std::string why;
    if (services::save(uid, record, &why)) return true;
    klog::error("sync", "the yes to send saves not kept: {}", why);
    return false;
}

// What a sending came to, in one sentence.
std::string said(const SyncReport& r)
{
    if (r.got != SyncGot::DONE && r.got != SyncGot::STOPPED) return why_text(r);
    std::string out = r.sent ? aurore::getStr("pulka/saves_sync/sent", r.sent) : "pulka/saves_sync/nothing"_i18n;
    if (r.too_big) out += " " + aurore::getStr("pulka/saves_sync/too_big", r.too_big);
    if (r.refused) out += " " + aurore::getStr("pulka/saves_sync/refused", r.refused);
    return out;
}

// The sending itself, on a worker thread; what it came to is kept for the settings.
SyncReport run(const lantern_kit::Server& server, const lantern_app::SyncHooks& hooks)
{
    SyncReport out;
    const auto key = lantern_kit::KeyVault().current();
    if (!key || lantern_kit::KeyVault().state() != app_backup::Key::READY) {
        out.why = "pulka/saves_sync/no_key"_i18n;
        return out;
    }
    const std::string date = ui::today_date(), time = ui::now_hms();
    {
        const std::lock_guard hold(s_book);
        lantern_kit::Platform  platform;
        lantern_app::SyncHooks asked = hooks;
        asked.may_send = services_flow::may_send_save;
        out = lantern_app::send_saves(server, platform.env(), platform.store(), *key, paths::data_dir(), asked);
        klog::info("sync", "sending over: {}, {} sent, {} too big, {} refused", (int)out.got, out.sent, out.too_big, out.refused);
        sync_book::Book book = sync_book::read(paths::data_dir());
        if (!book.newer && out.got != SyncGot::STOPPED) {
            book.doc["last"] = { { "date", date }, { "time", time }, { "ok", out.got == SyncGot::DONE && !out.too_big && !out.refused } };
            (void)sync_book::write(paths::data_dir(), book);
        }
    }
    return out;
}

// The key is here and its phrase was checked: the choice is kept, and a first sending starts.
void turn_on(const lantern_kit::Server& server, const std::function<void()>& after)
{
    if (!allow(server.uid)) return ui::error(kit_text::str("services/not_kept"));
    ui::in_background("sync on", [server, after]() {
        with_book([&](sync_book::Book& book) {
            sync_book::choose(book, server.uid);
            sync_book::consent_recorded(book);
        });
        klog::info("sync", "saves go to a server from now on");
        aurore::sync([server, after]() {
            if (after) after();
            ui::notify(aurore::getStr("pulka/saves_sync/on", server.name));
            // The saves as they are now, then sent.
            local_saves_flow::copy_all(std::make_shared<std::atomic<bool>>(false), [](const local_saves_flow::Outcome&) { send_quietly(); });
        });
    });
}

void push_phrase(RecoveryPhraseActivity::Service service)
{
    aurore::Application::pushActivity(new RecoveryPhraseActivity(std::move(service)));
}

// A key made here: its phrase shown, then typed back.
void write_down(const lantern_kit::Server& server, const std::function<void()>& after)
{
    const auto key = lantern_kit::KeyVault().current();
    if (!key) return ui::error("pulka/saves_sync/no_key"_i18n);
    const auto phrase = key->phrase();
    RecoveryPhraseActivity::Service s;
    s.mode = RecoveryPhraseActivity::Mode::WRITE_DOWN;
    s.phrase = std::string(phrase.data(), phrase.size());
    s.checked = [](std::string* why) { return lantern_kit::KeyVault().set_checked(why); };
    s.done = [server, after]() { turn_on(server, after); };
    push_phrase(std::move(s));
}

void make_key(const lantern_kit::Server& server, const std::function<void()>& after)
{
    lantern_kit::SystemRandom random;
    std::string               why;
    if (!lantern_kit::KeyVault().make(random, &why)) return ui::error("pulka/saves_sync/no_key"_i18n, why);
    write_down(server, after);
}

// The server holds saves under a key this console does not: its phrase, or a new key.
void ask_phrase(const lantern_kit::Server& server, const std::string& key_id, const std::function<void()>& after)
{
    RecoveryPhraseActivity::Service s;
    s.mode = RecoveryPhraseActivity::Mode::ENTER;
    s.take = [key_id](const std::string& typed, std::string* why) {
        const auto key = lantern::SaveKey::from_phrase(typed);
        if (!key) return recovery_phrase::Answer::WRONG;
        const auto id = key->id_text();
        if (std::string_view(id.data(), id.size()) != key_id) return recovery_phrase::Answer::OTHER_KEY;
        return lantern_kit::KeyVault().add(*key, true, why) ? recovery_phrase::Answer::OK : recovery_phrase::Answer::FAILED;
    };
    s.lost = [server, after]() { make_key(server, after); };
    s.done = [server, after]() { turn_on(server, after); };
    push_phrase(std::move(s));
}

// Once the person said yes to `server`: what it takes, then the key.
void set_up(const lantern_kit::Server& server, const std::function<void()>& after)
{
    auto* line = new aurore::Label();
    line->setText(server.name);
    aurore::Dialog* wait = ui::dialog("pulka/saves_sync/asking"_i18n, line);
    wait->open();
    ui::in_background("sync set up", [server, after, wait]() {
        lantern_kit::Platform       platform;
        const lantern_app::SyncLook look = lantern_app::look_at_saves(server, platform.env(), platform.store());
        aurore::sync([server, after, wait, look]() {
            wait->close([server, after, look]() {
                if (look.got == SyncGot::NO_RIGHT) {
                    ui::confirm("pulka/saves_sync/no_right"_i18n, "pulka/saves_sync/sign_in"_i18n,
                                [server]() { account_flow::sign_in_again(server); });
                    return;
                }
                if (look.got != SyncGot::DONE) {
                    ui::error("pulka/saves_sync/action"_i18n, why_text({ .got = look.got, .why = look.why }));
                    return;
                }
                lantern_kit::KeyVault vault;
                const auto            held = vault.held();
                for (const std::string& id : look.key_ids)
                    if (std::ranges::find(held, id) == held.end() && vault.state() != app_backup::Key::READY) return ask_phrase(server, id, after);
                switch (vault.state()) {
                    case app_backup::Key::NONE: return make_key(server, after);
                    case app_backup::Key::UNCHECKED: return write_down(server, after);
                    case app_backup::Key::READY: return turn_on(server, after);
                    case app_backup::Key::UNREADABLE:
                        return look.key_ids.empty() ? make_key(server, after) : ask_phrase(server, look.key_ids.front(), after);
                    case app_backup::Key::NEWER: return ui::error("pulka/saves_sync/no_key"_i18n);
                }
            });
        });
    });
}
}   // namespace

bool on()
{
    lantern_kit::Server server;
    return chosen(&server) && allowed(server.uid);
}

void carry_consent()
{
    sync_book::Book book = sync_book::read(paths::data_dir());
    if (!sync_book::consent_to_carry(book) || !allow(sync_book::server(book))) return;
    sync_book::consent_recorded(book);
    (void)sync_book::write(paths::data_dir(), book);
    klog::info("sync", "the yes to send saves carried over to the server's services");
}

void manage(const lantern_kit::Server& server)
{
    lantern_kit::Server     chosen_now;
    const bool              here = chosen(&chosen_now) && chosen_now.uid == server.uid;
    std::vector<ui::Choice> choices;
    if (here)
        choices.emplace_back("pulka/saves_sync/now"_i18n, []() { send_now({}); }, "restore");
    else
        choices.emplace_back(
            "pulka/saves_sync/action"_i18n,
            [server]() {
                ui::confirm(aurore::getStr("pulka/saves_sync/agree", server.name), "pulka/saves_sync/agree_yes"_i18n,
                            [server]() { set_up(server, {}); });
            },
            "globe");
    if (const auto data = library_flow::loaded(server.id); data && data->fetch.saves)
        choices.emplace_back("pulka/services/saves"_i18n, [data]() { server_extras_flow::saves(data); }, "save");
    safe_sheet::open(kit_text::str("services/saves"), choices, server.name);
}

std::string server_name()
{
    lantern_kit::Server server;
    return chosen(&server) && allowed(server.uid) ? server.name : std::string();
}

std::string last_result()
{
    const sync_book::Book book = sync_book::read(paths::data_dir());
    const auto            last = book.doc.find("last");
    if (last == book.doc.end() || !last->is_object()) return {};
    const std::string when = ui::moment_text(last->value("date", "") + " " + last->value("time", ""));
    return last->value("ok", false) ? when : aurore::getStr("pulka/saves_sync/failed_at", when);
}

void choose(const std::function<void()>& after)
{
    if (ui::refuse_read_only()) return;
    std::vector<lantern_kit::Server> servers;
    for (const lantern_kit::Server& s : lantern_kit::load_servers())
        if (!s.uid.empty()) servers.push_back(s);
    if (servers.empty()) return ui::info("pulka/saves_sync/no_server"_i18n);
    const std::string        uid = sync_book::server(sync_book::read(paths::data_dir()));
    std::vector<std::string> names{ "pulka/saves_sync/off"_i18n };
    int                      at = 0;
    for (const lantern_kit::Server& s : servers) {
        names.push_back(s.name);
        if (s.uid == uid) at = (int)names.size() - 1;
    }
    ui::pick("pulka/saves_sync/action"_i18n, names, at, [servers, after](int i) {
        if (i == 0) {
            ui::in_background("sync off", [after]() {
                with_book([](sync_book::Book& book) { sync_book::choose(book, ""); });
                klog::info("sync", "saves go to no server");
                aurore::sync([after]() {
                    if (after) after();
                });
            });
            return;
        }
        const lantern_kit::Server server = servers[(size_t)i - 1];
        ui::confirm(aurore::getStr("pulka/saves_sync/agree", server.name), "pulka/saves_sync/agree_yes"_i18n,
                    [server, after]() { set_up(server, after); });
    });
}

void send_now(const std::function<void()>& after)
{
    if (ui::refuse_read_only()) return;
    lantern_kit::Server server;
    if (!chosen(&server) || !allowed(server.uid)) return;
    if (s_sending.exchange(true)) return ui::info("pulka/saves_sync/running"_i18n);
    auto  cancel = std::make_shared<std::atomic<bool>>(false);
    auto* line = new aurore::Label();
    line->setHorizontalAlign(aurore::HorizontalAlign::CENTER);
    line->setText("pulka/saves_local/all_working"_i18n);
    aurore::Dialog* dialog = ui::dialog("pulka/saves_sync/working"_i18n, line);
    ui::add_cancel(dialog, [cancel]() { *cancel = true; });
    dialog->open();
    local_saves_flow::copy_all(cancel, [server, cancel, dialog, line, after](const local_saves_flow::Outcome& copies) {
        ui::in_background("sync now", [server, cancel, dialog, line, after, copies]() {
            lantern_app::SyncHooks hooks;
            hooks.stop = [cancel]() { return *cancel || ui::quitting() || s_waiting > 0; };
            hooks.progress = [cancel, line](size_t at, size_t of, const std::string& game) {
                aurore::sync([cancel, line, at, of, game]() {
                    if (!*cancel) line->setText(aurore::getStr("pulka/saves_sync/progress", at + 1, of, game));
                });
            };
            SyncReport report;
            if (*cancel) report.got = SyncGot::STOPPED;
            else report = run(server, hooks);
            s_sending = false;
            aurore::sync([report, copies, cancel, dialog, after]() {
                if (!*cancel) dialog->close();
                if (after) after();
                if (*cancel) return;
                if (report.got != SyncGot::DONE) return ui::error("pulka/saves_sync/action"_i18n, said(report));
                ui::info(copies.error.empty() ? said(report) : said(report) + "\n\n" + copies.error);
            });
        });
    });
}

void send_quietly()
{
    lantern_kit::Server server;
    if (app::read_only() || !chosen(&server)) return;
    // Turned off on the server's page, or signed in to again: said once, and the choice goes.
    if (!allowed(server.uid)) {
        klog::info("sync", "the server may no longer be sent saves: the sync is off");
        ui::in_background("sync off", []() { with_book([](sync_book::Book& book) { sync_book::choose(book, ""); }); });
        return ui::notify(aurore::getStr("pulka/saves_sync/stopped", server.name));
    }
    if (s_sending.exchange(true)) {
        s_again = true;
        return;
    }
    s_again = false;
    ui::in_background("sync saves", [server]() {
        lantern_app::SyncHooks hooks;
        hooks.stop = []() { return ui::quitting() || s_waiting > 0; };
        const SyncReport report = run(server, hooks);
        s_sending = false;
        aurore::sync([report]() {
            // No answer is nothing to say: it goes the next time.
            static bool told = false;
            if (report.got == SyncGot::DONE && report.sent) ui::notify(said(report));
            else if (!told && (report.got == SyncGot::FULL || report.got == SyncGot::NO_RIGHT || report.got == SyncGot::NOT_OFFERED || report.too_big)) {
                told = true;
                ui::notify(said(report));
            }
            if (s_again) send_quietly();
        });
    });
}

void show_phrase()
{
    const auto key = lantern_kit::KeyVault().current();
    if (!key) return ui::info("pulka/saves_sync/no_key"_i18n);
    const auto phrase = key->phrase();
    RecoveryPhraseActivity::Service s;
    s.phrase = std::string(phrase.data(), phrase.size());
    push_phrase(std::move(s));
}

void restored(uint64_t title_id, uint64_t uid0, uint64_t uid1, const std::string& file)
{
    with_book([&](sync_book::Book& book) { sync_book::restored(book, title_id, local_backups::user_tag(uid0, uid1), file); });
}

}   // namespace save_sync_flow
