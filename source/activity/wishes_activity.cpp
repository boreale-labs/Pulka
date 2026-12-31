// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/wishes_activity.hpp"

#include <algorithm>
#include <ctime>
#include <format>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/cadran_list.hpp>
#include <aurore/cadran/ui/cadran_modal.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/dev_build_flow.hpp"
#include "action/game_page.hpp"
#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "action/safe_sheet.hpp"
#include "action/wish_sync_flow.hpp"
#include "action/wishlist.hpp"
#include "kit_text.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_parts.hpp"
#include "view/game_tile.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;

namespace
{
constexpr size_t COLUMNS = 6;
constexpr size_t PAGE    = 4 * COLUMNS;   // covers built at a time

void take_off(uint64_t id, const std::string& name)
{
    klog::info("wishes", "{:016X} taken off, from the list", id);
    if (!ui::refuse_read_only()) wishlist::toggle(id, name);
}

// Today as YYYYMMDD, by the console's clock.
uint32_t today()
{
    const std::time_t t = (std::time_t)dev_build_flow::now();
    std::tm           local{};
    localtime_r(&t, &local);
    return (uint32_t)((local.tm_year + 1900) * 10000 + (local.tm_mon + 1) * 100 + local.tm_mday);
}

// Its release still ahead: a day after today, or a period with no day yet.
std::optional<library::Release> ahead(uint64_t id)
{
    auto release = game_parts::release_of(id);
    if (!release || (release->day ? release->day <= today() : release->precision == library::Precision::None)) return std::nullopt;
    return release;
}

void open_game(const insights::Wished& game)
{
    klog::info("wishes", "A: {:016X}, on a server {}, on the console {}", game.id, game.found.data != nullptr, game.installed);
    if (game.installed) return game_page::open_console(game.id);
    if (game.found.data) return game_page::open(game.found.data, game.found.index);
    wished::open_waiting(game.id, game.name);
}
}   // namespace

namespace wished
{
void open_waiting(uint64_t id, const std::string& name)
{
    const auto        release = game_parts::release_of(id);
    std::string       about = "pulka/home/wish_waiting_long"_i18n;
    if (const auto to_come = ahead(id))
        about = aurore::getStr("pulka/wishes/due", game_parts::release_period(*to_come)) + "\n" + about;
    else if (release && release->day)
        about = aurore::getStr("pulka/notices/out_on", game_parts::release_period(*release)) + "\n" + about;
    std::vector<ui::Choice> choices;
    if (release && !release->url.empty())
        choices.emplace_back("pulka/game/eshop"_i18n, [name, url = release->url]() { game_parts::show_link(name, url); }, "globe");
    choices.emplace_back("pulka/wishlist/remove"_i18n, [id, name]() { take_off(id, name); }, "trash", "", "", ui::Choice::Tone::DANGER);
    safe_sheet::open(name, std::move(choices), about);
}

std::string waiting_line(uint64_t id)
{
    const auto to_come = ahead(id);
    return to_come ? game_parts::release_period(*to_come, true) : "pulka/home/wish_waiting"_i18n;
}
}   // namespace wished

WishesActivity::~WishesActivity()
{
    klog::debug("wishes", "the screen of the wish list closed");
    *this->alive = false;
    insights::unlisten(this->games_listener);
    wish_sync_flow::unlisten(this->sync_listener);
}

void WishesActivity::open()
{
    klog::info("wishes", "the wish list opened");
    aurore::Application::pushActivity(new WishesActivity());
}

void WishesActivity::onContentAvailable()
{
    root->setPadding(18, 72, 32, 72);
    this->refresh();
    // Not under a sheet: the cover it came from would go
    const auto changed = ui::guarded(this->alive, [this]() {
        if (ui::on_top(this)) this->refresh();
    });
    this->games_listener = insights::listen(changed);
    this->sync_listener  = wish_sync_flow::listen(changed);
    wish_sync_flow::look();
}

