// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/sent_games_flow.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include <aurore.hpp>

#include "action/account_flow.hpp"
#include "action/download_flow.hpp"
#include "action/installed_flow.hpp"
#include "action/library_flow.hpp"
#include "action/notices.hpp"
#include "action/safe_sheet.hpp"
#include "action/space_logic.hpp"
#include "app.hpp"
#include "core/capabilities.h"
#include "core/platform.h"
#include "core/sysinfo.h"
#include "download/sent_games.hpp"
#include "kit_text.hpp"
#include "lantern_app/catalog_map.hpp"
#include "lantern_app/sent_games.hpp"
#include "lantern_kit/platform.hpp"
#include "library/catalog.hpp"
#include "ui/ui.hpp"
#include "util/services.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;
using lantern_app::SentGame;
using lantern_app::SentLook;
using lantern_kit::Server;
using Clock = std::chrono::steady_clock;

namespace sent_games_flow
{

namespace
{
// Each minute of the main screen while the server gives them: a look is one short request more than
// asking whether something came. Every few minutes of one that does not, or does not answer.
constexpr auto        LOOK_EVERY = std::chrono::seconds(50);
constexpr auto        ASK_EVERY  = std::chrono::minutes(5);
constexpr std::time_t WOKE       = 3 * 60;   // seconds between two minutes of the main screen: it slept, or was elsewhere
constexpr const char* NOTICE     = "sent.";
constexpr const char* NOTICE_LEFT_OUT = "sent_out.";

struct State   // of a server, in this run
{
    unsigned                         turn = 0;   // an answer to an older access is dropped
    SentLook::Got                    got = SentLook::Got::NoAnswer;
    bool                             capped = false;
    bool                             asking = false, ask_again = false;
    bool                             answered = false;   // the last time it was asked
    std::optional<Clock::time_point> looked;
    std::vector<SentGame>            open;
    std::set<std::string>            told;       // said by a toast already
    std::set<std::string>            reread;     // not in the catalogue, which was read again for it
};

struct Listener
{
    int                   id;
    std::function<void()> changed;
};

bool                         s_started = false;
bool                         s_settling = false;
bool                         s_newer = false;     // the file is of a newer Pulka: nothing is written
std::function<void()>        s_open;
std::map<std::string, State> s_states;            // by the server's uid
sent_games::Book             s_book;
std::string                  s_before;            // the file's text, for the keys to keep
std::time_t                  s_ticked = 0;
unsigned                     s_turns = 0;
std::vector<Listener>        s_listeners;
int                          s_next_listener = 1;

void settle();
void ask(const Server& server);

bool switched_on(const Server& server) { return services::on(server.uid, services::Extra::PICKUPS); }

std::vector<Server> signed_in()
{
    std::vector<Server> all = lantern_kit::load_servers();
    std::erase_if(all, [](const Server& s) { return s.uid.empty(); });
    return all;
}

State& state_of(const std::string& uid)
{
    const auto [it, made] = s_states.try_emplace(uid);
    if (made) it->second.turn = ++s_turns;
    return it->second;
}

bool playing()
{
    SysInfo sys = {};
    sysinfo_get(&sys);
    return sys.applet_mode && platform_game_open(nullptr);
}

void keep()
{
    if (s_newer) return klog::debug("sent", "sent_games.json is of a newer version: not written");
    ui::save_later("sent games", sent_games::file(), s_book.to_json(s_before));
}

void changed()
{
    const auto told = s_listeners;
    for (const Listener& l : told) l.changed();
}

// ------------------------------------------------------------ the console

bool here(uint64_t title_id)
{
    return library::has_game(*library_flow::installed(), title_id) || library::has_game(library_flow::placed(), title_id);
}

// In the downloads and going on; one that failed for good is not.
bool coming(uint64_t title_id)
{
    return download_flow::holds(title_id) && sent_games::outcome(title_id, download_flow::jobs(), false).end == sent_games::End::Pending;
}

std::string name_of(const SentGame& g, const insights::Pick& found)
{
    if (found.data && !found.title().name.empty()) return found.title().name;
    return g.name.empty() ? insights::name_of(g.title_id) : g.name;
}

insights::Pick find(const Server& server, uint64_t title_id)
{
    insights::Pick pick;
    const auto     data = library_flow::loaded(server.id);
    if (!data) return pick;
    if (const long at = library::title_of(data->titles, title_id); at >= 0) {
        pick.data  = data;
        pick.index = (size_t)at;
    }
    return pick;
}

lantern_app::SystemFit fit_of(const insights::Pick& found)
{
    const library::Title& t = found.title();
    const long game = library::game_item(t);
    return game < 0 ? lantern_app::SystemFit::Ok
                    : lantern_app::system_fit(found.data->fetch.catalog.items[(size_t)game], ui::hos_text(sysinfo_hos_version()));
}

uint64_t missing_room(uint64_t size)
{
    const Room r = room();
    return r.known ? space_logic::shortfall(r.free, size) : 0;
}

Game game_of(const Server& server, const SentGame& sent)
{
    Game g;
    g.server   = server;
    g.id       = sent.id;
    g.title_id = sent.title_id;
    g.by       = sent.by;
    g.sent     = sent.created;
    g.found    = find(server, sent.title_id);
    g.name     = name_of(sent, g.found);
    if (!g.found.data) return g;
    g.items = library_flow::missing_of(*g.found.data, g.found.index);
    g.size  = library_flow::size_of(*g.found.data, g.items);
    g.step  = missing_room(g.size) ? Step::NoRoom : Step::Ready;
    return g;
}

// ------------------------------------------------------------ what is said

std::string from_text(const Server& server, const std::string& by)
{
    return aurore::getStr("pulka/sent/from", by.empty() ? server.name : by);
}

// Not taken, though the player was not asked: said once, and kept on the bell.
void left_out(const Server& server, const Game& g, const std::string& key)
{
    const std::string title = aurore::getStr(key, g.name);
    ui::notify(title, ui::Toast::Refused);
    const bool room = key == "pulka/sent/out_space";
    notices::set(NOTICE_LEFT_OUT + server.id, notices::Level::Info, title, from_text(server, g.by),
                 room ? "pulka/notices/make_room"_i18n : "", room ? std::function<void()>([]() { if (s_open) s_open(); }) : nullptr, g.id);
}

void tell_bell(const Server& server, const State& state, const std::vector<Game>& deciding)
{
    std::string names, print;
    size_t      count = 0;
    for (const Game& g : deciding) {
        if (g.server.uid != server.uid) continue;
        names += (count++ ? ", " : "") + g.name;
        print += g.id + " ";
    }
    if (state.got != SentLook::Got::Yes || !count) return notices::resolved(NOTICE + server.id);
    notices::set(NOTICE + server.id, notices::Level::Action,
                 count == 1 ? aurore::getStr("pulka/sent/notice_one", server.name) : aurore::getStr("pulka/sent/notice", count, server.name), names,
                 "pulka/sent/see"_i18n, []() { if (s_open) s_open(); }, print);
}

// The games that came since the last look, in one toast.
void tell_arrived(const std::vector<Game>& deciding)
{
    std::vector<const Game*> fresh;
    for (const Game& g : deciding)
        if (state_of(g.server.uid).told.insert(g.id).second) fresh.push_back(&g);
    if (fresh.empty()) return;
    klog::info("sent", "{} game(s) sent to this console", fresh.size());
    const Game& first = *fresh.front();
    ui::notify(fresh.size() == 1 ? aurore::getStr("pulka/sent/arrived_one", first.name, first.by.empty() ? first.server.name : first.by)
                                 : aurore::getStr("pulka/sent/arrived", fresh.size()));
}

// ------------------------------------------------------------ what becomes of them

enum class Fetched : uint8_t
{
    In,      // something of it is in the downloads, or was already
    Asked,   // a question waits for the player
    No,
};

// Into the downloads, by the way of any game asked for here.
Fetched fetch(const Game& g, sent_games::Of& of)
{
    // One that failed there: tried again, its place and what came of it kept
    for (const download::Job& j : std::vector<download::Job>(download_flow::jobs()))
        if (j.state == download::State::Failed && library::base_of(j.game_id) == library::base_of(g.title_id)) {
            klog::debug("sent", "{}: its failed download is taken up again", g.id);
            download_flow::resume(j.id);
        }
    const library_flow::Queued queued = g.found.data ? library_flow::install(*g.found.data, g.items) : library_flow::Queued();
    if (!coming(g.title_id)) return queued.asked ? Fetched::Asked : Fetched::No;
    klog::info("sent", "{}: {:016X} in the downloads", g.id, g.title_id);
    if (!of.follows_it(g.id)) of.follows.push_back({ g.id, g.title_id });
    of.say(g.id, "queued");
    return Fetched::In;
}

// "Taken at once": what is not simple is left for the player to see.
void take_alone(const Server& server, const Game& g, sent_games::Of& of)
{
    if (g.items.empty() || fit_of(g.found) == lantern_app::SystemFit::Warn) return klog::debug("sent", "{}: left to the player", g.id);
    const bool places = std::ranges::any_of(g.items, [&](size_t i) { return g.found.data->fetch.catalog.items[i].placed(); });
    if (places || !sys_capable(SysCap_Installer)) return klog::debug("sent", "{}: a launcher's, or nothing installs here: left to the player", g.id);
    if (g.step == Step::NoRoom) {
        klog::warn("sent", "{}: no room for {} byte(s): its server is told", g.id, g.size);
        of.say(g.id, "failed", "space");
        return left_out(server, g, "pulka/sent/out_space");
    }
    if (fetch(g, of) == Fetched::In) ui::notify(aurore::getStr("pulka/downloads/added_game", g.name));
}

// The downloads that ended, one way or another. True when an answer is due.
bool settle_follows(sent_games::Of& of)
{
    bool any = false;
    for (const sent_games::Follow& f : std::vector<sent_games::Follow>(of.follows)) {
        const sent_games::Outcome what = sent_games::outcome(f.title_id, download_flow::jobs(), here(f.title_id));
        using End = sent_games::End;
        if (what.end == End::Pending) continue;
        any = true;
        klog::info("sent", "{}: {:016X} {} {}", f.id, f.title_id,
                   what.end == End::Installed ? "installed" : what.end == End::Failed ? "failed" : "taken out of the downloads", what.reason);
        of.say(f.id, what.end == End::Installed ? "installed" : what.end == End::Failed ? "failed" : "declined", what.reason);
    }
    return any;
}

// Not in its server's catalogue: read again once, it may have come since.
bool gone(const Server& server, State& state, const SentGame& g)
{
    const auto data = library_flow::loaded(server.id);
    if (!data || data->fetch.catalog.truncated) return false;
    if (state.reread.contains(g.id)) return true;
    if (library_flow::reading(server.id)) return false;
    klog::debug("sent", "{}: {:016X} not in the catalogue, read again", g.id, g.title_id);
    library_flow::load(server, [uid = server.uid, id = g.id](const std::shared_ptr<const library_flow::Loaded>& now, const std::string&) {
        if (!now) return;   // no answer: at the next look
        state_of(uid).reread.insert(id);
        settle();
    }, library_flow::Ask::Once);
    return false;
}

// What each game sent becomes, from what is known now: the downloads, the
// console's games, the catalogues, the player's choice.
void settle()
{
    // What is installed says which of them there is nothing to do for
    if (!s_started || s_settling || app::read_only() || !installed_flow::games()) return;
    s_settling = true;
    std::vector<Game> deciding;
    std::vector<Server> due;
    bool                any = false;
    for (const Server& server : signed_in()) {
        State&          state = state_of(server.uid);
        sent_games::Of& of    = s_book.of(server.uid);
        const size_t    words = of.words.size(), follows = of.follows.size();
        settle_follows(of);
        for (const SentGame& sent : state.open) {
            if (of.decided(sent.id)) continue;
            if (!library::runs_here(sent.title_id)) {   // made for a Switch 2: said to the sender, not shown here
                klog::info("sent", "{}: {:016X} is for a Switch 2", sent.id, sent.title_id);
                of.say(sent.id, "failed", "incompatible");
                continue;
            }
            if (here(sent.title_id)) {
                klog::debug("sent", "{}: {:016X} is on the console already", sent.id, sent.title_id);
                of.say(sent.id, "installed");
                continue;
            }
            if (coming(sent.title_id)) {   // asked for here, or sent by another server too
                of.follows.push_back({ sent.id, sent.title_id });
                of.say(sent.id, "queued");
                continue;
            }
            const Game g = game_of(server, sent);
            if (!g.found.data) {
                if (gone(server, state, sent)) {
                    klog::warn("sent", "{}: its server does not give {:016X} any more", sent.id, sent.title_id);
                    of.say(sent.id, "failed", "gone");
                    left_out(server, g, "pulka/sent/out_gone");
                    continue;
                }
            } else if (fit_of(g.found) == lantern_app::SystemFit::Refuse) {
                klog::warn("sent", "{}: {:016X} asks for a newer system than this console's", sent.id, sent.title_id);
                of.say(sent.id, "failed", "incompatible");
                left_out(server, g, "pulka/sent/out_system");
                continue;
            } else if (of.accept == "auto" && !state.capped) {
                take_alone(server, g, of);
                if (of.decided(sent.id)) continue;
            }
            deciding.push_back(g);
        }
        if (of.words.size() != words || of.follows.size() != follows) {
            any = true;
            due.push_back(server);
        }
    }
    s_settling = false;
    if (any) keep();
    for (const Server& server : due) ask(server);
    tell_arrived(deciding);
    for (const Server& server : signed_in()) tell_bell(server, state_of(server.uid), deciding);
    changed();
}

// ------------------------------------------------------------ the server

void take_answer(const Server& server, const sent_games::Of& said_of, const SentLook& look)
{
    State&          state = state_of(server.uid);
    sent_games::Of& of    = s_book.of(server.uid);
    const bool      was   = state.got == SentLook::Got::Yes || state.got == SentLook::Got::Again;
    state.answered = look.got != SentLook::Got::NoAnswer;
    if (!state.answered) return;
    state.got = look.got;
    if (look.got != SentLook::Got::Yes) {
        state.open.clear();
    } else {
        state.capped = look.capped;
        for (const sent_games::Word& w : look.said) of.said(w);
        if (!look.accept.empty()) {
            of.told    = look.accept;
            of.console = look.console;
            // An age limit: the choice goes back to asking, said where it is made
            if (state.capped && of.accept == "auto") of.accept = "ask";
        }
        if (look.read) state.open = look.games;
        else if (look.accept == "none") state.open.clear();
        if (!look.said.empty() || of.told != said_of.told || of.console != said_of.console || of.accept != said_of.accept) keep();
    }
    if (was != (state.got == SentLook::Got::Yes || state.got == SentLook::Got::Again)) ui::refresh_shown_tab();
}

void ask(const Server& server)
{
    if (!switched_on(server)) return;   // turned off on its page: not asked, the answers owed wait
    State& state = state_of(server.uid);
    if (state.asking) {
        state.ask_again = true;
        return;
    }
    if (app::read_only() || playing()) return klog::debug("sent", "not now: read-only, or a game is open");
    state.asking = true;
    state.looked = Clock::now();
    ui::in_background("Games sent", [server, mine = s_book.of(server.uid), turn = state.turn]() {
        lantern_kit::Platform platform;
        const SentLook        look = lantern_app::look_at_sent(server, mine, platform.env(), platform.store());
        if (ui::quitting()) return;
        aurore::sync([server, mine, turn, look]() {
            const auto it = s_states.find(server.uid);
            if (it == s_states.end() || it->second.turn != turn) return klog::debug("sent", "an answer to an older access: dropped");
            it->second.asking = false;
            take_answer(server, mine, look);
            const bool more = std::exchange(it->second.ask_again, false);
            settle();
            if (more && look.got == SentLook::Got::Yes) ask(server);
        });
    });
}

// Something is still to be said to it.
bool owes(const std::string& uid)
{
    const sent_games::Of* of = s_book.find(uid);
    return of && (!of->words.empty() || (!of->told.empty() && of->told != of->accept));
}

void answer(const Game& game, const std::string& state, const std::string& reason = "")
{
    if (ui::refuse_read_only()) return;
    s_book.of(game.server.uid).say(game.id, state, reason);
    keep();
    ask(game.server);
    settle();
}

const char* accept_key(const std::string& accept)
{
    return accept == "auto" ? "pulka/sent/accept_auto" : accept == "none" ? "pulka/sent/accept_none" : "pulka/sent/accept_ask";
}

void set_accept(const Server& server, const std::string& accept)
{
    if (ui::refuse_read_only()) return;
    sent_games::Of& of = s_book.of(server.uid);
    klog::info("sent", "what is done with a game sent: {} -> {}", of.accept, accept);
    of.accept = accept;
    // Taken none from now on, even before the server knows it (L-23.4-6)
    if (accept == "none") state_of(server.uid).open.clear();
    keep();
    ask(server);
    settle();
    ui::refresh_shown_tab();
}
}   // namespace

void start(std::function<void()> open)
{
    s_open = std::move(open);
    if (std::string text; paths::read_file(sent_games::file(), text)) {
        s_newer = sent_games::Book::newer(text);
        if (s_newer) klog::warn("sent", "sent_games.json is of a newer version: left alone");
        else if (!s_book.from_json(text)) klog::warn("sent", "sent_games.json cannot be read: read as empty");
        else s_before = std::move(text);
    }
    s_started = true;
    // Told of each of their steps, twice a second: only what changes a game's fate counts
    download_flow::listen([was = std::string()]() mutable {
        std::string now;
        for (const download::Job& j : download_flow::jobs()) now += std::format("{}{}{} ", j.id, (int)j.state, j.retry_at > 0);
        if (std::exchange(was, now) != now) settle();
    });
    insights::listen([]() { settle(); });   // the console's games, the catalogues
    klog::debug("sent", "start: {} server(s) to ask", signed_in().size());
    tick();
}

void tick()
{
    if (!s_started) return;
    const std::time_t now   = std::time(nullptr);
    const bool        woke  = s_ticked && now - s_ticked > WOKE;
    s_ticked = now;
    for (const Server& server : signed_in()) {
        const State& s     = state_of(server.uid);
        const auto   every = s.answered && s.got == SentLook::Got::Yes ? Clock::duration(LOOK_EVERY) : Clock::duration(ASK_EVERY);
        const auto   since = s.looked ? Clock::now() - *s.looked : every;
        if (since >= every || woke || (owes(server.uid) && since >= LOOK_EVERY)) ask(server);
    }
}

void renew(const Server& server)
{
    if (server.uid.empty()) return;
    klog::debug("sent", "a new access: what this console does is said again");
    s_states.erase(server.uid);
    if (sent_games::Of& of = s_book.of(server.uid); !of.told.empty() || !of.console.empty()) {
        of.told.clear();
        of.console.clear();
        keep();
    }
    const auto all = signed_in();
    if (const Server* now = lantern_kit::find_server(all, server.id); s_started && now) ask(*now);
}

void turn_off(const Server& server, std::function<void()> apply)
{
    if (server.uid.empty() || ui::refuse_read_only()) return;
    sent_games::Of none = s_book.of(server.uid);
    none.accept = "none";
    none.told.clear();
    none.console.clear();
    none.words.clear();
    ui::in_background("Games sent off", [server, none, apply = std::move(apply)]() {
        lantern_kit::Platform platform;
        const SentLook        look = lantern_app::look_at_sent(server, none, platform.env(), platform.store());
        if (ui::quitting()) return;
        aurore::sync([server, look, apply]() {
            // A server with no such thing for this account has nothing to be told.
            const bool told = look.got == SentLook::Got::No || look.got == SentLook::Got::Again ||
                              (look.got == SentLook::Got::Yes && look.accept == "none");
            if (!told) {
                klog::warn("sent", "not turned off, the server was not told: {}", look.why);
                return ui::error(kit_text::str("services/not_kept"), look.why);
            }
            s_states.erase(server.uid);
            notices::resolved(NOTICE + server.id);
            notices::resolved(NOTICE_LEFT_OUT + server.id);
            apply();
            changed();
        });
    });
}

void forget(const Server& server)
{
    if (server.uid.empty()) return;
    klog::debug("sent", "all of a server forgotten");
    s_states.erase(server.uid);
    if (s_book.find(server.uid)) {
        s_book.forget(server.uid);
        keep();
    }
    notices::resolved(NOTICE + server.id);
    notices::resolved(NOTICE_LEFT_OUT + server.id);
    changed();
}

std::vector<Game> games()
{
    std::vector<Game> deciding, going;
    for (const Server& server : signed_in()) {
        const sent_games::Of* of = s_book.find(server.uid);
        const auto            it = s_states.find(server.uid);
        if (!of || it == s_states.end() || !switched_on(server)) continue;
        for (const SentGame& sent : it->second.open) {
            const bool follows = of->follows_it(sent.id);
            if (!follows && (of->decided(sent.id) || here(sent.title_id) || !library::runs_here(sent.title_id))) continue;
            Game g = game_of(server, sent);
            if (follows) g.step = Step::Coming;
            (follows ? going : deciding).push_back(std::move(g));
        }
    }
    std::ranges::stable_sort(deciding, std::greater<>(), &Game::sent);
    std::ranges::stable_sort(going, std::greater<>(), &Game::sent);
    deciding.insert(deciding.end(), std::make_move_iterator(going.begin()), std::make_move_iterator(going.end()));
    return deciding;
}

size_t to_decide()
{
    return (size_t)std::ranges::count_if(games(), [](const Game& g) { return g.step != Step::Coming; });
}

Room room()
{
    const installed_flow::Space space = installed_flow::space();
    Room                        r{ .known = space.known, .total = space.total, .free = space.free };
    for (const download::Job& j : download_flow::jobs()) {
        if (j.state == download::State::Done || j.state == download::State::Failed || j.internal) continue;
        const uint64_t whole = std::max(j.total, j.size);
        r.coming += whole - std::min(whole, j.done);
    }
    r.free -= std::min(r.free, r.coming);
    return r;
}

void take(Game game)
{
    if (ui::refuse_read_only()) return;
    klog::info("sent", "{}: {:016X} accepted, {} item(s), {} byte(s)", game.id, game.title_id, game.items.size(), game.size);
    if (!game.found.data) return ui::notify("pulka/sent/reading"_i18n);
    sent_games::Of& of = s_book.of(game.server.uid);
    switch (fetch(game, of)) {
    case Fetched::In:
        keep();
        ask(game.server);
        ui::notify(aurore::getStr("pulka/downloads/added_game", game.name));
        break;
    case Fetched::Asked: break;   // still to decide until the answer
    case Fetched::No: library_flow::take(*game.found.data, game.items); break;   // says why nothing went in
    }
    settle();
}

void refuse(Game game)
{
    klog::info("sent", "{}: {:016X} refused", game.id, game.title_id);
    answer(game, "declined");
}

void no_room(Game game)
{
    klog::info("sent", "{}: {:016X} refused for want of room", game.id, game.title_id);
    answer(game, "failed", "space");
}

void seen()
{
    if (app::read_only()) return;
    std::set<std::string> due;
    std::vector<Server>   servers = signed_in();
    for (const Server& server : servers) {
        const auto it = s_states.find(server.uid);
        if (it == s_states.end()) continue;
        sent_games::Of& of = s_book.of(server.uid);
        for (SentGame& g : it->second.open) {
            if (g.state != "waiting" || of.decided(g.id)) continue;
            g.state = "seen";
            of.say(g.id, "seen");
            due.insert(server.uid);
        }
    }
    if (due.empty()) return;
    keep();
    for (const Server& server : servers)
        if (due.contains(server.uid)) ask(server);
}

bool offered_by(const Server& server)
{
    const auto it = s_states.find(server.uid);
    return !server.uid.empty() && switched_on(server) && it != s_states.end() && (it->second.got == SentLook::Got::Yes || it->second.got == SentLook::Got::Again);
}

bool again(const Server& server)
{
    const auto it = s_states.find(server.uid);
    return it != s_states.end() && it->second.got == SentLook::Got::Again;
}

std::vector<Server> offering()
{
    std::vector<Server> out = signed_in();
    std::erase_if(out, [](const Server& s) { return !offered_by(s); });
    return out;
}

std::string accept_text(const Server& server)
{
    const sent_games::Of* of = s_book.find(server.uid);
    return aurore::getStr(accept_key(of ? of->accept : "ask"));
}

void choose(const Server& server)
{
    if (ui::refuse_read_only()) return;
    if (again(server)) return account_flow::sign_in_again(server);
    const std::string       now    = s_book.of(server.uid).accept;
    const bool              capped = state_of(server.uid).capped;
    std::vector<ui::Choice> lines;
    for (const char* accept : sent_games::ACCEPTS) {
        if (capped && std::string_view(accept) == "auto") continue;
        const bool on = now == accept;
        lines.emplace_back(aurore::getStr(accept_key(accept)), [server, accept]() { set_accept(server, accept); },
                           std::string_view(accept) == "auto" ? "download" : std::string_view(accept) == "none" ? "lock" : "eye",
                           on ? "pulka/sent/chosen"_i18n : "", "", on ? ui::Choice::Tone::ON : ui::Choice::Tone::PLAIN);
    }
    // Said where it is chosen: the server learns what becomes of each (L-23.1-3)
    safe_sheet::open("pulka/sent/title"_i18n, lines,
                     aurore::getStr("pulka/sent/accept_about", server.name) + (capped ? " " + "pulka/sent/accept_capped"_i18n : ""));
}

void choose()
{
    const std::vector<Server> servers = offering();
    if (servers.empty()) return;
    if (servers.size() == 1) return choose(servers.front());
    std::vector<ui::Choice> lines;
    for (const Server& s : servers) lines.emplace_back(s.name, [s]() { choose(s); }, "server", accept_text(s));
    safe_sheet::open("pulka/sent/title"_i18n, lines);
}

int listen(std::function<void()> fn)
{
    s_listeners.push_back({ s_next_listener, std::move(fn) });
    return s_next_listener++;
}

void unlisten(int id)
{
    std::erase_if(s_listeners, [id](const Listener& l) { return l.id == id; });
}

}   // namespace sent_games_flow
