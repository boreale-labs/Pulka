// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "activity/shore_shelf.hpp"

#include <algorithm>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/ui/mosaic.hpp>

#include "action/download_flow.hpp"
#include "action/library_flow.hpp"
#include "library/catalog.hpp"
#include "ui/keys.hpp"
#include "ui/ui.hpp"
#include "view/game_parts.hpp"
#include "view/game_tile.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"

using namespace aurore::literals;
namespace scene_ = horizon_scene;
namespace kit = cadran::kit;

namespace
{
constexpr float  CHIPS_TOP = 104, CHIP = 50, GRID_TOP = 166, GRID_BOTTOM = 645;
constexpr float  COVER = 134, STEP_X = 156, STEP_Y = 220, RING = 10;   // RING: room for the focus around a cover
constexpr float  PANE_TOP = GRID_TOP + 2 * RING;   // the top of the first covers
constexpr float  LINE = 72, LINE_COVER = 52;
constexpr size_t COLUMNS = 5, PAGE = 30, FEW_CHIPS = 5;
constexpr float  GRID_W = STEP_X * COLUMNS;
constexpr float  EMPTY_W = 920, EMPTY_TOP = 112;
constexpr float  LARGE_TEXT = 1.2f;   // over it, the text is at its largest size

// The room a pill's words and its icon take, without its margins.
float words_width(aurore::Box* pill)
{
    NVGcontext* vg = aurore::Application::getNVGContext();
    float       width = 0;
    for (aurore::View* part : pill->getChildren()) {
        auto* label = dynamic_cast<aurore::Label*>(part);
        if (!label) {
            width += aurore::dp(28);   // the icon and its margin
            continue;
        }
        nvgSave(vg);
        nvgFontSize(vg, label->getFullFontSize());
        nvgFontFaceId(vg, label->getFont());
        width += nvgTextBounds(vg, 0, 0, label->getFullText().c_str(), nullptr, nullptr);
        nvgRestore(vg);
    }
    return width;
}

// A row of covers, with a name of two lines under them.
float row_height()
{
    return STEP_Y + (aurore::Label::getFontScale() > LARGE_TEXT ? 12 : 0);
}
}   // namespace

