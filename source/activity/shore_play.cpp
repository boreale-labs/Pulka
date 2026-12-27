// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "activity/shore_play.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/ui/mosaic.hpp>

#include "action/charts_flow.hpp"
#include "action/download_flow.hpp"
#include "action/game_page.hpp"
#include "action/nlib_flow.hpp"
#include "action/sent_games_flow.hpp"
#include "activity/search_activity.hpp"
#include "activity/sent_games_activity.hpp"
#include "activity/storage_activity.hpp"
#include "activity/tabs.hpp"
#include "activity/wishes_activity.hpp"
#include "lantern_kit/servers.hpp"
#include "library/titles.hpp"
#include "tab/shelf_choice.hpp"
#include "tab/tab_base.hpp"
#include "ui/shown_kinds_text.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_parts.hpp"

using namespace aurore::literals;
namespace scene_ = horizon_scene;

namespace
{
constexpr float  SHORE = 432;                       // the banner's
constexpr float  KEYS_TOP = 312, NAMES_TOP = 450, COVERS_TOP = 454;
constexpr float  NAMES_H = 34;
constexpr float  HEAD_ROOM = 760;
constexpr size_t MOST = 6;                          // covers of a list, before the tile that says how many more

constexpr const char* SENT = "sent";                // the list of the games sent to this console
constexpr const char* WISHED = "wished";            // the wish list: its last tile opens it whole

// The list shown last, for this run.
std::string s_list;

bool installed(uint64_t id)
{
    return library_flow::installed()->contains(id);
}

// What of a game may be got from its server, and only an update of it.
struct Offer
{
    std::vector<size_t> items;
    bool                update_only = false;
};

Offer offer_of(const insights::Pick& found, bool on_console)
{
    Offer o;
    if (!found.data) return o;
    o.items = library_flow::missing_of(*found.data, found.index);
    o.update_only = on_console && o.items.size() == 1 && (long)o.items.front() == library::latest_update(found.title());
    return o;
}

// Words a finger can press: in a box, since Aurore looks for a touch in the
// boxes and in what takes the focus, and a label is neither
aurore::Box* pressed(aurore::Label* words, std::function<void()> run)
{
    auto* box = new aurore::Box();
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->addView(words);
    box->addGestureRecognizer(new aurore::TapGestureRecognizer([run = std::move(run)](aurore::TapGestureStatus status, aurore::Sound* sound) {
        if (status.state != aurore::GestureState::END) return;
        if (sound) *sound = aurore::SOUND_FOCUS_CHANGE;
        aurore::sync(run);   // it may remove the view touched
    }));
    return box;
}
}   // namespace

ShorePlay::ShorePlay(shore_parts::Home screen, horizon_scene::Canvas& laid, horizon_scene::Scene& behind)
    : home(std::move(screen)), canvas(laid), scene(behind), sky(behind, SHORE, [this]() { this->wear(); })
{
    this->refresh();
    // Asked for, or installed: said on the game chosen
    this->listener = download_flow::listen(ui::guarded(this->alive, [this]() {
        const Item* item = this->chosen();
        if (item && download_flow::holds(item->id) != this->waiting) this->show_game();
    }));
    this->sent_listener = sent_games_flow::listen(ui::guarded(this->alive, [this]() { this->refresh(); }));
}

ShorePlay::~ShorePlay()
{
    download_flow::unlisten(this->listener);
    sent_games_flow::unlisten(this->sent_listener);
    *this->alive = false;
}

