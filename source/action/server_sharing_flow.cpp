// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/server_sharing_flow.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <aurore.hpp>
#include <lantern/lantern.hpp>

#include "action/account_flow.hpp"
#include "action/agent_manage_flow.hpp"
#include "action/download_flow.hpp"
#include "action/homebrew_flow.hpp"
#include "action/installed_flow.hpp"
#include "action/library_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/sharing_flow.hpp"
#include "action/servers_flow.hpp"
#include "app.hpp"
#include "core/platform.h"
#include "core/sys_platform.h"
#include "core/sysinfo.h"
#include "core/sysmodule_nx.h"
#include "homebrew/on_card.hpp"
#include "lantern_app/measured.hpp"
#include "kit_text.hpp"
#include "lantern_kit/sharing.hpp"
#include "library/server_reason.hpp"
#include "ui/ui.hpp"
#include "ui/wait_ui.hpp"
#include "util/console_telemetry.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using lantern_kit::Server;
using lantern_kit::SharingSent;
using Clock = std::chrono::steady_clock;

namespace server_sharing_flow
{

namespace
{
constexpr auto TRY_EVERY = std::chrono::hours(1);

aurore::Activity*                s_main = nullptr;     // the question at the start is still to come over it
bool                             s_started = false;
bool                             s_busy = false;
std::optional<Clock::time_point> s_tried;

// What each server asks for, by its uid.
struct Seen
{
    sharing::Offer offer = sharing::Offer::NONE;
    bool           sure = false;   // it answered: not asked again in this run
};
std::map<std::string, Seen> s_seen;
// The servers whose question of requirements came up by itself in this run.
std::set<std::string> s_shown_terms;
std::set<std::string> s_held;      // those that last answered that they hold Pulka
std::set<std::string> s_retried;   // those an action was tried again with, after their screen

// Noted on the UI thread for the thread that sends.
std::atomic<bool> s_ready = false;    // the console's games are read
std::atomic<bool> s_wanted = false;   // a document waits for them

std::vector<Server> signed_in()
{
    std::vector<Server> all = lantern_kit::load_servers();
    std::erase_if(all, [](const Server& s) { return s.uid.empty(); });
    return all;
}

// Pulka is open over a game (the Album in its place): nothing goes over the
// network by itself then.
bool game_behind()
{
    SysInfo sys = {};
    sysinfo_get(&sys);
    return sys.applet_mode && platform_game_open(nullptr);
}

// No game at all is what a console that could not be read looks like too.
void look_at_the_games()
{
    const bool ready = installed_flow::games() && !library_flow::installed()->empty();
    if (ready != s_ready) klog::debug("sharing", "the console's games {}", ready ? "are read: a document can be made" : "are not read");
    s_ready = ready;
}

console_telemetry::System system_now()
{
    console_telemetry::System out;
    SysInfo sys = {};
    sysinfo_get(&sys);
    out.model   = sys.product_model;
    out.switch2 = sys_platform_get_is_switch2();
    if (sys.hos_version) {
        char version[16] = "";
        sysinfo_version_string(sys.hos_version, version, sizeof version);
        out.version = version;
    }
    if (sys.is_atmosphere && sys.ams_valid) out.atmosphere = std::format("{}.{}.{}", sys.ams_major, sys.ams_minor, sys.ams_micro);
    const sysmodule::Module& agent = agent_manage_flow::module();
    if (sysmodule_running(agent.tid, nullptr)) {
        out.agent         = agent.title;
        out.agent_version = sysmodule::state(paths::sd_root(), agent).version;
    }
    return out;
}

// What the UI thread has of the console.
struct Held
{
    library_flow::Installed                 installed;
    std::map<uint64_t, std::string>         shown;
    std::map<std::string, homebrew::Record> book;
    bool                                    book_read = false;
};
std::shared_ptr<const Held> held_now()
{
    auto h = std::make_shared<Held>();
    h->installed = *library_flow::installed();
    if (const auto games = installed_flow::games())
        for (const installed_flow::Game& g : *games) h->shown[g.game.id] = g.version;
    const homebrew::Book& book = homebrew_flow::book();
    h->book      = book.all();
    h->book_read = !book.newer;
    return h;
}

// Off the UI thread. What the user did not agree to is taken out after it.
void fill(lantern::Telemetry* document)
{
    document->system = console_telemetry::system_of(system_now());
    const auto held = ui::from_ui<std::shared_ptr<const Held>>(held_now);
    if (!held) return klog::debug("sharing", "Pulka is closing: the games are left out");
    if (!(*held)->installed.empty()) document->apps = console_telemetry::apps_of((*held)->installed, (*held)->shown);
    // Without its own list, Pulka would call the servers' homebrew manual.
    if ((*held)->book_read) document->homebrew = console_telemetry::homebrew_of((*held)->book, homebrew::on_card(paths::sd_root()));
    klog::debug("sharing", "a document made: {} package(s), {} homebrew(s)", document->apps ? document->apps->size() : 0,
                document->homebrew ? document->homebrew->size() : 0);
}

bool catalogue_read(const Server& server)
{
    const auto l = library_flow::loaded(server.id);
    return l && l->fetch.status == lantern_kit::Status::Ok;
}

// The person answered what a server requires, on whichever screen led there
// (a refusal is kept by the kit): agreed to, it is asked again and what waits goes on.
void answered(const Server& server)
{
    s_seen.erase(server.uid);
    if (!lantern_kit::stays_away(server.uid)) {
        note_held(server.uid, false);
        // A catalogue that could not be read for it is read again, not in half a minute.
        if (!catalogue_read(server)) library_flow::forget(server.id);
    }
    download_flow::terms_changed();
    ui::refresh_shown_tab();
    tick();
}

sharing_flow::App app_of()
{
    sharing_flow::App app;
    app.homebrew = "dev.boreale.pulka";   // on every server: never changed
    app.reads    = { sharing::Item::SYSTEM, sharing::Item::GAMES, sharing::Item::HOMEBREW, sharing::Item::TRANSFERS, sharing::Item::SEEN };
    app.ready    = []() {
        if (!s_ready) s_wanted = true;
        return s_ready.load();
    };
    app.fill     = fill;
    app.answered = answered;
    return app;
}

// The servers' answers, on the UI thread.
void learn(const std::vector<std::pair<Server, Seen>>& said)
{
    bool changed = false;
    for (const auto& [server, now] : said) {
        Seen& seen = s_seen[server.uid];
        changed    = changed || seen.offer != now.offer;
        seen       = now;
    }
    if (changed) ui::refresh_shown_tab();
    if (!s_main) return;
    aurore::Activity* const main = std::exchange(s_main, nullptr);
    for (const auto& [server, now] : said)
        // The start's question counts as the once a run of what a server requires (held()).
        if (now.offer == sharing::Offer::ASKS && s_shown_terms.insert(server.uid).second) sharing_flow::ask_at_start(server, app_of(), main);
}
}   // namespace

void install()
{
    sharing_flow::set_app(app_of());
}

void held(const Server& server, bool asked, std::function<void()> done)
{
    if (app::read_only() || server.uid.empty()) return;
    // Left for a required service turned off: its page is where it is turned on again.
    if (lantern_kit::away_for_service(server.uid)) {
        if (asked) servers_flow::open_server(server.id);
        return;
    }
    if (!asked && !s_shown_terms.insert(server.uid).second) return;
    klog::info("sharing", "what a server requires is shown, {}", asked ? "asked for" : "by itself");
    sharing_flow::held(server, app_of(), [server, done = std::move(done)]() {
        // The server opens again on the first document that holds what it requires: sent
        // before the catalogue is read again (the kit sends one call at a time).
        ui::in_background("Sharing", [server, done, app = app_of()]() {
            const SharingSent how = sharing_flow::send_if_due(server, app);
            klog::debug("sharing", "after the answer to what a server requires: {}", lantern_kit::name(how));
            aurore::sync([server, done]() {
                answered(server);   // also when there was nothing to ask any more
                if (done) done();
            });
        });
    });
}

bool left_alone(const Server& server)
{
    return lantern_kit::stays_away(server.uid) || s_held.contains(server.uid);
}

void note_held(const std::string& uid, bool held)
{
    if (uid.empty()) return;
    // Deferred: a download that ends says it from inside the queue's own work.
    if (held ? s_held.insert(uid).second : s_held.erase(uid) > 0) aurore::sync([]() { download_flow::terms_changed(); });
}

bool failed(const Server& server, const std::string& why, std::function<void()> retry)
{
    if (!library::terms_owed(why)) return false;
    if (why == library::TERMS_HELD) note_held(server.uid, true);
    if (s_retried.erase(server.uid) || app::read_only() || server.uid.empty()) return false;
    held(server, true, [server, retry = std::move(retry)]() {
        if (left_alone(server) || !retry) return;
        klog::info("sharing", "agreed: what was asked of the server is asked again");
        s_retried.insert(server.uid);
        retry();
    });
    return true;
}

void start(aurore::Activity* main)
{
    s_started = true;
    s_main    = main;
    tick();
}

void tick()
{
    if (!s_started || s_busy || app::read_only() || game_behind()) return;
    const std::vector<Server> servers = signed_in();
    if (servers.empty()) return;
    look_at_the_games();
    struct Turn
    {
        Server server;
        bool   look, answers;
    };
    std::vector<Turn> turns;
    bool              due = !s_tried || Clock::now() - *s_tried >= TRY_EVERY || (s_wanted && s_ready);
    for (const Server& s : servers) {
        const bool look = !s_seen[s.uid].sure, answers = catalogue_read(s);
        due = due || (look && answers);
        turns.push_back({ s, look, answers });
    }
    if (!due) return;
    if (s_ready) s_wanted = false;
    s_tried = Clock::now();
    s_busy  = true;
    ui::in_background("Sharing of the day", [turns, app = app_of()]() {
        std::vector<std::pair<Server, Seen>> said;
        for (const Turn& t : turns) {
            if (ui::quitting()) return;
            if (t.look) {
                const sharing::Offer offer = sharing_flow::offer(t.server, app);
                said.push_back({ t.server, { offer, t.answers || offer != sharing::Offer::NONE } });
            }
            const SharingSent how = sharing_flow::send_if_due(t.server, app);
            if (how != SharingSent::NOTHING) klog::info("sharing", "of the day: {}", lantern_kit::name(how));
        }
        if (ui::quitting()) return;
        aurore::sync([said]() {
            s_busy = false;
            learn(said);
        });
    });
}

void ask(const Server& server, std::function<void()> done)
{
    sharing_flow::ask(server, app_of(), [done = std::move(done)]() {
        tick();
        if (done) done();
    });
}

void measured(const Server& server, const download::TimeSpent& spent, const download::LinkSeen& link, bool internal)
{
    sharing_flow::measured(server, app_of(), lantern_app::measured_of(spent, link, internal));
}

void forget(const Server& server)
{
    s_seen.erase(server.uid);
}

bool offered_by(const Server& server)
{
    if (server.uid.empty()) return false;
    const auto it = s_seen.find(server.uid);
    if (it == s_seen.end()) return false;
    if (it->second.offer != sharing::Offer::OLD_ACCESS) return it->second.offer != sharing::Offer::NONE;
    // An access without the account: not when the user refused that at the sign-in.
    const auto l = library_flow::loaded(server.id);
    return l && l->fetch.account_again;
}

bool again(const Server& server)
{
    const auto it = s_seen.find(server.uid);
    return it != s_seen.end() && it->second.offer == sharing::Offer::OLD_ACCESS;
}

std::vector<Server> offering()
{
    std::vector<Server> out = signed_in();
    std::erase_if(out, [](const Server& s) { return !offered_by(s); });
    klog::verbose("sharing", "{} server(s) to share with", out.size());
    return out;
}

void open(const Server& server)
{
    if (ui::refuse_read_only()) return;
    klog::info("sharing", "what is shared with a server opened");
    // Its access has no account: signing in again asks the question by itself.
    if (again(server)) return account_flow::sign_in_again(server);
    sharing_flow::open(server, app_of());
}

void choose()
{
    const std::vector<Server> servers = offering();
    if (servers.empty()) return;
    if (servers.size() == 1) return open(servers.front());
    std::vector<ui::Choice> lines;
    for (const Server& s : servers) lines.emplace_back(s.name, [s]() { open(s); }, "server");
    safe_sheet::open(kit_text::str("sharing/title"), lines);
}

}   // namespace server_sharing_flow