ShoreShelf::ShoreShelf(horizon_scene::Canvas& laid, LastGame& kept) : canvas(laid), last(kept), queued(queued_now())
{
    this->chips = new aurore::Box(aurore::Axis::ROW);
    this->chips->setAlignItems(aurore::AlignItems::CENTER);
    this->chips->setGap(aurore::dp(12));
    this->chips->setPadding(aurore::dp(RING));
    this->chips_frame = new aurore::HScrollingFrame();
    this->chips_frame->setContentView(this->chips);
    this->chips_frame->setScrollingIndicatorVisible(false);
    this->chips_frame->setHeight(aurore::dp(CHIP + 2 * RING));
    this->canvas.put(this->chips_frame, CHIPS_TOP);
    this->chips_frame->setMarginTop(-aurore::dp(RING));
    this->chips_frame->setPositionLeft(aurore::dp(scene_::SIDES - RING));

    this->content = new Content(*this);
    this->content->setAlignItems(aurore::AlignItems::FLEX_START);
    this->grid = new aurore::Box(aurore::Axis::COLUMN);
    this->grid->setAlignItems(aurore::AlignItems::FLEX_START);
    this->grid->setPadding(aurore::dp(RING), 0, aurore::dp(RING), aurore::dp(scene_::SIDES - RING));
    this->content->addView(this->grid);
    this->homebrew_status = scene_::words(" ", 17, "cadran/text2");
    this->homebrew_status->setMargins(aurore::dp(14), aurore::dp(RING), 0, aurore::dp(scene_::SIDES));
    this->homebrew_status->setShrinkToFit(false);
    this->content->addView(this->homebrew_status);
    this->homebrew_box = new aurore::Box(aurore::Axis::COLUMN);
    this->homebrew_box->setAlignItems(aurore::AlignItems::FLEX_START);
    this->homebrew_box->setMarginTop(aurore::dp(14));
    this->homebrew_box->setMarginLeft(aurore::dp(scene_::SIDES));
    this->content->addView(this->homebrew_box);
    this->scroll = new aurore::ScrollingFrame();
    this->scroll->setContentView(this->content);
    this->scroll->setScrollingIndicatorVisible(false);
    this->scroll->setScrollingBehavior(aurore::ScrollingBehavior::CENTERED);   // a row at a time, then the chips
    this->canvas.put(this->scroll, GRID_TOP);
    this->scroll->setPositionLeft(0);
    this->scroll->setPositionRight(aurore::View::AUTO);
    this->scroll->setWidth(aurore::dp(scene_::SIDES + GRID_W + RING));
    this->scroll->setHeight(cadran::mosaic::Landscape::down(GRID_BOTTOM) - cadran::mosaic::Landscape::down(GRID_TOP));

    // Nothing to show: why in large, more under it, what can be done
    this->none = new aurore::Box(aurore::Axis::COLUMN);
    this->none->setAlignItems(aurore::AlignItems::FLEX_START);
    this->none_title = scene_::words("", 44, "cadran/text", true);
    this->none_text = scene_::words("", 21, "cadran/text2");
    this->none_text->setMarginTop(aurore::dp(10));
    for (aurore::Label* label : { this->none_title, this->none_text }) {
        label->setSingleLine(false);
        label->setShrinkToFit(false);
        label->setMaxHeight(aurore::View::AUTO);
        label->setMaxWidth(aurore::dp(EMPTY_W));
        this->none->addView(label);
    }
    this->none_title->setLineHeight(1.1f);
    this->ways = new aurore::Box(aurore::Axis::ROW);
    this->ways->setGap(aurore::dp(14));
    this->ways->setMarginTop(aurore::dp(26));
    this->none->addView(this->ways);
    this->canvas.put(this->none, EMPTY_TOP);
    this->none->setPositionRight(aurore::View::AUTO);

    this->pane = new GamePane([this]() { this->get(); }, [this]() {
        if (const Entry* e = this->current()) this->open_page(*e);
    });
    this->canvas.put(this->pane, PANE_TOP);
    this->pane->setPositionLeft(aurore::View::AUTO);
    this->pane->setWidth(aurore::dp(GamePane::WIDTH));

    this->homebrew = std::make_unique<HomebrewPanel>(this->homebrew_box, this->homebrew_status);
    this->homebrew_pane = new HomebrewPane([this]() { this->homebrew->take_current(); }, [this]() { this->homebrew->open_current(); });
    this->canvas.put(this->homebrew_pane, PANE_TOP);
    this->homebrew_pane->setPositionLeft(aurore::View::AUTO);
    this->homebrew_pane->setWidth(aurore::dp(GamePane::WIDTH));
    this->homebrew->beside(COLUMNS, [this](const HomebrewPanel::Item* item) {
        ui::set_visible(this->homebrew_pane, item && this->homebrew_box->getVisibility() == aurore::Visibility::VISIBLE);
        if (item) this->homebrew_pane->show_item(*item);
        aurore::sync(ui::guarded(this->alive, [this]() { this->homebrew_listed(this->homebrew->count()); }));
    });
    this->lay_for(false);
    this->listener = download_flow::listen(ui::guarded(this->alive, [this]() {
        if (this->current() && this->pane->stale()) this->show_pane();
        this->say_queued();
    }));
}

ShoreShelf::~ShoreShelf()
{
    download_flow::unlisten(this->listener);
    *this->alive = false;
}

void ShoreShelf::set_keys(const std::string& y_text)
{
    this->scroll->registerAction("pulka/shore/install_short"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        if (this->homebrew_box->getVisibility() == aurore::Visibility::VISIBLE) this->homebrew->take_current();
        else this->get();
        return true;
    }, true);
    for (aurore::View* view : { (aurore::View*)this->scroll, (aurore::View*)this->chips }) {
        view->registerAction(y_text, keys::SEARCH, [this](aurore::View*) {
            klog::info("home", "R3: search");
            aurore::sync(ui::guarded(this->alive, [this]() { this->search(); }));
            return true;
        });
        const auto sort = [this](aurore::View*) {
            this->sort_and_filter();
            return true;
        };
        view->registerAction("pulka/shore/sort"_i18n, keys::SORT_FILTER, sort);
        if (this->cycles()) {
            view->registerAction("pulka/shore/next_filter"_i18n, keys::NEXT_FILTER, [this](aurore::View*) {
                aurore::sync(ui::guarded(this->alive, [this]() { this->next_filter(); }));   // the pill under the focus goes with it
                return true;
            });
            view->registerAction("pulka/shore/next_sort"_i18n, keys::NEXT_SORT, [this](aurore::View*) {
                aurore::sync(ui::guarded(this->alive, [this]() { this->next_order(); }));
                return true;
            });
        }
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
        view->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_MINUS), sort);