void WishesActivity::onResume()
{
    // Once the focus is back.
    aurore::sync(ui::guarded(this->alive, [this]() {
        if (ui::on_top(this)) this->refresh();
    }));
}

void WishesActivity::refresh()
{
    perf::Timed timed("Wish list");   // the diagnostic report's timings
    // The snapshot follows a change a moment later
    std::vector<insights::Wished> games_now = insights::now()->wished;
    std::erase_if(games_now, [](const insights::Wished& w) { return !wishlist::has(w.id); });
    std::string now;
    for (const insights::Wished& w : games_now)
        now += std::format("{:x}.{}{}.{}.{},", w.id, w.found.data != nullptr, w.installed, w.name, wished::waiting_line(w.id));
    for (const lantern_kit::Server& s : wish_sync_flow::offering())
        now += s.id + s.name + std::format("{}{}", wish_sync_flow::again(s), wish_sync_flow::to_answer(s)) + wish_sync_flow::state_text(s);
    if (this->content && now == this->key) return;
    this->key   = std::move(now);
    this->games = std::move(games_now);
    this->build();
}

void WishesActivity::build()
{
    klog::debug("wishes", "the screen made: {} game(s)", this->games.size());
    const aurore::View* focus = aurore::Application::getCurrentFocus();
    const std::string   was   = focus && this->content ? focus->getId() : "";
    size_t              at    = this->tiles.size();
    for (size_t i = 0; i < this->tiles.size(); i++)
        if (this->tiles[i] == focus) at = i;
    const bool   on_tile = at < this->tiles.size();
    const size_t wanted  = this->tiles.size();   // as many covers as before

    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setAlignItems(aurore::AlignItems::STRETCH);
    this->add_accounts(box);
    this->tiles.clear();
    this->generation++;
    library_icons::drop_pending();
    if (this->games.empty()) {
        kit::Empty empty = kit::empty("heart");
        empty.title->setText("pulka/wishes/none"_i18n);
        empty.text->setText("pulka/wishes/none_text"_i18n);
        empty.box->setMarginTop(24);
        box->addView(empty.box);
    } else {
        const auto     ready = std::ranges::count_if(this->games, [](const insights::Wished& w) { return w.found.data && !w.installed; });
        std::string    count = this->games.size() == 1 ? "pulka/wishes/count_one"_i18n : aurore::getStr("pulka/wishes/count", this->games.size());
        if (ready) count += " · " + (ready == 1 ? "pulka/wishes/ready_one"_i18n : aurore::getStr("pulka/wishes/ready", ready));
        aurore::Label* line = kit::label(count, 18, "cadran/text2");
        line->setMargins(18, 0, 14, 16);
        box->addView(line);
    }
    this->grid = new aurore::Box(aurore::Axis::COLUMN);
    this->grid->setAlignItems(aurore::AlignItems::FLEX_START);
    box->addView(this->grid);
    this->more = new aurore::Button();
    this->more->setText("pulka/library/show_more"_i18n);
    this->more->setId("wi_more");
    this->more->setWidth(320);
    this->more->setMarginTop(16);
    this->more->setAlignSelf(aurore::AlignSelf::CENTER);
    cadran::style_button(this->more);
    this->more->registerClickAction([this](aurore::View*) {
        const size_t first = this->tiles.size();
        klog::info("wishes", "A: more covers, {} of {} shown so far", first, this->games.size());
        this->add_page();
        if (first < this->tiles.size()) aurore::Application::giveFocus(this->tiles[first]);
        return true;
    });
    box->addView(this->more);
    do this->add_page();
    while (this->tiles.size() < std::min(wanted, this->games.size()));

    // Out of the way first: the place scrolled to is measured without it
    if (this->content) ui::set_visible(this->content, false);
    root->addView(box);
    aurore::View* back = was.empty() ? nullptr : box->getView(was);
    if (!back && on_tile && !this->tiles.empty()) back = this->tiles[std::min(at, this->tiles.size() - 1)];
    if (!back && !this->tiles.empty()) back = this->tiles.front();
    aurore::Application::giveFocus(back ? back : box->getDefaultFocus() ? (aurore::View*)box : (aurore::View*)this->getContentView());
    if (this->content) root->removeView(this->content);
    this->content = box;
}