std::vector<ShorePlay::List> ShorePlay::read() const
{
    const auto        snap = insights::now();
    std::vector<List> out;
    const auto lacks = [](const insights::Pick& found) { return found.data ? library_flow::missing_of(*found.data, found.index).size() : 0; };
    const auto played = [&](const insights::Played& p, std::string line) {
        return Item{ p.game.game.id, p.name, std::move(line), p.found, p.game.icon, true, lacks(p.found) };
    };
    const auto served = [&](const insights::Pick& p, std::string line) {
        const bool here = installed(p.title().id);
        return Item{ p.title().id, p.title().name, std::move(line), p, nullptr, here, here ? lacks(p) : 0 };
    };
    const auto add = [&out](const char* id, const std::string& name, std::vector<Item> items) {
        if (!items.empty()) out.push_back({ id, name, std::move(items) });
    };
    const auto first = [](const auto& from, const auto& make) {
        std::vector<Item> items;
        for (size_t i = 0; i < from.size() && i < MOST; i++) items.push_back(make(from[i]));
        return items;
    };

    // Waiting for a yes or a no: before everything else
    std::vector<Item> sent;
    for (const sent_games_flow::Game& g : sent_games_flow::games()) {
        if (g.step == sent_games_flow::Step::Coming || sent.size() >= MOST) continue;
        sent.push_back({ g.title_id, g.name, aurore::getStr("pulka/sent/from", g.by.empty() ? g.server.name : g.by), g.found, nullptr, false, 0 });
    }
    add(SENT, "pulka/sent/home"_i18n, std::move(sent));
    add("recent", "pulka/home/recent"_i18n, first(snap->recent, [&](const insights::Played& p) {
        std::string line = game_parts::since_text(p.game.last_played);
        if (p.game.play_s) line += (line.empty() ? "" : " · ") + installed_flow::play_text(p.game.play_s);
        return played(p, line);
    }));
    add("tonight", "pulka/home/tonight"_i18n, first(snap->tonight, [&](const insights::Played& p) {
        return played(p, "pulka/home/tonight_line"_i18n + " · " + aurore::getStr("pulka/game/critics_score", p.figure));
    }));
    std::vector<Item> wished;
    for (const insights::Wished& w : snap->wished) {
        if (w.installed || wished.size() >= MOST) continue;
        wished.push_back({ w.id, w.name, w.found.data ? library_flow::server_of(*w.found.data, w.found.index).server.name : "pulka/home/wish_waiting"_i18n, w.found,
                           nullptr, false, 0 });
    }
    add(WISHED, "pulka/home/wishlist"_i18n, std::move(wished));
    add("like", "pulka/home/for_you"_i18n, first(snap->like, [&](const insights::Suggested& s) {
        return served(s.pick, insights::reason_text(s.reason).first);
    }));
    if (const auto charts = charts_flow::lists(); const charts_flow::List* chart = charts_flow::shown(*charts)) {
        std::vector<Item> items;
        for (size_t i = 0; i < chart->games.size() && i < MOST; i++)
            items.push_back(served(chart->games[i].pick, charts_flow::title(*chart) + " · " + aurore::getStr("pulka/charts/place", i + 1)));
        add("charts", "pulka/charts/title"_i18n, std::move(items));
    }
    // What a console with nothing played yet still has to show
    if (std::ranges::count_if(out, [](const List& l) { return l.id != SENT && l.id != WISHED; }) < 4)
        add("newest", "pulka/home/newest"_i18n, first(snap->added.empty() ? snap->newest : snap->added, [&](const insights::Pick& p) {
            const uint32_t since = snap->added.empty() ? 0 : insights::first_seen(p);
            return served(p, since ? game_parts::added_text(since) : "");
        }));
    return out;
}

void ShorePlay::refresh()
{
    perf::Timed timed("Home refresh");   // the diagnostic report's timings
    const auto snap = insights::now();
    if (!snap->console_games && lantern_kit::load_servers().empty()) {
        if (!this->welcoming || !this->head) this->welcome();
        return;
    }
    std::vector<List> now = this->read();
    std::string       told = std::format("{} {} {} {} {}|", snap->server_games, snap->space.free / 100000000, snap->updates, snap->home_titles, config::get().home_kinds);
    for (const List& list : now) {
        told += list.id + ":";
        for (const Item& item : list.items) told += std::format("{:x}.{}.{},", item.id, item.installed, item.lacking);
    }
    if (this->covers && told == this->key) return;
    klog::debug("home", "shore: {} list(s), {} game(s) on the servers, {} update(s)", now.size(), snap->server_games, snap->updates);
    const uint64_t    game = this->chosen() ? this->chosen()->id : 0;
    const std::string list = this->at < this->lists.size() ? this->lists[this->at].id : s_list;
    this->key = std::move(told);
    this->lists = std::move(now);
    const auto same = std::ranges::find(this->lists, list, &List::id);
    this->at = same == this->lists.end() ? 0 : (size_t)(same - this->lists.begin());

    if (!this->covers || this->welcoming) {
        const bool focused = this->canvas.isChildFocused();
        this->canvas.clearViews();
        this->welcoming = false;
        this->head = this->canvas.headline(scene_::Headline::Kind::NAME);
        this->head->set_room(HEAD_ROOM);
        this->keys = this->canvas.row(KEYS_TOP);
        this->to_get = new shore_parts::KeyPill(aurore::BUTTON_X, [this]() { this->get(); });
        this->page = new shore_parts::KeyPill(aurore::BUTTON_A, [this]() { this->open_page(); });
        this->keys->addView(this->to_get);
        this->keys->addView(this->page);
        this->covers = new CoverRow();
        this->canvas.put(this->covers, COVERS_TOP);
        this->covers->setPositionRight(0);
        this->covers->on_choose = [this]() { this->show_game(); };
        this->covers->on_open = [this]() { this->open_page(); };
        this->names = new horizon_parts::Actions();   // over the covers: a finger reaches them
        this->names->setHeight(aurore::dp(NAMES_H));
        this->names->setGap(aurore::dp(26));
        this->canvas.put(this->names, NAMES_TOP);
        this->names->setPositionLeft(aurore::dp(scene_::SIDES + CoverRow::NEXT));
        if (focused) aurore::Application::giveFocus(this->covers);
    }
    this->set_keys();   // − says how many updates there are
    this->show_lists(game);   // back on the game it was on
    this->show_game();
}