#endif
    }
}

void ShoreShelf::lay_for(bool homebrew_shown)
{
    const float right = aurore::dp(scene_::SIDES - RING);   // over the grid and the pane beside it
    this->chips_frame->setPositionRight(right);
    // A few pills shrink to stand together; with what is chosen beside them, they are read whole and the row scrolls
    const bool few = this->chips->getChildren().size() <= FEW_CHIPS;
    const float room = aurore::Application::contentWidth - aurore::dp(scene_::SIDES - RING) - right;
    this->chips->setMaxWidth(few ? room : aurore::View::AUTO);
    // Closer together first when they are wide (a long language, the largest text), so their words are not cut
    float wanted = aurore::dp(2 * RING);
    for (aurore::View* pill : this->chips->getChildren())
        if (auto* box = dynamic_cast<aurore::Box*>(pill)) wanted += words_width(box) + aurore::dp(40 + 12);
    const bool tight = few && wanted > room;
    this->chips->setGap(aurore::dp(tight ? 7 : 12));
    for (aurore::View* pill : this->chips->getChildren()) {
        pill->setShrink(few ? 1 : 0);
        auto* box = dynamic_cast<aurore::Box*>(pill);
        if (!tight || !box) continue;
        box->setPaddingLeft(aurore::dp(12));
        box->setPaddingRight(aurore::dp(12));
    }
    ui::set_visible_all({ { this->grid, !homebrew_shown }, { this->homebrew_status, homebrew_shown }, { this->homebrew_box, homebrew_shown } });
    if (!homebrew_shown) ui::set_visible(this->homebrew_pane, false);
}

// ---- The console

void ShoreShelf::read_console()
{
    this->games = installed_flow::games();
}

const installed_flow::Game* ShoreShelf::own_of(uint64_t id) const
{
    if (!this->games || !id) return nullptr;
    const auto it = std::ranges::find(*this->games, id, [](const installed_flow::Game& g) { return g.game.id; });
    return it == this->games->end() ? nullptr : &*it;
}

std::string ShoreShelf::lacks(const Entry& e)
{
    if (!e.to_get()) return "";
    if (e.state.update_available) return "pulka/library/update_available"_i18n;
    return e.state.dlcs_missing == 1 ? "pulka/installed/dlcs_missing_one"_i18n : aurore::getStr("pulka/installed/dlcs_missing", e.state.dlcs_missing);
}

// ---- The pills

void ShoreShelf::chip(const std::string& id, const std::string& icon, const std::string& text, bool on, std::function<void()> run)
{
    // Once this press is over: the chips are made again
    auto later = [run = ui::guarded(this->alive, std::move(run)), id]() {
        klog::info("home", "shore: chip '{}'", id);
        aurore::sync(run);
    };
    // The one that stands as the pill of the place shown, at the top
    aurore::Box* pill = on ? shore_parts::filled("chip_" + id, icon, text, std::move(later), CHIP)
                           : scene_::button("chip_" + id, icon, text, std::move(later));
    pill->setHeight(aurore::dp(CHIP));
    pill->setPaddingLeft(aurore::dp(icon.empty() ? 20 : 16));
    pill->setPaddingRight(aurore::dp(20));
    for (aurore::View* part : pill->getChildren())
        if (auto* label = dynamic_cast<aurore::Label*>(part)) {
            label->setShrink(1);
            label->setShrinkToFit(true);
        }
    this->chips->addView(pill);
}

// ---- What is shown

void ShoreShelf::focus_chip(const std::string& id)
{
    if (!this->chips->isChildFocused()) return;
    for (aurore::View* pill : this->chips->getChildren())
        if (pill->getId().ends_with("/chip_" + id)) return aurore::Application::giveFocus(pill);
}