// How the list stands with each account that can have it.
void WishesActivity::add_accounts(aurore::Box* box)
{
    const auto servers = wish_sync_flow::offering();
    if (servers.empty()) return;
    auto* list = new aurore::Box(aurore::Axis::COLUMN);
    list->setAlignItems(aurore::AlignItems::STRETCH);
    std::vector<std::string> ids;
    for (const lantern_kit::Server& s : servers) {
        auto*      cell  = new aurore::DetailCell();
        const bool again = wish_sync_flow::again(s), asked = wish_sync_flow::to_answer(s);
        cell->setText(aurore::getStr("pulka/wishes/account", s.name));
        cell->setDetailText(again ? kit_text::str("account/again") : asked ? "pulka/wishes/to_answer"_i18n : wish_sync_flow::state_text(s));
        cell->detail->setThemeColor("textColor", again || asked ? "cadran/amber" : wish_sync_flow::on(s) ? "cadran/teal" : "cadran/text2");
        ids.push_back("wi_server_" + s.id);
        cell->setId(ids.back());
        cell->registerClickAction([s](aurore::View*) {
            klog::info("wishes", "A: what is shared with a server's account");
            wish_sync_flow::choose(s, true);
            return true;
        });
        list->addView(cell);
    }
    box->addView(list);
    std::vector<std::pair<const char*, const char*>> icons;
    for (const std::string& id : ids) icons.push_back({ id.c_str(), "server" });
    cadran::List(list, list).apply(icons);
}

void WishesActivity::add_page()
{
    const size_t end = std::min(this->games.size(), this->tiles.size() + PAGE);
    aurore::Box* row = nullptr;
    for (size_t i = this->tiles.size(); i < end; i++) {
        if (i % COLUMNS == 0 || !row) {
            row = new aurore::Box(aurore::Axis::ROW);
            this->grid->addView(row);
        }
        row->addView(this->make_tile(this->games[i]));
    }
    ui::set_visible(this->more, this->tiles.size() < this->games.size());
}

GameTile* WishesActivity::make_tile(const insights::Wished& game)
{
    auto* tile = new GameTile();
    tile->setId(std::format("wi_{:016x}", game.id));
    tile->set_name(game.name);
    tile->set_detail(game.installed ? "pulka/library/installed"_i18n
                     : game.found.data ? library_flow::server_of(*game.found.data, game.found.index).server.name : wished::waiting_line(game.id));
    tile->set_detail_color(!game.installed && game.found.data ? "cadran/teal" : "cadran/text3");
    if (game.installed) tile->set_badge("check", "cadran/teal");
    tile->registerClickAction([game](aurore::View*) {
        open_game(game);
        return true;
    });
    tile->registerAction("pulka/wishes/remove_short"_i18n, aurore::BUTTON_X, [game](aurore::View*) {
        aurore::sync([game]() { take_off(game.id, game.name); });   // it takes the cover away
        return true;
    });
    this->tiles.push_back(tile);
    const size_t at  = this->tiles.size() - 1;
    const int    gen = this->generation;
    library_icons::local(game.id, [weak = std::weak_ptr<bool>(this->alive), this, at, gen](const library_icons::Picture& p) {
        const auto held = weak.lock();
        if (p && held && *held && gen == this->generation && at < this->tiles.size()) this->tiles[at]->set_icon(p->rgba.data(), p->width, p->height);
    }, GameTile::COVER_PX, GameTile::COVER_PX);
    return tile;
}
