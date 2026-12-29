// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/sent_games_activity.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/library_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/space_logic.hpp"
#include "activity/shore_parts.hpp"
#include "activity/storage_activity.hpp"
#include "activity/tabs.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/server_card.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;
using sent_games_flow::Game;
using sent_games_flow::Step;

namespace
{
constexpr float COVER = 116, BUTTON = 46;

aurore::Label* line_of(const std::string& text, float size, const char* ink, float top)
{
    aurore::Label* line = kit::label(text, size, ink);
    line->setMarginTop(aurore::dp(top));
    return line;
}

// A filled button outside a landscape: its own ground stays under its words when it has the focus.
aurore::Box* filled(const std::string& id, const std::string& text, std::function<void()> run)
{
    aurore::Box* made = shore_parts::filled(id, "download", text, std::move(run), BUTTON);
    made->setHideHighlightBackground(true);
    return made;
}

std::string sender_text(const Game& g)
{
    const std::string from = aurore::getStr("pulka/sent/from", g.by.empty() ? g.server.name : g.by), when = server_card::ago(g.sent);
    return when.empty() ? from : from + " · " + when;
}

// What comes with it: "Base game · Update 1.2.0 · 2 add-ons", its size last.
std::string parts_text(const Game& g)
{
    if (!g.found.data) return "pulka/sent/reading"_i18n;
    const library::Title& t = g.found.title();
    std::string           out;
    size_t                dlcs = 0;
    const auto            add = [&out](const std::string& part) { out += (out.empty() ? "" : " · ") + part; };
    for (const size_t i : g.items) {
        if (library::is_game_item(t, i)) add(library_flow::game_text(t, i));
        else if (std::ranges::contains(t.updates, i)) add(library_flow::update_text(g.found.data->fetch.catalog.items[i]));
        else dlcs++;
    }
    if (dlcs) add(dlcs == 1 ? "pulka/library/dlc_count_one"_i18n : aurore::getStr("pulka/library/dlc_count", dlcs));
    if (g.size) add(library_flow::size_text(g.size));
    return out;
}

// What the games to decide would take, together.
uint64_t wanted(const std::vector<Game>& games)
{
    uint64_t size = 0;
    for (const Game& g : games)
        if (g.step != Step::Coming) size += g.size;
    return size;
}
}   // namespace

SentGamesActivity::~SentGamesActivity()
{
    klog::debug("sent", "the screen of the games sent closed");
    *this->alive = false;
    sent_games_flow::unlisten(this->listener);
}

void SentGamesActivity::open()
{
    klog::info("sent", "the games sent opened");
    aurore::Application::pushActivity(new SentGamesActivity());
}

void SentGamesActivity::onContentAvailable()
{
    root->setPadding(24, 72, 32, 72);
    this->rebuild();
    this->listener = sent_games_flow::listen(ui::guarded(this->alive, [this]() {
        // Not under a sheet: the button it came from would go
        if (ui::has_focus(this)) this->rebuild();
    }));
    aurore::sync(ui::guarded(this->alive, []() { sent_games_flow::seen(); }));
}

void SentGamesActivity::onResume()
{
    this->rebuild();
    ui::keep_focus(this);
}

const Game* SentGamesActivity::find(const std::string& id) const
{
    const auto it = std::ranges::find(this->games, id, &Game::id);
    return it == this->games.end() ? nullptr : &*it;
}

void SentGamesActivity::take(const std::string& id)
{
    const Game* const g = this->find(id);
    if (!g) return;
    if (g->step != Step::NoRoom) return sent_games_flow::take(*g);
    klog::info("sent", "{}: no room, asking what to do", id);
    const uint64_t          missing = space_logic::shortfall(sent_games_flow::room().free, g->size);
    std::vector<ui::Choice> lines;
    lines.emplace_back("pulka/notices/make_room"_i18n, []() { StorageActivity::open(); }, "folder");
    lines.emplace_back("pulka/sent/no_room_tell"_i18n, [game = *g]() { sent_games_flow::no_room(game); }, "stop", "pulka/sent/no_room_detail"_i18n);
    safe_sheet::open(g->name, lines, aurore::getStr("pulka/shore/short_of", library_flow::size_text(missing)));
}