bool ShoreShelf::again_chips()
{
    // The chip with the focus keeps it, by its name: they are made again
    aurore::View*     now = aurore::Application::getCurrentFocus();
    const bool        on_chips = this->chips->isChildFocused();
    // Or has it once the sheet over the place closes
    const aurore::View* kept = this->chips->getLastFocusedView();
    const bool          under = !now || now->getParentActivity() != this->canvas.getParentActivity();
    this->rests_on_chip = under && kept && this->canvas.getLastFocusedView() == this->chips_frame;
    const std::string was = on_chips && now ? now->getId() : this->rests_on_chip ? kept->getId() : "";
    this->chips->clearViews();
    this->make_chips();
    ui::set_visible(this->chips_frame, !this->chips->getChildren().empty());
    if (!on_chips && !this->rests_on_chip) return false;
    const auto& made = this->chips->getChildren();
    const auto  same = std::ranges::find_if(made, [&](aurore::View* v) { return v->getId() == was; });
    if (this->rests_on_chip) {
        if (same == made.end()) this->rests_on_chip = false;
        else this->chips->setLastFocusedView(*same);
        return false;
    }
    if (!made.empty()) aurore::Application::giveFocus(same == made.end() ? made.front() : *same);
    return made.empty();
}

bool ShoreShelf::begin()
{
    bool focused = this->scroll->isChildFocused() || this->ways->isChildFocused();
    // Nothing had come to have the focus yet, and it stayed where the place gave it
    const auto& pills = this->chips->getChildren();
    focused |= this->bare && !pills.empty() && pills.front()->isFocused();
    focused |= this->again_chips();
    if (focused && !this->chips->getChildren().empty()) aurore::Application::giveFocus(this->chips);
    library_icons::drop_pending();
    this->tiles.clear();
    this->tile_lines.clear();
    this->tile_games.clear();
    this->shown.clear();
    this->at = 0;
    this->grid->clearViews();
    ui::set_visible(this->none, false);
    return focused;
}

void ShoreShelf::show(std::vector<size_t> kept, bool lines, const Why& why, std::vector<Way> what)
{
    perf::Timed timed("Games grid");   // the diagnostic report's timings
    const bool focused = this->begin();
    this->lay_for(false);
    this->shown = std::move(kept);
    this->columns = lines ? 1 : COLUMNS;
    const auto same = std::ranges::find(this->shown, this->last.id, [this](size_t i) { return this->all[i].id; });
    this->at = !this->last.id || same == this->shown.end() ? 0 : (size_t)(same - this->shown.begin());
    this->add_page();
    while (this->tiles.size() <= this->at && this->tiles.size() < this->shown.size()) this->add_page();
    klog::debug("home", "shore: {} of {} game(s) shown", this->shown.size(), this->all.size());
    if (this->shown.empty()) {
        ui::set_text(this->none_title, why.title);
        ui::set_text(this->none_text, why.text);
        ui::set_visible(this->none_text, !why.text.empty());
        ui::set_visible(this->none, true);
        // Where the large words of the other places are, or under the pills
        this->none->setPositionTop(cadran::mosaic::Landscape::down(this->chips->getChildren().empty() ? EMPTY_TOP : GRID_TOP + 20) - aurore::dp(scene_::BAR));
        this->ways->clearViews();
        for (Way& way : what)
            this->ways->addView(this->ways->getChildren().empty() ? shore_parts::filled(way.id, way.icon, way.text, std::move(way.run))
                                                                 : scene_::button(way.id, way.icon, way.text, std::move(way.run)));
        ui::set_visible(this->ways, !what.empty());
    }
    this->end(focused);
}

void ShoreShelf::show(std::vector<Shelf> shelves)
{
    perf::Timed timed("Games grid");   // the diagnostic report's timings
    const bool focused = this->begin();
    this->lay_for(false);
    this->columns = 0;
    std::vector<uint64_t> ids;
    for (Shelf& shelf : shelves) {
        for (const size_t game : shelf.games) ids.push_back(this->all[game].id);
        this->add_shelf(shelf);
    }
    // Where it was, or on another shelf: a server's may be gone
    const auto place = [this](bool same_shelf) {
        return std::ranges::find_if(this->tile_games, [&](size_t i) {
            return this->all[i].id == this->last.id && (!same_shelf || shelf_of(this->all[i]) == this->last.server);
        });
    };
    auto same = place(true);
    if (same == this->tile_games.end()) same = place(false);
    this->at = !this->last.id || same == this->tile_games.end() ? 0 : (size_t)(same - this->tile_games.begin());
    klog::debug("home", "shore: {} shelf(ves), {} cover(s)", shelves.size(), this->tiles.size());
    this->built(ids);
    this->end(focused);
}

