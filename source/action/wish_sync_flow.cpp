// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/wish_sync_flow.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <map>
#include <optional>
#include <string_view>
#include <utility>

#include <aurore.hpp>

#include "action/account_flow.hpp"
#include "action/insights.hpp"
#include "action/notices.hpp"
#include "action/safe_sheet.hpp"
#include "action/wishlist.hpp"
#include "app.hpp"
#include "core/platform.h"
#include "core/sysinfo.h"
#include "lantern_app/wishes.hpp"
#include "lantern_kit/platform.hpp"
#include "library/wish_book.hpp"
#include "ui/ui.hpp"
#include "util/services.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"
#include "util/title_id.hpp"

using namespace aurore::literals;
using lantern_app::WishLook;
using lantern_kit::Server;
using wish_book::Choice;
using Clock = std::chrono::steady_clock;

namespace wish_sync_flow
{

namespace
{
constexpr auto        LOOK_EVERY = std::chrono::minutes(5);    // of a list shared
constexpr auto        ASK_EVERY  = std::chrono::minutes(60);   // of a server that is not, or not yet
constexpr auto        RETRY      = std::chrono::seconds(50);   // each minute of the main screen
constexpr std::time_t WOKE       = 3 * 60;   // seconds between two minutes of the main screen: it slept, or was elsewhere
constexpr const char* NOTICE     = "wishes.";

struct State   // of a server, in this run
{
    unsigned                         turn = 0;   // an answer to an older access, or to an older choice, is dropped
    WishLook::Got                    got = WishLook::Got::NoAnswer;
    bool                             asking = false, ask_again = false;
    bool                             full = false;      // the server's list has no room
    size_t                           no_room = 0;       // games of it this console's list has no room for
    std::optional<Clock::time_point> looked;
};

bool                         s_started = false;
bool                         s_loaded = false;
bool                         s_newer = false;   // the file is of a newer Pulka: nothing is written
std::function<void()>        s_open;
std::map<std::string, State> s_states;          // by the server's uid
wish_book::Book              s_book;
std::string                  s_before;          // the file's text, for the keys to keep
std::vector<uint64_t>        s_games;           // the wish list as it was last seen
std::time_t                  s_ticked = 0;
unsigned                     s_turns = 0;
Listeners                    s_listeners;

int64_t now_ms()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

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

const State* known(const Server& server)
{
    const auto it = s_states.find(server.uid);
    return server.uid.empty() || it == s_states.end() ? nullptr : &it->second;
}

Choice choice_of(const Server& server)
{
    const wish_book::Of* of = s_book.find(server.uid);
    return of ? of->choice : Choice::Unanswered;
}

bool playing()
{
    SysInfo sys = {};
    sysinfo_get(&sys);
    return sys.applet_mode && platform_game_open(nullptr);
}

void keep()
{
    if (s_newer) return klog::debug("wishes", "wish_sync.json is of a newer version: not written");
    ui::save_later("wishes", wish_book::file(), s_book.to_json(s_before));
}

void tell_bell(const Server& server)
{
    const std::string id = NOTICE + server.id;
    const State*      s  = known(server);
    if (!s || s->got != WishLook::Got::Yes || choice_of(server) != Choice::Unanswered) return notices::resolved(id);
    const bool erased = s_book.of(server.uid).erased;
    notices::set(id, notices::Level::Info, aurore::getStr(erased ? "pulka/wishes/notice_erased" : "pulka/wishes/notice", server.name),
                 erased ? "pulka/wishes/notice_erased_detail"_i18n : "pulka/wishes/notice_detail"_i18n, "pulka/wishes/see"_i18n,
                 [server]() { choose(server); }, server.uid + (erased ? ":erased" : ""));
}

void changed(const Server& server)
{
    tell_bell(server);
    s_listeners.notify();
}

void ask(const Server& server);

// The list became `now`: what differs is told to every server it is shared
// with but `from`, where the change comes from.
void compare(const std::vector<uint64_t>& now, const std::string& from)
{
    if (now == s_games) return;
    const std::vector<uint64_t> before = std::exchange(s_games, now);
    bool                        any    = false;
    std::vector<Server>         due;
    for (const Server& server : signed_in()) {
        if (server.uid == from || choice_of(server) != Choice::On) continue;
        wish_book::Of& of = s_book.of(server.uid);
        of.compare(before, now, now_ms());
        klog::debug("wishes", "{} change(s) to tell a server", of.changes.size());
        any = true;
        due.push_back(server);
    }
    if (any) keep();
    for (const Server& server : due) ask(server);
}

// ------------------------------------------------------------ the server

// What came from the account, in one toast.
void tell_arrived(const std::vector<uint64_t>& before, const std::vector<uint64_t>& games)
{
    std::vector<uint64_t> fresh;
    std::ranges::copy_if(games, std::back_inserter(fresh), [&](uint64_t id) { return !std::ranges::contains(before, id); });
    if (fresh.empty()) return;
    const std::string one = s_book.name_of(fresh.front());
    ui::notify(fresh.size() == 1 ? aurore::getStr("pulka/wishes/arrived_one", one.empty() ? insights::name_of(fresh.front()) : one)
                                 : aurore::getStr("pulka/wishes/arrived", fresh.size()));
}

void take_answer(const Server& server, const WishLook& look)
{
    State&     state = state_of(server.uid);
    const bool was   = offered_by(server);
    if (look.got == WishLook::Got::NoAnswer) return;
    state.got = look.got;
    if (look.got == WishLook::Got::Yes) {
        wish_book::Of& of = s_book.of(server.uid);
        state.full        = look.full;
        if (look.gone) {
            klog::warn("wishes", "the account's list was deleted there: nothing goes back, the player is asked again");
            of.was_erased();
            keep();
        } else if (look.erased) {
            of.erase = false;
            of.generation.clear();
            keep();
            ui::notify(aurore::getStr("pulka/wishes/erased", server.name), ui::Toast::Done);
        } else if (look.read) {
            const std::vector<uint64_t> before = wishlist::games();
            std::vector<uint64_t>       games  = before;
            state.no_room = of.take(look.whole, look.said, &games, wishlist::MAX_GAMES);
            of.told(look.done);
            state.no_room += of.take(false, look.kept, &games, wishlist::MAX_GAMES);
            of.generation = look.generation;
            // Those left out come once there is room: the list is read whole until then
            of.rev = state.no_room ? std::nullopt : std::optional(look.rev);
            if (state.no_room) klog::warn("wishes", "{} game(s) of the account's list not taken: this console's is full", state.no_room);
            keep();
            if (games != before) {
                klog::info("wishes", "the list follows the account's: {} game(s), {} before", games.size(), before.size());
                compare(games, server.uid);
                wishlist::replace(games);
                tell_arrived(before, games);
            }
        }
    }
    if (was != offered_by(server)) ui::refresh_shown_tab();
}

void ask(const Server& server)
{
    if (!s_started || s_newer || wishlist::newer()) return;
    // Turned off on its page: not asked; the changes to tell it are still noted.
    if (!services::on(server.uid, services::Extra::WISHES)) return;
    State& state = state_of(server.uid);
    if (state.asking) {
        state.ask_again = true;
        return;
    }
    if (app::read_only() || playing()) return klog::debug("wishes", "not now: read-only, or a game is open");
    state.asking = true;
    state.looked = Clock::now();
    const wish_book::Of             mine = s_book.of(server.uid);
    std::map<uint64_t, std::string> names;
    for (const wish_book::Change& c : mine.changes)
        if (const std::string name = c.wished ? insights::name_of(c.id) : ""; !name.empty() && name != title_id::text(c.id)) names[c.id] = name;
    ui::in_background("Wishes", [server, mine, names = std::move(names), turn = state.turn]() {
        lantern_kit::Platform platform;
        const WishLook        look = lantern_app::look_at_wishes(server, mine, names, platform.env(), platform.store());
        if (ui::quitting()) return;
        aurore::sync([server, turn, look]() {
            const auto it = s_states.find(server.uid);
            if (it == s_states.end() || it->second.turn != turn) return klog::debug("wishes", "an answer to an older access or choice: dropped");
            it->second.asking = false;
            const bool more   = std::exchange(it->second.ask_again, false);
            take_answer(server, look);
            changed(server);
            if (more && look.got == WishLook::Got::Yes) ask(server);
        });
    });
}

// Something is still to be said to it.
bool owes(const std::string& uid)
{
    const wish_book::Of* of = s_book.find(uid);
    return of && (of->erase || (of->choice == Choice::On && !of->changes.empty()));
}

// ------------------------------------------------------------ the choice

// What is on its way belongs to the choice before.
void choose_now(const Server& server, const std::function<void(wish_book::Of&)>& say)
{
    if (ui::refuse_read_only()) return;
    say(s_book.of(server.uid));
    State& state = state_of(server.uid);
    state.turn   = ++s_turns;
    state.asking = state.ask_again = state.full = false;
    state.no_room = 0;
    keep();
    ask(server);
    changed(server);
    ui::refresh_shown_tab();
}

void agree(const Server& server)
{
    klog::info("wishes", "the player shares the wish list with a server's account, {} game(s) here", wishlist::games().size());
    choose_now(server, [](wish_book::Of& of) { of.agree(wishlist::games(), now_ms()); });
    ui::notify(aurore::getStr("pulka/wishes/started", server.name), ui::Toast::Done);
}

void stop(const Server& server, bool erase)
{
    klog::info("wishes", "the wish list is no longer shared with a server, its copy to be deleted: {}", erase);
    choose_now(server, [erase](wish_book::Of& of) { of.refuse(erase); });
}
}   // namespace

void load()
{
    if (std::exchange(s_loaded, true)) return;
    std::string text;
    if (!paths::read_file(wish_book::file(), text)) return;
    s_newer = wish_book::Book::newer(text);
    if (s_newer) klog::warn("wishes", "wish_sync.json is of a newer version: left alone, nothing is shared");
    else if (!s_book.from_json(text)) klog::warn("wishes", "wish_sync.json cannot be read: read as empty");
    else s_before = std::move(text);
}

void start(std::function<void()> open)
{
    load();
    s_open    = std::move(open);
    s_games   = wishlist::games();
    s_started = true;
    wishlist::listen([]() { compare(wishlist::games(), ""); });
    klog::debug("wishes", "start: {} server(s) signed in to, {} game(s) wished for", signed_in().size(), s_games.size());
    tick();
}

void tick()
{
    if (!s_started) return;
    const std::time_t now  = std::time(nullptr);
    const bool        woke = s_ticked && now - s_ticked > WOKE;
    s_ticked = now;
    for (const Server& server : signed_in()) {
        const State& s     = state_of(server.uid);
        const bool   on    = choice_of(server) == Choice::On;
        const auto   every = on || s.got == WishLook::Got::NoAnswer ? Clock::duration(LOOK_EVERY) : Clock::duration(ASK_EVERY);
        const auto   since = s.looked ? Clock::now() - *s.looked : every;
        if (since >= every || (woke && on) || (owes(server.uid) && since >= RETRY)) ask(server);
    }
}

void look()
{
    if (!s_started) return;
    klog::debug("wishes", "looked at now: the list is shown");
    for (const Server& server : signed_in())
        if (choice_of(server) == Choice::On) ask(server);
}

void renew(const Server& server)
{
    if (server.uid.empty()) return;
    klog::debug("wishes", "a new access: what it may do is read again");
    s_states.erase(server.uid);
    const auto all = signed_in();
    if (const Server* now = lantern_kit::find_server(all, server.id); s_started && now) ask(*now);
}

void forget(const Server& server)
{
    if (server.uid.empty()) return;
    klog::debug("wishes", "all of a server forgotten, this console's list kept");
    s_states.erase(server.uid);
    if (s_book.find(server.uid)) {
        s_book.forget(server.uid);
        keep();
    }
    changed(server);
}

bool offered_by(const Server& server)
{
    const State* s = known(server);
    return s && !s_newer && services::on(server.uid, services::Extra::WISHES) && (s->got == WishLook::Got::Yes || s->got == WishLook::Got::Again);
}

bool again(const Server& server)
{
    const State* s = known(server);
    return s && s->got == WishLook::Got::Again;
}

std::vector<Server> offering()
{
    std::vector<Server> out = signed_in();
    std::erase_if(out, [](const Server& s) { return !offered_by(s); });
    return out;
}

bool on(const Server& server) { return choice_of(server) == Choice::On; }

bool to_answer(const Server& server) { return offered_by(server) && !again(server) && choice_of(server) == Choice::Unanswered; }

std::string state_text(const Server& server)
{
    if (choice_of(server) != Choice::On) return "pulka/wishes/off"_i18n;
    const State* s = known(server);
    if (s && s->full) return "pulka/wishes/server_full"_i18n;
    if (s && s->no_room) return aurore::getStr("pulka/wishes/no_room", s->no_room);
    return owes(server.uid) ? "pulka/wishes/waiting"_i18n : "pulka/wishes/on"_i18n;
}

void choose(const Server& server, bool from_list)
{
    if (ui::refuse_read_only()) return;
    if (again(server)) return account_flow::sign_in_again(server);
    std::vector<ui::Choice> lines;
    if (on(server)) {
        if (!from_list) lines.emplace_back("pulka/wishes/see_list"_i18n, []() { if (s_open) s_open(); }, "heart", state_text(server));
        lines.emplace_back("pulka/wishes/stop"_i18n, [server]() { stop(server, false); }, "stop", "pulka/wishes/stop_detail"_i18n);
        lines.emplace_back("pulka/wishes/stop_erase"_i18n, [server]() { stop(server, true); }, "trash", "pulka/wishes/stop_erase_detail"_i18n, "",
                           ui::Choice::Tone::DANGER);
        return safe_sheet::open("pulka/wishes/title"_i18n, lines, aurore::getStr("pulka/wishes/on_about", server.name));
    }
    lines.emplace_back("pulka/wishes/agree"_i18n, [server]() { agree(server); }, "heart");
    lines.emplace_back("pulka/wishes/refuse"_i18n, [server]() { stop(server, false); }, "lock");
    // Which list, to which server, and what comes of it (L-20.1-1)
    safe_sheet::open("pulka/wishes/title"_i18n, lines, aurore::getStr("pulka/wishes/about", server.name));
}

void choose()
{
    const std::vector<Server> servers = offering();
    if (servers.empty()) return;
    if (servers.size() == 1) return choose(servers.front());
    std::vector<ui::Choice> lines;
    for (const Server& s : servers) lines.emplace_back(s.name, [s]() { choose(s); }, "server", state_text(s));
    safe_sheet::open("pulka/wishes/title"_i18n, lines);
}

std::string name_of(uint64_t title_id)
{
    load();
    return s_book.name_of(title_id);
}

int listen(std::function<void()> fn) { return s_listeners.listen(std::move(fn)); }

void unlisten(int id) { s_listeners.unlisten(id); }

}   // namespace wish_sync_flow