void SentGamesActivity::take_all()
{
    klog::info("sent", "all of them asked for");
    for (const Game& g : std::vector<Game>(this->games)) {
        if (g.step != Step::Ready) continue;
        // What the ones before it take counts
        if (const auto room = sent_games_flow::room(); room.known && space_logic::shortfall(room.free, g.size)) continue;
        sent_games_flow::take(g);
    }
}

void SentGamesActivity::add_room(aurore::Box* box)
{
    const sent_games_flow::Room room = sent_games_flow::room();
    if (!room.known || !room.total) return;
    const uint64_t size = wanted(this->games), missing = space_logic::shortfall(room.free, size);
    auto*          head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::CENTER);
    head->addView(kit::display(aurore::getStr("pulka/storage/free_of", library_flow::size_text(room.free), library_flow::size_text(room.total)), 28));
    auto* gap = new aurore::Box();
    gap->setGrow(1);
    head->addView(gap);
    const auto ready = std::ranges::count(this->games, Step::Ready, &Game::step);
    if (ready > 1)
        head->addView(filled("sent_all", aurore::getStr("pulka/shore/install_all", library_flow::size_text(size)),
                             [this]() { aurore::sync(ui::guarded(this->alive, [this]() { this->take_all(); })); }));
    box->addView(head);
    auto* bar = new shore_parts::RoomBar();
    bar->setMarginTop(aurore::dp(14));
    bar->set((float)((double)(room.total - room.free) / (double)room.total), (float)((double)size / (double)room.total));
    box->addView(bar);
    if (size)
        box->addView(line_of(missing ? aurore::getStr("pulka/shore/short_of", library_flow::size_text(missing))
                                     : aurore::getStr("pulka/shore/left", library_flow::size_text(room.free - std::min(room.free, size))),
                             17, missing ? "cadran/amber" : "cadran/text2", 10));
}

aurore::Box* SentGamesActivity::card(const Game& g)
{
    aurore::Box* box = kit::card(false, false);
    box->setAxis(aurore::Axis::ROW);
    box->setAlignItems(aurore::AlignItems::CENTER);
    box->setPadding(aurore::dp(16), aurore::dp(20), aurore::dp(16), aurore::dp(16));
    box->setMarginTop(aurore::dp(14));
    auto* cover = new shore_parts::Cover(COVER, 14);
    cover->show_game(g.title_id);
    box->addView(cover);

    auto* words = new aurore::Box(aurore::Axis::COLUMN);
    words->setAlignItems(aurore::AlignItems::STRETCH);
    words->setGrow(1);
    words->setWidth(0);
    words->setMarginLeft(aurore::dp(22));
    words->setMarginRight(aurore::dp(22));
    aurore::Label* name = kit::display(g.name, 25);
    name->setSingleLine(true);
    words->addView(name);
    words->addView(line_of(sender_text(g), 17, "cadran/text2", 6));
    words->addView(line_of(parts_text(g), 17, "cadran/text2", 6));
    if (g.step == Step::NoRoom)
        words->addView(line_of(aurore::getStr("pulka/shore/short_of", library_flow::size_text(space_logic::shortfall(sent_games_flow::room().free, g.size))), 17,
                               "cadran/amber", 6));
    else if (g.step == Step::Coming)
        words->addView(line_of("pulka/shore/in_downloads"_i18n, 17, "cadran/teal", 6));
    box->addView(words);

    // What is pressed may take the card away: a moment later
    const auto later = [this](std::function<void()> run) { return [this, run = std::move(run)]() { aurore::sync(ui::guarded(this->alive, run)); }; };
    auto*      buttons = new aurore::Box(aurore::Axis::ROW);
    buttons->setAlignItems(aurore::AlignItems::CENTER);
    buttons->setGap(aurore::dp(14));
    buttons->setShrink(0);
    if (g.step == Step::Coming) {
        buttons->addView(horizon_scene::button("sent_see_" + g.id, "download", "pulka/sent/downloads"_i18n, []() {
            aurore::Application::popActivity(aurore::TransitionAnimation::FADE, []() { ui::open_tab(tabs::downloads); });
        }));
    } else {
        aurore::Box* yes = filled("sent_take_" + g.id, "pulka/sent/take"_i18n, later([this, id = g.id]() { this->take(id); }));
        if (g.step == Step::Reading) yes->setAlpha(0.45f);
        buttons->addView(yes);
        buttons->addView(horizon_scene::button("sent_no_" + g.id, "", "pulka/sent/refuse"_i18n, later([this, id = g.id]() {
            if (const Game* one = this->find(id)) sent_games_flow::refuse(*one);
        })));
    }
    box->addView(buttons);
    return box;
}