void ShoreShelf::add_shelf(Shelf& shelf)
{
    auto* title = new aurore::Box(aurore::Axis::ROW);
    title->setAlignItems(aurore::AlignItems::CENTER);
    title->setGap(aurore::dp(12));
    title->setMargins(aurore::dp(this->grid->getChildren().empty() ? 0 : 14), 0, 0, aurore::dp(RING));
    title->setMaxWidth(aurore::dp(GRID_W - 2 * RING));
    aurore::Label* name = scene_::words(shelf.name, 22, "cadran/text", true);
    name->setShrink(1);   // a server's may be long: what it has stays whole
    title->addView(name);
    aurore::Label* about = scene_::words(shelf.about, 17, "cadran/text2");
    about->setShrink(0);
    title->addView(about);
    this->grid->addView(title);
    if (shelf.games.empty()) {
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setAlignItems(aurore::AlignItems::CENTER);
        row->setGap(aurore::dp(18));
        row->setMargins(aurore::dp(10), 0, aurore::dp(16), aurore::dp(RING));
        aurore::Label* note = scene_::words(shelf.note, 18, shelf.failed ? "cadran/amber" : "cadran/text2");
        note->setSingleLine(false);
        note->setShrinkToFit(false);
        note->setMaxWidth(aurore::dp(GRID_W - (shelf.again ? 250 : 2 * RING)));
        row->addView(note);
        if (shelf.again) {
            aurore::Box* again = scene_::button("shelf_again", "refresh", "pulka/downloads/retry"_i18n, [run = std::move(shelf.again)]() { aurore::sync(run); });
            again->setHeight(aurore::dp(CHIP));
            row->addView(again);
        }
        this->grid->addView(row);
        return;
    }
    auto* frame = new aurore::HScrollingFrame();
    frame->setScrollingBehavior(aurore::ScrollingBehavior::CENTERED);   // a cover a press
    frame->setWidth(aurore::dp(GRID_W));
    frame->setHeight(aurore::dp(row_height()));
    auto* row = new aurore::Box(aurore::Axis::ROW);
    for (const size_t game : shelf.games) row->addView(this->tile(game));
    if (shelf.see_all) {
        auto* place = new aurore::Box();
        place->setPadding(aurore::dp(RING), 0, 0, aurore::dp(RING));
        aurore::Box* rest = scene_::button("shelf_all", "", "pulka/library/shelf_all"_i18n, [run = std::move(shelf.see_all)]() { aurore::sync(run); });
        rest->setMarginTop(aurore::dp((COVER - CHIP) / 2));
        rest->setHeight(aurore::dp(CHIP));
        place->addView(rest);
        row->addView(place);
    }
    frame->addView(row);
    this->grid->addView(frame);
}

std::string ShoreShelf::shelf_of(const Entry& e)
{
    return e.found.data && e.found.data->apart ? library_flow::server_of(*e.found.data, e.found.index).server.id : "";
}

void ShoreShelf::show_homebrew(HomebrewPanel::What what)
{
    const bool focused = this->scroll->isChildFocused();
    const bool there = this->homebrew_box->getVisibility() == aurore::Visibility::VISIBLE && focused;
    if (there) this->again_chips();   // its tiles keep the focus by themselves
    else this->begin();
    this->lay_for(true);
    this->bare = false;
    ui::set_visible(this->pane, false);
    this->homebrew->show(std::move(what));
    if (!there) this->canvas.setLastFocusedView(this->chips_frame);
}

void ShoreShelf::end(bool focused)
{
    const bool some = !this->tiles.empty();
    this->bare = !some;
    ui::set_visible(this->pane, some);
    if (!some) {
        aurore::View* to = this->ways->getVisibility() == aurore::Visibility::VISIBLE ? (aurore::View*)this->none : this->chips_frame;
        this->canvas.setLastFocusedView(to);
        if (focused) aurore::Application::giveFocus(to);
        return;
    }
    // A pill with the focus keeps it: made again once more under a screen opened from it, it is there that the focus comes back
    if (focused || (!this->rests_on_chip && !this->chips->isChildFocused())) this->canvas.setLastFocusedView(this->scroll);
    this->content->setLastFocusedView(this->grid);
    for (aurore::View* v = this->tiles[this->at]; v != this->grid && v->hasParent(); v = v->getParent())
        v->getParent()->setLastFocusedView(v);
    if (focused) aurore::Application::giveFocus(this->tiles[this->at]);
    this->show_pane();
}