void ShorePlay::welcome()
{
    klog::debug("home", "shore: no game and no server, welcome shown");
    this->canvas.clearViews();
    this->welcoming = true;
    this->lists.clear();
    this->covers = nullptr;
    this->sky.show(0);
    this->head = this->canvas.headline(scene_::Headline::Kind::NAME);
    this->head->set_room(900);
    this->head->set("pulka/home/welcome_title"_i18n, "", "");
    aurore::Label* text = scene_::words("pulka/home/welcome_text"_i18n, 21, "cadran/text2");
    text->setShrinkToFit(false);
    text->setSingleLine(false);
    text->setMaxWidth(aurore::dp(760));
    text->setMaxHeight(aurore::View::AUTO);
    text->setMarginTop(aurore::dp(12));
    this->head->addView(text);
    this->canvas.house();
    aurore::Box* row = this->canvas.row(530);
    const auto   saved = [](const std::string&) { insights::refresh(); };
    row->addView(shore_parts::filled("add_server", "server", "pulka/library/add_server"_i18n, [saved]() { library_flow::add(saved); }));
    row->addView(scene_::button("discover", "search", "pulka/library/discover"_i18n, [saved]() { library_flow::discover(saved); }));
}

const ShorePlay::Item* ShorePlay::chosen() const
{
    if (!this->covers || this->at >= this->lists.size() || this->covers->on_more()) return nullptr;
    const auto& items = this->lists[this->at].items;
    return this->covers->chosen() < items.size() ? &items[this->covers->chosen()] : nullptr;
}

void ShorePlay::show_lists(uint64_t game)
{
    this->names->reset();
    if (this->lists.size() > 1) {
        // Up and Down change the list: nothing else on the screen would say it
        aurore::Label* arrows = scene_::words(aurore::Hint::getKeyIcon(aurore::BUTTON_UP) + aurore::Hint::getKeyIcon(aurore::BUTTON_DOWN), 22, "cadran/text2");
        arrows->setId("home/lists_keys");
        this->names->add(arrows);
    }
    for (size_t i = 0; i < this->lists.size(); i++) {
        const bool     on = i == this->at;
        aurore::Label* name = scene_::words(this->lists[i].name, on ? 24 : 19, on ? "cadran/text" : "cadran/text2", on);
        name->setMaxWidth(aurore::dp(420));
        if (on)
            this->names->add(name);
        else
            this->names->add(pressed(name, ui::guarded(this->alive, [this, i]() { this->change_list((int)i - (int)this->at); })));
    }
    this->names->add(scene_::spacer());
    const installed_flow::Space space = insights::now()->space;
    this->room = nullptr;
    if (space.known) {
        const bool full = insights::nearly_full(space);
        this->room = pressed(scene_::words(aurore::getStr("pulka/shore/free", library_flow::size_text(space.free)), 18, full ? "cadran/amber" : "cadran/text2"),
                             []() { StorageActivity::open(); });
        this->names->add(this->room);
        this->names->may_go({ this->room });
    }
    // The names furthest from the one shown go next
    const size_t before = this->lists.size() > 1 ? 1 : 0;
    for (size_t i = this->lists.size(); i-- > 0;)
        if (i != this->at) this->names->may_go({ this->names->getChildren()[before + i] });
    this->show_covers(game);
}