void SentGamesActivity::add_settings(aurore::Box* box)
{
    const auto servers = sent_games_flow::offering();
    if (servers.empty()) return;
    auto* header = new aurore::Header();
    header->setTitle("pulka/sent/accept"_i18n);
    header->setMarginTop(28);
    header->setMarginBottom(8);
    box->addView(header);
    std::vector<std::string> ids;
    for (const lantern_kit::Server& s : servers) {
        auto* cell = new aurore::DetailCell();
        cell->setText(s.name);
        cell->setDetailText(sent_games_flow::accept_text(s));
        cell->detail->setThemeColor("textColor", "cadran/text2");
        ids.push_back("sg_server_" + s.id);
        cell->setId(ids.back());
        cell->registerClickAction([s](aurore::View*) {
            sent_games_flow::choose(s);
            return true;
        });
        box->addView(cell);
    }
    std::vector<std::pair<const char*, const char*>> icons;
    for (const std::string& id : ids) icons.push_back({ id.c_str(), "server" });
    cadran::List(box, box).apply(icons);
}

void SentGamesActivity::rebuild()
{
    perf::Timed timed("Games sent");   // the diagnostic report's timings
    this->games = sent_games_flow::games();
    const sent_games_flow::Room room = sent_games_flow::room();
    std::string                 now = std::format("{}|", room.free / 100000000);
    for (const Game& g : this->games) now += std::format("{}.{}.{}.{},", g.id, (int)g.step, g.size, g.name);
    for (const lantern_kit::Server& s : sent_games_flow::offering()) now += s.id + sent_games_flow::accept_text(s);
    if (this->content && now == this->key) return;
    this->key = std::move(now);
    klog::debug("sent", "the screen made: {} game(s), {} byte(s) to decide, {} free", this->games.size(), wanted(this->games), room.free);

    const aurore::View* focus = aurore::Application::getCurrentFocus();
    const std::string   was   = focus && this->content ? focus->getId() : "";
    auto*               box   = new aurore::Box(aurore::Axis::COLUMN);
    box->setAlignItems(aurore::AlignItems::STRETCH);
    this->add_room(box);
    if (this->games.empty()) {
        aurore::Label* none = kit::label("pulka/sent/none"_i18n, 20, "cadran/text2");
        none->setMarginTop(aurore::dp(26));
        box->addView(none);
    }
    aurore::View* first = nullptr;
    for (const Game& g : this->games) {
        aurore::Box* one = this->card(g);
        if (!first) first = one;
        box->addView(one);
    }
    this->add_settings(box);
    root->addView(box);
    aurore::View* back = was.empty() ? nullptr : box->getView(was);
    aurore::Application::giveFocus(back ? back : first ? first : box->getDefaultFocus() ? (aurore::View*)box : (aurore::View*)this->getContentView());
    if (this->content) root->removeView(this->content);
    this->content = box;
}