void ShoreShelf::add_page()
{
    const size_t          until = std::min(this->shown.size(), this->tiles.size() + PAGE);
    std::vector<uint64_t> ids;
    while (this->tiles.size() < until) {
        if (this->columns == 1) {
            ids.push_back(this->all[this->shown[this->tiles.size()]].id);
            this->grid->addView(this->line(this->shown[this->tiles.size()]));
            continue;
        }
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setHeight(aurore::dp(row_height()));
        for (size_t c = 0; c < this->columns && this->tiles.size() < until; c++) {
            ids.push_back(this->all[this->shown[this->tiles.size()]].id);
            row->addView(this->tile(this->shown[this->tiles.size()]));
        }
        this->grid->addView(row);
    }
    if (!ids.empty()) this->built(ids);
}

void ShoreShelf::bind(aurore::Box* view, size_t game)
{
    const size_t i = this->tiles.size();
    view->setFocusable(true);
    view->registerClickAction([this, i](aurore::View*) {
        this->point(i);
        if (const Entry* e = this->current()) this->open_page(*e);
        return true;
    });
    view->addGestureRecognizer(new aurore::TapGestureRecognizer(view));
    view->getFocusEvent()->subscribe([this, i](aurore::View*) { this->point(i); });
    this->tiles.push_back(view);
    this->tile_games.push_back(game);
}

aurore::Box* ShoreShelf::tile(size_t game)
{
    const Entry& e = this->all[game];
    auto* column = new aurore::Box(aurore::Axis::COLUMN);
    column->setWidth(aurore::dp(STEP_X));
    column->setHeight(aurore::dp(row_height()));
    column->setPaddingTop(aurore::dp(RING));
    column->setPaddingLeft(aurore::dp(RING));
    auto* cover = new shore_parts::Cover(COVER, 14);
    cover->setHighlightCornerRadius(aurore::dp(16));
    cover->show_game(e.id, e.own ? e.own->icon : nullptr);
    this->bind(cover, game);
    column->addView(cover);
    const char*       ink = "cadran/text2";
    const std::string text = this->said_of(e, &ink);
    aurore::Label*    title = kit::label("", aurore::Label::getFontScale() > LARGE_TEXT ? 14 : 17);   // whole words in a cover's width
    aurore::Label*    under = kit::label(text, aurore::Label::getFontScale() > LARGE_TEXT ? 13 : 15, ink);
    title->setMarginTop(aurore::dp(7));
    under->setMarginTop(aurore::dp(2));
    for (aurore::Label* label : { title, under }) {
        label->setSingleLine(label == under);
        label->setMaxWidth(aurore::dp(COVER));
        label->setShrinkToFit(label == under);
        column->addView(label);
    }
    // Two lines: the games of a series differ by the end of their names
    title->setLineHeight(1.2f);
    game_parts::set_lines(title, e.name, aurore::dp(COVER), 2, title->getFontSize() - aurore::dp(3));
    this->tile_lines.push_back(under);
    return column;
}

aurore::Box* ShoreShelf::line(size_t game)
{
    const Entry& e = this->all[game];
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setAlignItems(aurore::AlignItems::CENTER);
    row->setWidth(aurore::dp(GRID_W - RING));
    row->setHeight(aurore::dp(LINE));
    row->setPadding(0, aurore::dp(16), 0, aurore::dp(RING));
    row->setCornerRadius(aurore::dp(14));
    row->setHighlightCornerRadius(aurore::dp(14));
    auto* cover = new shore_parts::Cover(LINE_COVER, 9);
    cover->show_game(e.id, e.own ? e.own->icon : nullptr);
    row->addView(cover);
    const char*       ink = "cadran/text2";
    const std::string text = this->said_of(e, &ink);
    aurore::Label*    title = kit::label(e.name, 20);
    title->setSingleLine(true);
    title->setGrow(1);
    title->setShrink(1);
    title->setMargins(0, aurore::dp(16), 0, aurore::dp(16));
    row->addView(title);
    aurore::Label* under = kit::label(text, 17, ink);
    under->setSingleLine(true);
    under->setShrink(0);
    row->addView(under);
    this->tile_lines.push_back(under);
    this->bind(row, game);
    return row;
}

