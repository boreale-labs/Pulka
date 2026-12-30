// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_pane.hpp"

#include <algorithm>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/guarded.hpp>

#include "action/sheet_flow.hpp"
#include "action/download_flow.hpp"
#include "action/library_flow.hpp"
#include "action/nlib_flow.hpp"
#include "library/titles.hpp"
#include "ui/ui.hpp"
#include "view/game_parts.hpp"

using namespace aurore::literals;
namespace scene_ = horizon_scene;

namespace
{
constexpr float BANNER_H = 199, TEXT_W = GamePane::WIDTH - 48;
constexpr int   LINES = 3;   // what it is about, and the servers that have it

bool large_text()
{
    return aurore::Label::getFontScale() > 1.2f;
}
}   // namespace

GamePane::GamePane(std::function<void()> on_take, std::function<void()> on_open) : horizon_parts::Glass(aurore::Axis::COLUMN)
{
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setHeight(aurore::dp(HEIGHT));
    this->banner = new aurore::Image();
    this->banner->setHeight(aurore::dp(BANNER_H));
    this->banner->setWidth(aurore::dp(WIDTH));
    this->banner->setCornerRadius(aurore::dp(18));
    this->banner->setScalingType(aurore::ImageScalingType::FILL);
    this->addView(this->banner);
    auto* text = new aurore::Box(aurore::Axis::COLUMN);
    text->setPadding(aurore::dp(18), aurore::dp(24), aurore::dp(20), aurore::dp(24));
    text->setAlignItems(aurore::AlignItems::FLEX_START);
    text->setGrow(1);
    const auto add = [text](float size, const char* ink, bool strong, float gap, bool several) {
        aurore::Label* label = scene_::words("", size, ink, strong);
        label->setMaxWidth(aurore::dp(TEXT_W));
        label->setMarginTop(aurore::dp(gap));
        if (several) {
            label->setShrinkToFit(false);
            label->setSingleLine(false);
        }
        text->addView(label);
        return label;
    };
    this->name = add(27, "cadran/text", true, 0, false);
    this->about = add(17, "cadran/text2", false, 6, false);
    this->intro = add(18, "cadran/text", false, 12, true);
    this->sources = new aurore::Box(aurore::Axis::COLUMN);
    this->sources->setWidth(aurore::dp(TEXT_W));
    this->sources->setMarginTop(aurore::dp(12));
    this->sources->setGap(aurore::dp(5));
    text->addView(this->sources);
    this->where = add(17, "cadran/text2", false, 10, true);
    this->offer = add(18, "cadran/amber", true, 10, false);
    text->addView(scene_::spacer());
    auto* keys = new aurore::Box(aurore::Axis::ROW);
    keys->setWidth(aurore::dp(TEXT_W));
    keys->setGap(aurore::dp(10));
    this->take = new shore_parts::KeyPill(aurore::BUTTON_X, std::move(on_take));
    this->page = new shore_parts::KeyPill(aurore::BUTTON_A, std::move(on_open));
    for (shore_parts::KeyPill* pill : { this->take, this->page }) {
        pill->fit();
        keys->addView(pill);
    }
    text->addView(keys);
    this->addView(text);
}

GamePane::~GamePane()
{
    *this->alive = false;
}

bool GamePane::stale() const
{
    return this->shown && download_flow::holds(this->shown) != this->waiting;
}

void GamePane::show_sources(const Game& game)
{
    this->sources->clearViews();
    this->lines = 0;
    const bool several = game.found.data && !game.found.data->servers.empty();
    ui::set_visible(this->sources, several);
    if (!several) return;
    const std::vector<library_flow::Source> of = library_flow::sources_of(game.found.data, game.found.index);
    const size_t most = large_text() ? 2 : LINES, named = of.size() > most ? most - 1 : of.size();
    const auto   line = [this](const std::string& who, const std::string& what, const char* ink) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setAlignItems(aurore::AlignItems::CENTER);
        row->setGap(aurore::dp(8));
        row->addView(cadran::kit::icon("server", 17, "cadran/text2"));
        aurore::Label* server = scene_::words(who, large_text() ? 15 : 16, ink);
        server->setShrink(1);
        server->setGrow(1);
        row->addView(server);
        aurore::Label* has = scene_::words(what, large_text() ? 13 : 15, "cadran/text2");
        has->setShrink(0);
        row->addView(has);
        this->sources->addView(row);
        this->lines++;
    };
    for (size_t i = 0; i < named; i++) line(of[i].server, of[i].brief, "cadran/text");
    if (named < of.size()) line(aurore::getStr("pulka/shore/more_servers", of.size() - named), "", "cadran/text2");
    // What the console has of it takes that room else
    if (!game.own && !large_text() && library_flow::same_file(of)) this->sources->addView(scene_::words("pulka/shore/same_file"_i18n, 15, "cadran/teal"));
}