void ShorePlay::show_covers(uint64_t game)
{
    std::vector<CoverRow::Cover> pictures;
    size_t                       chosen_at = 0;
    if (this->at < this->lists.size())
        for (const Item& item : this->lists[this->at].items) {
            if (game && item.id == game) chosen_at = pictures.size();
            pictures.push_back({ item.id, [id = item.id, icon = item.icon](library_icons::Done done) { shore_parts::cover_of(id, icon, std::move(done)); },
                                 item.installed && item.lacking > 0 });
        }
    const auto   snap = insights::now();
    const size_t shown = pictures.size();
    const size_t games = this->of_console() ? snap->home_titles : std::max(snap->server_games, snap->console_games);
    if (this->on_list(WISHED)) return this->covers->set(std::move(pictures), chosen_at, std::format("{}", snap->wished.size()), "pulka/wishes/more"_i18n);
    const bool   more = games > shown && !this->on_list(SENT);
    const auto   kinds = shown_kinds::of_word(config::get().home_kinds);
    this->covers->set(std::move(pictures), chosen_at, more ? std::format("+{}", games - shown) : "",
                      snap->server_games && !this->of_console() ? "pulka/shore/more_server"_i18n
                      : shelf_choice::home_more(kinds));
}

bool ShorePlay::change_list(int by)
{
    const long to = (long)this->at + by;
    if (!by || to < 0 || to >= (long)this->lists.size()) return false;
    klog::info("home", "shore: list '{}'", this->lists[(size_t)to].id);
    this->at = (size_t)to;
    s_list = this->lists[this->at].id;
    this->show_lists();
    this->show_game();
    return true;
}

void ShorePlay::show_game()
{
    const Item* item = this->chosen();
    this->details.cancel();
    if (!item) {
        const auto snap = insights::now();
        this->waiting = false;
        const bool list = this->on_list(WISHED);
        if (list) this->head->set("pulka/home/wishlist"_i18n, "pulka/wishes/none_text"_i18n, "");
        else
            this->head->set(shelf_choice::home_all(this->of_console() ? shown_kinds::of_word(config::get().home_kinds) : shown_kinds::Kinds::Games),
                            this->of_console() ? shelf_choice::home_count(shown_kinds::of_word(config::get().home_kinds), snap->home_titles) + " · " + "pulka/installed/summary"_i18n
                            : snap->server_games ? aurore::getStr("pulka/home/server_games", snap->server_games) : "",
                            snap->loading ? "pulka/library/loading"_i18n : "");
        this->to_get->set("");
        this->page->set(list ? "pulka/wishes/see_list"_i18n : "pulka/shore/see"_i18n);
        this->sky.show(0);
        this->wear();
        return;
    }
    const library::Facts f = nlib_flow::facts(item->id);
    std::string          about = f.publisher;
    for (const std::string& g : f.categories)
        if (g != "Other") {
            if (nlib_flow::genre_name(g) == item->line) break;   // why it is suggested, said under it
            about += (about.empty() ? "" : " · ") + nlib_flow::genre_name(g);
            break;
        }
    this->waiting = download_flow::holds(item->id);
    this->head->set(item->name, about, this->under(*item));
    const Offer offer = offer_of(item->found, item->installed);
    const char* words = !item->installed ? "pulka/shore/install" : offer.update_only ? "pulka/shore/update" : "pulka/shore/complete";
    this->to_get->set(offer.items.empty() || this->waiting || this->on_list(SENT) ? "" : aurore::getStr(words, library_flow::size_text(library_flow::size_of(*item->found.data, offer.items))));
    this->page->set(this->on_list(SENT) ? "pulka/sent/see"_i18n
                    : this->on_list(WISHED) && !item->found.data ? "pulka/wishes/see_list"_i18n : "pulka/shore/page"_i18n);
    this->sky.show(item->id);
    this->wear();
    // Its introduction, once the choice rests on it
    this->details.run([this, id = item->id]() {
        nlib_flow::details(id, ui::guarded(this->alive, [this, id](const std::shared_ptr<const titledb::Details>& d) {
            const Item* now = this->chosen();
            if (d && !d->intro.empty() && now && now->id == id) this->head->set(now->name, d->intro, this->under(*now));
        }));
    });
}