// What is on its way first: the button that asks for it is on the pane, the focus on the cover.
std::string ShoreShelf::said_of(const Entry& e, const char** ink) const
{
    if (!this->queued.contains(library::base_of(e.id))) return this->line_of(e, ink);
    *ink = "cadran/teal";
    return "pulka/shore/on_its_way"_i18n;
}

std::set<uint64_t> ShoreShelf::queued_now()
{
    std::set<uint64_t> games;
    for (const download::Job& j : download_flow::jobs())
        if (j.game_id && j.state != download::State::Done) games.insert(library::base_of(j.game_id));
    return games;
}

void ShoreShelf::say_queued()
{
    // Heard at each step of a download: only when a game came or went
    std::set<uint64_t> now = queued_now();
    if (now == this->queued) return;
    const std::set<uint64_t> before = std::exchange(this->queued, std::move(now));
    for (size_t i = 0; i < this->tile_lines.size(); i++) {
        const Entry&   e = this->all[this->tile_games[i]];
        const uint64_t game = library::base_of(e.id);
        if (before.contains(game) == this->queued.contains(game)) continue;
        const char* ink = "cadran/text2";
        ui::set_text(this->tile_lines[i], this->said_of(e, &ink));
        this->tile_lines[i]->setThemeColor("textColor", ink);
    }
}

// ---- The one under the focus

const ShoreShelf::Entry* ShoreShelf::current() const
{
    return this->at < this->tile_games.size() ? &this->all[this->tile_games[this->at]] : nullptr;
}

void ShoreShelf::point(size_t i)
{
    if (i >= this->tiles.size()) return;
    const bool moved = this->at != i;
    this->at = i;
    this->last = { this->current()->id, shelf_of(*this->current()) };
    if (moved) this->show_pane();
    if (!this->columns) return;   // shelves: all built, each keeps its own place
    // Up and Down keep the column
    if (this->columns > 1)
        for (const size_t row : { i / this->columns - 1, i / this->columns + 1 })
            if (row < (this->tiles.size() + this->columns - 1) / this->columns) {
                aurore::View* tile = this->tiles[std::min(row * this->columns + i % this->columns, this->tiles.size() - 1)];
                tile->getParent()->getParent()->setLastFocusedView(tile->getParent());
                tile->getParent()->setLastFocusedView(tile);
            }
    // Near the end: the next ones, once this frame is over
    const auto near_end = [this, i]() { return this->tiles.size() < this->shown.size() && i + COLUMNS * 2 >= this->tiles.size(); };
    if (near_end())
        aurore::sync(ui::guarded(this->alive, [this, near_end]() {
            if (near_end()) this->add_page();
        }));
}

void ShoreShelf::show_pane()
{
    if (const Entry* e = this->current()) this->pane->show_game({ e->id, e->name, e->found, e->own, lacks(*e), e->state.update_available });
}

void ShoreShelf::get()
{
    const Entry* e = this->current();
    if (!e || !e->found.data) return;
    const std::vector<size_t> items = library_flow::missing_of(*e->found.data, e->found.index);
    klog::info("home", "X: {} thing(s) to get of {:016X}", items.size(), e->id);
    if (!items.empty() && !download_flow::holds(e->id)) library_flow::take(*e->found.data, items, true);   // the pane says it
}

TypeToFind::Rows ShoreShelf::find_rows()
{
    if (this->homebrew_box->getVisibility() == aurore::Visibility::VISIBLE) return this->homebrew->find_rows();
    TypeToFind::Rows rows;
    // The shelves are all built; the grid is, up to the game found
    rows.count = (int)(this->columns ? this->shown.size() : this->tiles.size());
    rows.text = [this](int i) { return this->all[this->columns ? this->shown[(size_t)i] : this->tile_games[(size_t)i]].name; };
    rows.view = [this](int i) -> aurore::View* {
        while (this->columns && (size_t)i >= this->tiles.size() && this->tiles.size() < this->shown.size()) this->add_page();
        return (size_t)i < this->tiles.size() ? this->tiles[(size_t)i] : nullptr;
    };
    rows.current = focused_in(this->tiles);
    return rows;
}