void GamePane::show_game(const Game& game)
{
    this->shown = game.id;
    const library::Facts f = nlib_flow::facts(game.id);
    ui::set_text(this->name, game.name);
    std::string said = f.publisher;
    if (f.release_date) said += (said.empty() ? "" : " · ") + std::to_string(f.release_date / 10000);
    ui::set_text(this->about, said);
    ui::set_visible(this->about, !said.empty());
    ui::set_visible(this->intro, false);
    // Of the largest text, its size alone: with the words before it, it wouldn't hold on one line
    const bool  large = large_text();
    this->show_sources(game);
    std::string here = game.own && !(large && game.own->size) ? "pulka/installed/summary"_i18n : "";
    if (game.own && game.own->size) here += (here.empty() ? "" : " · ") + library_flow::size_text(game.own->size);
    if (game.own && game.own->play_s) here += " · " + installed_flow::play_text(game.own->play_s);
    if (const int score = game_parts::score_of(game.id))
        here += (here.empty() ? "" : "\n") + aurore::getStr("pulka/game/critics_score", score) +
                (f.categories.empty() || f.categories.front() == "Other" ? "" : " · " + nlib_flow::genre_name(f.categories.front()));
    ui::set_text(this->where, here);

    const std::vector<size_t> items = game.found.data ? library_flow::missing_of(*game.found.data, game.found.index) : std::vector<size_t>{};
    const std::string         size = items.empty() ? "" : library_flow::size_text(library_flow::size_of(*game.found.data, items));
    this->waiting = download_flow::holds(game.id);
    ui::set_text(this->offer, this->waiting ? "pulka/shore/in_downloads"_i18n
                              : items.empty() ? ""
                              : game.own      ? game.lacks + " · " + size
                                              : aurore::getStr("pulka/shore/to_download", size));
    this->offer->setThemeColor("textColor", this->waiting ? "cadran/teal" : game.own ? "cadran/amber" : "cadran/text2");
    // As on Home: what it does, not only that it installs
    const char* words = !game.own ? "pulka/shore/install_short" : game.updates && items.size() == 1 ? "pulka/shore/update_short" : "pulka/shore/complete_short";
    this->take->set(items.empty() || this->waiting ? "" : aurore::getStr(words));
    this->page->set("pulka/shore/page"_i18n);

    // Its banner and what it is about, once the focus rests on it
    const int now = ++this->asked;
    this->rest.run([this, now, id = game.id, icon = game.own ? game.own->icon : nullptr]() {
        game_parts::banner_of(library::base_of(id), sheet_flow::kept(id).banner_url, ui::guarded(this->alive, [this, now, id, icon](const library_icons::Picture& p) {
            if (now != this->asked) return;
            if (p) return this->show_banner(p, aurore::ImageScalingType::FILL);
            // Without one, its cover, whole
            shore_parts::cover_of(id, icon, ui::guarded(this->alive, [this, now](const library_icons::Picture& cover) {
                if (now == this->asked) this->show_banner(cover, aurore::ImageScalingType::FIT);
            }));
        }));
        nlib_flow::details(id, ui::guarded(this->alive, [this, now](const std::shared_ptr<const titledb::Details>& d) {
            if (now != this->asked || !d || d->intro.empty()) return;
            // Three lines, the servers' among them; of the largest text two, or one over two lines of what the console has of it
            const int room = (!large_text() ? LINES : this->where->getFullText().contains('\n') ? 1 : 2) - this->lines;
            if (room <= 0) return;
            game_parts::set_lines(this->intro, d->intro, aurore::dp(TEXT_W), room);
            ui::set_visible(this->intro, true);
        }));
    });
}

void GamePane::show_banner(const library_icons::Picture& picture, aurore::ImageScalingType scaling)
{
    this->banner->setScalingType(scaling);
    ui::set_visible(this->banner, library_icons::show(this->banner, picture));
}