// Light words over a banner, whatever the theme; the theme's own under the shore.
void ShorePlay::wear()
{
    for (aurore::View* view : { (aurore::View*)this->head, (aurore::View*)this->keys })
        if (view) horizon_parts::wear_night(view, this->scene.night());
    if (*this->home) (*this->home)->dress_bar();
}

void ShorePlay::set_keys()
{
    CoverRow* row = this->covers;
    row->registerAction("", aurore::BUTTON_NAV_UP, [this](aurore::View*) { return this->change_list(-1); }, true);
    row->registerAction("", aurore::BUTTON_NAV_DOWN, [this](aurore::View*) { return this->change_list(1); }, true);
    row->registerAction("pulka/shore/install_short"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        this->get();
        return true;
    }, true);
    row->registerAction("pulka/home/search"_i18n, keys::SEARCH, [](aurore::View*) {
        klog::info("home", "R3: search");
        aurore::sync([]() { SearchActivity::ask(); });
        return true;
    });
    // −: Preferences, said by the row itself: a hint of the screen's own is
    // left out of a full footer, and the bell of the header already counts the
    // notifications.
    const auto preferences = [](aurore::View*) {
        klog::info("home", "-: opening Preferences");
        ui::open_tab(tabs::preferences);
        return true;
    };
    row->registerAction("pulka/tabs/preferences"_i18n, keys::PREFERENCES, preferences);
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    row->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_MINUS), preferences);
#endif
    // ZR: everything that has an update. With none, the key does nothing and
    // is not in the footer.
    const size_t updates = insights::now()->updates;
    row->registerAction(aurore::getStr("pulka/shore/update_all", updates), keys::UPDATE_ALL, [](aurore::View*) {
        const size_t count = insights::now()->updates;
        klog::info("home", "ZR: {} update(s) to get", count);
        if (count) insights::update_all();
        return true;
    }, !updates);
}

bool ShorePlay::on_list(const char* id) const
{
    return this->at < this->lists.size() && this->lists[this->at].id == id;
}

bool ShorePlay::of_console() const
{
    return this->at < this->lists.size() && (this->lists[this->at].id == "recent" || this->lists[this->at].id == "tonight");
}

std::string ShorePlay::under(const Item& item) const
{
    if (!this->waiting) return item.line;
    return (item.line.empty() ? "" : item.line + " · ") + "pulka/shore/in_downloads"_i18n;
}

void ShorePlay::open_games()
{
    if (this->on_list(WISHED)) return WishesActivity::open();
    // Where the tile says the others are
    if (insights::now()->server_games && !this->of_console()) return ui::open_tab(tabs::catalogue);
    // The Library on what Home shows
    const auto kinds = shown_kinds::of_word(config::get().home_kinds);
    shelf_choice::library().homebrew = kinds == shown_kinds::Kinds::Homebrews;
    shelf_choice::library().games_only = kinds == shown_kinds::Kinds::Games;
    ui::open_tab(tabs::library);
}

void ShorePlay::open_page()
{
    const Item* item = this->chosen();
    if (!item) return aurore::sync(ui::guarded(this->alive, [this]() { this->open_games(); }));   // its views go with it
    klog::info("home", "A: page of {:016X}", item->id);
    if (this->on_list(SENT)) SentGamesActivity::open();
    else if (item->installed) game_page::open_console(item->id);
    else if (item->found.data) game_page::open(item->found.data, item->found.index);
    else if (this->on_list(WISHED)) WishesActivity::open();   // on no server yet: no page of its own
}

void ShorePlay::get()
{
    const Item* item = this->chosen();
    const Offer offer = item ? offer_of(item->found, item->installed) : Offer{};
    klog::info("home", "X: {} thing(s) to get of {:016X}", offer.items.size(), item ? item->id : 0);
    // One sent has its own answer to give: its screen, where there is room or not
    if (item && this->on_list(SENT)) return SentGamesActivity::open();
    if (offer.items.empty() || download_flow::holds(item->id)) return;
    library_flow::take(*item->found.data, offer.items, true);   // under its name
}
