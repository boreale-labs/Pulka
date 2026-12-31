// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/game_page.hpp"
#include "util/title_id.hpp"
#include "tab/homebrew_panel.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/view/tool_chip.hpp>

#include "action/library_flow.hpp"
#include "action/library_icons.hpp"
#include "action/maintenance_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/source_install.hpp"
#include "activity/homebrew_activity.hpp"
#include "library/split_grid.hpp"
#include "library/server_reason.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/perf.hpp"
#include "view/game_tile.hpp"
#include "view/sight.hpp"
#include "view/source_words.hpp"
#include "view/waiting.hpp"

using namespace aurore::literals;

namespace homebrew_kind {

void show(ToolChip* chip, bool homebrew)
{
    chip->set_value(homebrew ? "pulka/tabs/homebrew"_i18n : "pulka/library/kind_games"_i18n);
    chip->set_active(homebrew);
}

void pick(bool homebrew, std::function<void(bool)> then)
{
    const std::vector<std::string> labels = { "pulka/library/kind_games"_i18n, "pulka/tabs/homebrew"_i18n };
    ui::pick("pulka/library/kind"_i18n, labels, homebrew ? 1 : 0, [then](int i) {
        klog::info("homebrew", "kind chosen: {}", i == 1 ? "homebrew" : "games");
        then(i == 1);
    });
}

} // namespace homebrew_kind

namespace
{
constexpr size_t PAGE = 60;   // tiles built at a time

bool holds(const std::string& name, const std::string& query)
{
    if (query.empty()) return true;
    auto it = std::search(name.begin(), name.end(), query.begin(), query.end(),
                          [](char a, char b) { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); });
    return it != name.end();
}

bool lower_before(const std::string& a, const std::string& b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char x, char y) { return std::tolower((unsigned char)x) < std::tolower((unsigned char)y); });
}
}   // namespace

HomebrewPanel::HomebrewPanel(aurore::Box* tiles_box, aurore::Label* status_label)
    : host(tiles_box), status(status_label)
{
    klog::debug("homebrew", "homebrew panel built");
    this->status->setSingleLine(false);   // a long reason wraps instead of running under the rail
    // A source read, one installed from its page
    this->listener = source_flow::listen(ui::guarded(this->alive, [this]() {
        if (this->box) this->rebuild();
    }));
}

HomebrewPanel::~HomebrewPanel()
{
    klog::debug("homebrew", "homebrew panel deleted");
    source_flow::unlisten(this->listener);
    *this->alive = false;
    if (this->tiles_alive) *this->tiles_alive = false;
}

void HomebrewPanel::beside(int covers, std::function<void(const Item*)> say)
{
    this->columns = covers;
    this->told = std::move(say);
}

void HomebrewPanel::tell()
{
    if (this->told) this->told(this->current < this->items.size() ? &this->items[this->current] : nullptr);
}

bool HomebrewPanel::Item::offers() const
{
    if (this->from != From::Source) return this->from == From::Server && this->state != 1;
    const homebrew::ByHand* there = this->state == 3 ? source_flow::by_hand(this->source, this->row->id) : nullptr;
    return this->row->installs && this->state != 1 && !(there && there->same);
}

void HomebrewPanel::take_current()
{
    if (this->current >= this->items.size()) return;
    const Item& item = this->items[this->current];
    klog::info("homebrew", "X: item {}, state {}", this->current, item.state);
    if (!item.offers()) return;
    if (item.from == Item::From::Server) return this->install(this->data, item.index);
    source_install::get(item.source, *item.row, [](bool) {});   // the panel hears of it
}

void HomebrewPanel::show(What wanted_now)
{
    if (!std::ranges::equal(wanted_now.servers, this->what.servers, {}, &lantern_kit::Server::id, &lantern_kit::Server::id)) {
        klog::debug("homebrew", "panel: other servers shown ({}), state dropped", wanted_now.servers.size());
        this->unread.clear();
        this->built_key.clear();
    }
    this->what = std::move(wanted_now);
    // Out of maintenance: read now
    for (const lantern_kit::Server& s : this->what.servers)
        if (this->closed.contains(s.id) && !maintenance_flow::closed(s)) {
            klog::debug("homebrew", "panel: a maintenance is over, its server read again");
            this->closed.erase(s.id);
            this->unread.erase(s.id);
        }
    this->take();
    if (this->what.sources && !std::exchange(this->asked, true)) source_flow::load(false, ui::guarded(this->alive, [this]() { this->rebuild(); }));
    this->load_next();
    this->rebuild();
}

void HomebrewPanel::take()
{
    const Data now = homebrew_flow::loaded(this->what.servers);
    if (now == this->data) return;
    klog::debug("homebrew", "panel: {} item(s) read", now ? now->list.items.size() : 0);
    this->data = now;
    this->built_key.clear();   // the tiles know their entries by their place
}

void HomebrewPanel::open(const std::string& id)
{
    this->wanted = id;
    if (this->data || !this->waiting) this->open_asked();
}

void HomebrewPanel::open_asked()
{
    if (this->wanted.empty()) return;
    if (this->data) {
        const auto& list = this->data->list.items;
        const auto  it = std::ranges::find_if(list, [this](const auto& item) { return this->wanted == std::string_view(item.entry.id); });
        if (it != list.end()) {
            this->wanted.clear();
            // Once the tab has the focus.
            aurore::sync(ui::guarded(this->alive, [this, index = (size_t)(it - list.begin())]() { this->open_item(index); }));
            return;
        }
    }
    if (this->waiting) return;   // another server may have it
    this->wanted.clear();
    if (!this->data) return;   // the status line says why
    klog::info("homebrew", "the homebrew asked is in no list");
    ui::info("pulka/notices/message_no_homebrew"_i18n);
}

void HomebrewPanel::reload()
{
    klog::info("homebrew", "reload of the homebrew list asked, reading {}", this->reading());
    if (this->what.sources) source_flow::load(true, ui::guarded(this->alive, [this]() { this->rebuild(); }));
    if (!this->waiting) {
        homebrew_flow::forget(this->what.servers);
        this->unread.clear();
        this->take();
        this->load_next();
    }
    this->rebuild();
}

bool HomebrewPanel::load_next()
{
    if (this->waiting) return true;
    const auto next = std::ranges::find_if(this->what.servers, [this](const lantern_kit::Server& s) {
        return !this->unread.contains(s.id) && !homebrew_flow::loaded({ s });
    });
    if (next == this->what.servers.end()) return false;
    this->waiting = true;
    klog::debug("homebrew", "reading a homebrew list");
    homebrew_flow::load(*next, ui::guarded(this->alive, [this, id = next->id, server = *next](const Data& read, const std::string& reason) {
        this->waiting = false;
        if (!read) {
            if (library::in_maintenance(reason)) {
                klog::info("homebrew", "homebrew list not read: its server is in maintenance");
                this->closed.insert(id);
            } else klog::warn("homebrew", "homebrew list not read: {}", reason);
            this->unread[id] = library_flow::reason_text(reason);
            // Once a run by itself, as the Catalogue does: then the list is read again.
            if (reason == library::TERMS_HELD) {
                server_sharing_flow::note_held(server.uid, true);
                server_sharing_flow::held(server, false, ui::guarded(this->alive, [this, id]() {
                    this->unread.erase(id);
                    this->load_next();
                }));
            }
        }
        this->take();
        this->load_next();
        this->rebuild();
        this->open_asked();
    }));
    return true;
}

std::vector<HomebrewPanel::Item> HomebrewPanel::gather() const
{
    std::vector<Item> out;
    // A category is the sources' word
    if (this->data && this->what.category.empty())
        for (size_t i = 0; i < this->data->list.items.size(); i++) {
            const lantern_app::HomebrewItem& one = this->data->list.items[i];
            const auto                       standing = homebrew_flow::standing(one);
            if (this->what.installed_only && standing == homebrew_flow::Standing::New) continue;
            // On a Switch 2, what is for a Switch 1 alone is shown when asked for, or once on the card.
            if (one.apart && !config::get().show_switch1_homebrew && standing == homebrew_flow::Standing::New) continue;
            if (!holds(one.name, this->what.query)) continue;
            Item item;
            item.index = i;
            item.key = std::string(one.entry.id);
            item.name = one.name;
            item.version = one.version;
            item.icon = one.icon;
            item.author = one.author;
            item.summary = one.summary.empty() ? one.description : one.summary;
            item.size = one.size;
            if (this->what.source.empty() && (this->what.sources || this->what.servers.size() > 1)) item.place = homebrew_flow::server_of(*this->data, i).name;
            item.state = standing == homebrew_flow::Standing::Update ? 2 : standing == homebrew_flow::Standing::Installed ? 1 : 0;
            item.apart = one.apart;
            out.push_back(std::move(item));
        }
    // Without the sources the servers' own order stands
    if (!this->what.sources) {
        std::ranges::stable_partition(out, [](const Item& item) { return !item.apart; });
        return out;
    }
    for (const source_flow::Data& from : source_flow::read()) {
        if (!this->what.source.empty() && from->address != this->what.source) continue;
        for (const open_source::Row& row : from->rows) {
            const auto standing = source_flow::standing(from, row);
            if (this->what.installed_only && standing == source_flow::Standing::New) continue;
            if (!this->what.category.empty() && row.category != this->what.category) continue;
            if (!holds(row.name, this->what.query) && !holds(row.summary, this->what.query) && !holds(row.author, this->what.query)) continue;
            Item item;
            item.from = Item::From::Source;
            item.source = from;
            item.row = &row;
            if (this->what.source.empty() && from->address != open_source::BIVOUAC) item.place = from->source.name;
            item.key = homebrew::key_of(from->address, row.id);
            item.name = row.name;
            item.version = row.version;
            item.icon = source_flow::picture(from, row.icon);
            item.date = row.date;
            item.size = row.size;
            item.state = standing == source_flow::Standing::Update ? 2 : standing == source_flow::Standing::Installed ? 1 : standing == source_flow::Standing::ByHand ? 3 : 0;
            out.push_back(std::move(item));
        }
    }
    if (this->what.installed_only && this->what.source.empty() && !source_flow::loading())
        for (const homebrew::Record& record : source_flow::strays()) {
            Item item;
            item.from = Item::From::Gone;
            item.key = homebrew::key_of(record);
            item.name = record.name.empty() ? record.id : record.name;
            item.version = record.version;
            item.state = 1;
            out.push_back(std::move(item));
        }
    if (this->what.installed_only && this->what.source.empty())
        for (const Title& title : this->what.titles) {
            if (!holds(title.name, this->what.query)) continue;
            // Listed already, by the file it opens: one tile is enough
            if (std::ranges::any_of(out, [&title](const Item& other) { return !lower_before(other.name, title.name) && !lower_before(title.name, other.name); }))
                continue;
            Item item;
            item.from = Item::From::Title;
            item.key = "title:" + title_id::text(title.id);
            item.name = title.name;
            item.title_id = title.id;
            item.art = title.icon;
            item.state = 1;
            out.push_back(std::move(item));
        }
    std::ranges::stable_sort(out, [order = this->what.order](const Item& a, const Item& b) {
        switch (order) {
        case Order::Updates:
            if ((a.state == 2) != (b.state == 2)) return a.state == 2;
            break;
        case Order::Largest:
            if (a.size != b.size) return a.size > b.size;
            break;
        case Order::Newest:
            if (a.date != b.date) return a.date > b.date;   // the servers do not say: last
            break;
        case Order::Best:
            if (!a.row != !b.row) return a.row != nullptr;
            if (a.row) return open_source::better(*a.row, *b.row);
            break;
        case Order::Name: break;
        }
        return lower_before(a.name, b.name);
    });
    // Whatever the order, those for the Switch 1 alone after the others
    std::ranges::stable_partition(out, [](const Item& item) { return !item.apart; });
    return out;
}

// How many, and from where; what could not be read, by its name.
std::string HomebrewPanel::state_line(const std::vector<Item>& shown) const
{
    std::vector<std::string> from;
    std::string              failed;
    const auto               fail = [&failed](const std::string& name, const std::string& text) { failed += (failed.empty() ? "" : "\n") + name + " · " + text; };
    if (this->what.category.empty())
        for (const lantern_kit::Server& s : this->what.servers) {
            if (const auto it = this->unread.find(s.id); it != this->unread.end()) fail(s.name, aurore::getStr("pulka/homebrew/failed", it->second));
            else if (homebrew_flow::loaded({ s })) from.push_back(s.name);
        }
    bool one_on = false;
    if (this->what.sources)
        for (const homebrew::Source& s : source_flow::sources().all()) {
            if (!s.on || (!this->what.source.empty() && s.address != this->what.source)) continue;
            one_on = true;
            const std::string name = s.name.empty() ? open_source::host_of(s.address) : s.name;
            if (const source_flow::Data read = source_flow::read_of(s.address)) {
                from.push_back(name);
                if (read->kept) fail(name, "pulka/sources/kept"_i18n);
            } else if (const std::string why = source_flow::failure(s.address); !why.empty()) {
                fail(name, aurore::getStr("pulka/homebrew/failed", library_flow::reason_text(why)));
            }
        }
    std::string names;
    for (const std::string& name : from) names += (names.empty() ? "" : ", ") + name;
    std::string line;
    if (shown.empty()) {
        const bool kept_out = !this->what.query.empty() || !this->what.category.empty();
        line = this->reading()                              ? "pulka/homebrew/reading"_i18n
               : this->what.servers.empty() && !one_on      ? "pulka/sources/none_on"_i18n
               : from.empty()                               ? ""
               : kept_out                                   ? "pulka/sources/none_kept"_i18n
               : this->what.installed_only                  ? "pulka/homebrew/none_installed_many"_i18n
                                                            : "pulka/homebrew/none_many"_i18n;
    } else {
        line = shown.size() == 1 ? aurore::getStr("pulka/homebrew/count_one", names) : aurore::getStr("pulka/homebrew/count", shown.size(), names);
        if (names.empty()) line = "pulka/homebrew/reading"_i18n;
    }
    if (!failed.empty()) line += (line.empty() ? "" : "\n") + failed;
    return line.empty() ? " " : line;
}

void HomebrewPanel::rebuild()
{
    perf::Timed timed("Homebrew list");   // the diagnostic report's timings
    const auto        started = std::chrono::steady_clock::now();
    std::vector<Item> now = this->gather();
    const size_t      updates = (size_t)std::ranges::count(now, 2, &Item::state);
    const std::string said = this->state_line(now);
    // Beside a pane, on the pill's own line when there is one: the first covers stay high
    const bool        on_pill = this->columns && updates && !said.contains('\n');
    ui::set_text(this->status, on_pill ? "" : said);
    ui::set_visible(this->status, !on_pill);
    std::string  key = (on_pill ? said : "") + std::to_string(now.size()) + "\n";
    for (const Item& item : now)
        key += item.key + "|" + std::to_string(item.state) + (item.apart ? "a|" : "|") + (item.row ? item.row->rev : item.version) + "\n";
    if (key == this->built_key && this->box) {
        // The same ones: only read again, their tiles stay
        this->items = std::move(now);
        this->tell();
        klog::verbose("homebrew", "rebuild skipped: {} item(s) unchanged", this->items.size());
        return;
    }
    // The one under the focus, or the first of those left there, has it again; the one it comes back to once a page or a dialog closes too
    int focused = focused_in(this->tiles);
    if (focused < 0) {
        aurore::View* last = this->host->getLastFocusedView();
        for (auto* in = dynamic_cast<aurore::Box*>(last); in && in->getLastFocusedView(); in = dynamic_cast<aurore::Box*>(last)) last = in->getLastFocusedView();
        for (; last && focused < 0; last = last->getParent())
            if (const auto tile = std::ranges::find(this->tiles, last); tile != this->tiles.end()) focused = (int)(tile - this->tiles.begin());
    }
    const std::string was = focused >= 0 && (size_t)focused < this->items.size() ? this->items[(size_t)focused].key : "";
    this->built_key = key;
    this->items = std::move(now);
    this->split = this->items.size() - (size_t)std::ranges::count(this->items, true, &Item::apart);
    this->last_row = nullptr;

    // New tiles in a new box, the focus moved, then the old one removed.
    const Sight sight(this->host);
    if (this->tiles_alive) *this->tiles_alive = false;
    this->tiles_alive = ui::make_alive();
    this->box = new aurore::Box(aurore::Axis::COLUMN);
    this->box->setAlignItems(aurore::AlignItems::FLEX_START);
    if (!this->columns) this->box->setPaddingLeft((GameTile::room() - (float)GameTile::columns() * GameTile::WIDTH) / 2);
    this->tiles.clear();
    this->current = 0;
    ++this->generation;
    aurore::View* first = nullptr;
    if (updates > 0) {
        // One pill to bring every update, above the tiles.
        auto* all = new ToolChip("download", "pulka/homebrew/update_all"_i18n);
        all->set_value(std::to_string(updates));
        all->set_active(true);
        all->setMarginBottom(12);
        if (!this->columns) all->setMarginLeft((GameTile::WIDTH - GameTile::COVER) / 2);   // where the covers begin
        all->registerClickAction([this, updates](aurore::View*) {
            klog::info("homebrew", "A: update all ({} update(s))", updates);
            this->update_all();
            return true;
        });
        first = all;
        if (on_pill) {
            auto* line = new aurore::Box(aurore::Axis::ROW);
            line->setAlignItems(aurore::AlignItems::CENTER);
            line->addView(all);
            aurore::Label* beside = cadran::kit::label(said, 17, "cadran/text2");
            beside->setMarginLeft(16);
            beside->setMarginBottom(12);
            line->addView(beside);
            this->box->addView(line);
        } else {
            this->box->addView(all);
        }
    }
    this->add_tiles();
    const auto same = std::ranges::find(this->items, was, &Item::key);
    if (!was.empty() && same != this->items.end()) {
        this->current = (size_t)(same - this->items.begin());
        while (this->tiles.size() <= this->current) this->add_tiles();
        first = this->tiles[this->current];
    }
    if (!first && !this->tiles.empty()) first = this->tiles.front();
    aurore::View* old = this->host->getChildren().empty() ? nullptr : this->host->getChildren()[0];
    this->host->addView(this->box);
    if (old) {
        bool inside = false;
        for (aurore::View* v = aurore::Application::getCurrentFocus(); v; v = v->hasParent() ? v->getParent() : nullptr)
            inside |= v == old;
        // Or it comes back once a dialog over them closes: to the first, not up to the pills
        bool rested = false;
        if (!inside)
            for (aurore::View* v = this->host->getLastFocusedView(); v; v = v->getParent()) rested |= v == old;
        if (inside && first) aurore::Application::giveFocus(first);
        this->host->removeView(old);
        if (rested && first)
            for (aurore::Box* up = this->host; up; up = up->getParent()) up->setLastFocusedView(first);
        sight.restore(this->tiles_alive, inside || rested ? first : nullptr);
    }
    this->tell();
    klog::debug("homebrew", "rebuilt: {} item(s) shown, {} update(s), order {}, {} query char(s), {} ms", this->items.size(), updates,
                (int)this->what.order, this->what.query.size(),
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
}

void HomebrewPanel::add_tiles()
{
    const size_t per_row = (size_t)(this->columns ? this->columns : GameTile::columns());
    const size_t until = std::min(this->items.size(), this->tiles.size() + PAGE / per_row * per_row);
    while (this->tiles.size() < until) {
        if (this->tiles.size() == this->split) {
            aurore::Label* heading = cadran::kit::label("pulka/homebrew/switch1_only"_i18n, 19, "cadran/text2");
            heading->setMarginTop(this->split ? 10 : 0);
            heading->setMarginBottom(12);
            if (!this->columns) heading->setMarginLeft((GameTile::WIDTH - GameTile::COVER) / 2);   // where the covers begin
            this->box->addView(heading);
        }
        if (library::split_cell(this->tiles.size(), this->split, per_row).column == 0) {
            this->last_row = new aurore::Box(aurore::Axis::ROW);
            if (this->columns) this->last_row->setMarginLeft(-GameTile::SMALL_LEFT);
            this->box->addView(this->last_row);
        }
        this->last_row->addView(this->make_tile(this->tiles.size()));
    }
}

void HomebrewPanel::keep_column()
{
    const size_t per_row = (size_t)(this->columns ? this->columns : GameTile::columns());
    const library::Cell at = library::split_cell(this->current, this->split, per_row);
    for (const size_t row : { at.row - 1, at.row + 1 }) {   // above the first wraps past the last
        if (row >= library::split_rows(this->tiles.size(), this->split, per_row)) continue;
        aurore::View* tile = this->tiles[library::split_index(row, at.column, this->split, this->tiles.size(), per_row)];
        tile->getParent()->setLastFocusedView(tile);
    }
}

GameTile* HomebrewPanel::make_tile(size_t at)
{
    const Item& item = this->items[at];
    auto*       tile = new GameTile(this->columns ? GameTile::SMALL : GameTile::COVER);
    tile->set_name(item.name);
    // Under a small cover there is no room for both what is new and where it is from: its pane says it
    const std::string place = this->columns && item.state ? "" : item.place;
    const auto say = [&](const std::string& text, const char* ink) {
        // Its place is worth more than its grade, or the end of both would be cut
        const bool alone = this->columns && !place.empty();
        tile->set_detail(alone ? place : text + (text.empty() || place.empty() ? "" : " · ") + place);
        tile->set_detail_color(ink);
        if (!this->columns && !text.empty() && !place.empty()) tile->wrap_detail();   // both are read whole, on two lines
    };
    if (item.from == Item::From::Gone) {
        say("pulka/sources/gone"_i18n, "cadran/amber");
        tile->wrap_detail();
    } else if (item.state == 2) {
        say("pulka/homebrew/update_available"_i18n, "cadran/amber");
        tile->set_badge("download", "cadran/amber");
    } else if (item.state == 1) {
        say("pulka/homebrew/installed"_i18n, "cadran/teal");
        tile->set_badge("check", "cadran/teal");
    } else if (item.state == 3) {
        say("pulka/sources/by_hand"_i18n, "cadran/text2");
    } else if (item.row) {
        say(item.row->ended() ? source_words::upkeep(item.row->upkeep).text : source_words::grade_short(item.row->grade), item.row->ended() ? "cadran/amber" : "cadran/text2");
    } else {
        say(item.version, "cadran/text3");
    }
    // One quiet sign, the same for all; what stands on the console keeps its own mark
    if (item.row && item.row->deep && item.state != 1 && item.state != 2) tile->set_badge(source_words::deep().icon, "cadran/text3");
    tile->registerClickAction([this, at](aurore::View*) {
        klog::info("homebrew", "A: item {} opened", at);
        this->open_tile(at);
        return true;
    });
    tile->addGestureRecognizer(new aurore::TapGestureRecognizer(tile));
    tile->getFocusEvent()->subscribe([this, at](aurore::View*) {
        const bool moved = std::exchange(this->current, at) != at;
        if (moved) this->tell();
        this->keep_column();
        if (at + (size_t)GameTile::columns() < this->tiles.size() || this->tiles.size() == this->items.size()) return;
        aurore::sync(ui::guarded(this->alive, [this, gen = this->generation]() {
            if (gen != this->generation) return;
            this->add_tiles();
            this->keep_column();
        }));
    });
    this->tiles.push_back(tile);
    if (item.art)
        library_icons::decode(item.art,
                              [weak = ui::Weak(this->alive), this, at, gen = this->generation](const library_icons::Picture& p) {
                                  const ui::Alive held = weak.lock();
                                  if (p && held && *held && gen == this->generation && at < this->tiles.size())
                                      this->tiles[at]->set_icon(p->rgba.data(), p->width, p->height);
                              },
                              256, 256);
    if (!item.icon.empty())
        library_icons::picture(item.icon, 256, 256,
                               [weak = ui::Weak(this->alive), this, at, gen = this->generation](const library_icons::Picture& p) {
                                   const ui::Alive held = weak.lock();
                                   if (p && held && *held && gen == this->generation && at < this->tiles.size())
                                       this->tiles[at]->set_icon(p->rgba.data(), p->width, p->height);
                               });
    return tile;
}

TypeToFind::Rows HomebrewPanel::find_rows()
{
    TypeToFind::Rows rows;
    rows.count = (int)this->items.size();
    rows.text = [this](int i) { return this->items[(size_t)i].name; };
    rows.view = [this](int i) -> aurore::View* {
        while ((size_t)i >= this->tiles.size() && this->tiles.size() < this->items.size()) this->add_tiles();
        return (size_t)i < this->tiles.size() ? this->tiles[(size_t)i] : nullptr;
    };
    rows.current = focused_in(this->tiles);
    return rows;
}

void HomebrewPanel::open_tile(size_t at)
{
    if (at >= this->items.size()) return;
    const Item& item = this->items[at];
    switch (item.from) {
    case Item::From::Server: return this->open_item(item.index);
    case Item::From::Source: return HomebrewActivity::open(item.source, item.row->id);
    case Item::From::Gone: return this->open_gone(item.key, item.name);
    case Item::From::Title:
        return game_page::open_console(item.title_id, ui::guarded(this->alive, [this](const game_page::Games&) { this->reload(); }));
    }
}

// Its source has it no longer, or is off: it stays, and can go.
void HomebrewPanel::open_gone(const std::string& key, const std::string& name)
{
    safe_sheet::open(name, { { "pulka/homebrew/remove"_i18n, ui::guarded(this->alive, [this, key, name]() {
                                  source_install::remove(key, name, ui::guarded(this->alive, [this]() { this->rebuild(); }));
                              }), "trash", "", "", ui::Choice::Tone::DANGER } },
                     "pulka/sources/gone_text"_i18n);
}

// The sheet of an entry: what it is, then what can be done with it.
void HomebrewPanel::open_item(size_t index)
{
    if (!this->data || index >= this->data->list.items.size()) {
        klog::debug("homebrew", "item {} not opened: out of range", index);
        return;
    }
    const auto& item = this->data->list.items[index];
    const auto  st = homebrew_flow::standing(item);
    const std::string item_id(item.entry.id);
    klog::debug("homebrew", "item {} sheet: standing {}, size {}, port {}", item_id, (int)st, item.size, item.entry.port.has_value());

    std::string about = item.version;
    if (!item.author.empty()) about += (about.empty() ? "" : " · ") + item.author;
    if (item.size) about += (about.empty() ? "" : " · ") + library_flow::size_text(item.size);
    const std::string& text = item.summary.empty() ? item.description : item.summary;
    if (this->data->servers.size() > 1) about += (about.empty() ? "" : " · ") + homebrew_flow::server_of(*this->data, index).name;
    if (!text.empty()) about += (about.empty() ? "" : "\n") + text;

    using Choice = ui::Choice;
    std::vector<Choice> lines;
    lines.emplace_back(st == homebrew_flow::Standing::New      ? "pulka/homebrew/install"_i18n
                       : st == homebrew_flow::Standing::Update ? "pulka/homebrew/update"_i18n
                                                               : "pulka/homebrew/reinstall"_i18n,
                       ui::guarded(this->alive, [this, from = this->data, index]() { this->install(from, index); }), "download");
    // A port needs the user's own game data (SPEC.md 8.6): one more line
    // looks for it on the SD card.
    if (item.entry.port)
        lines.emplace_back("pulka/homebrew/check_data"_i18n, ui::guarded(this->alive, [this, from = this->data, index]() { this->check_data(from, index); }),
                           "eye");
    if (st != homebrew_flow::Standing::New)
        lines.emplace_back("pulka/homebrew/remove"_i18n, ui::guarded(this->alive, [this, item_id]() { this->remove(item_id); }),
                           "trash", "", "", Choice::Tone::DANGER);
    safe_sheet::open(item.name, lines, about);
}

void HomebrewPanel::install(const Data& from, size_t index)
{
    if (ui::refuse_read_only() || !from || index >= from->list.items.size()) {
        klog::warn("homebrew", "install refused: read-only mode or no such item");
        return;
    }
    if (homebrew_flow::busy()) {
        klog::warn("homebrew", "install refused: another operation is running");
        ui::info("pulka/homebrew/busy"_i18n);
        return;
    }
    const std::string name = from->list.items[index].name;
    klog::info("homebrew", "install asked: item {}", std::string(from->list.items[index].entry.id));
    const auto wait = Waiting::now(aurore::getStr("pulka/homebrew/installing", name));
    homebrew_flow::install(from, index, ui::guarded(this->alive, [this, from, index, wait, name](std::string why) { wait->close(ui::guarded(this->alive, [this, from, index, name, why]() {
        if (why == homebrew_flow::DECLINED) {
            klog::info("homebrew", "install declined");
            return;   // nothing changed: the focus stays on its tile
        }
        if (!why.empty()) klog::warn("homebrew", "install failed: {}", why);
        else klog::info("homebrew", "install done");
        if (server_sharing_flow::failed(from->server, why, ui::guarded(this->alive, [this, from, index]() { this->install(from, index); }))) return;
        if (!why.empty()) ui::error(aurore::getStr("pulka/homebrew/install_failed", name), library_flow::reason_text(why));
        else {
            std::string line = aurore::getStr("pulka/homebrew/installed_ok", name);
            if (!homebrew_flow::origin().empty()) line += "\n" + homebrew_flow::origin();
            if (const std::string note = homebrew_flow::exchange_note(); !note.empty()) line += "\n\n" + note;
            ui::info(line);
        }
        this->built_key.clear();
        this->rebuild();
    })); }));
}

void HomebrewPanel::update_all()
{
    if (ui::refuse_read_only()) {
        klog::warn("homebrew", "update all refused: read-only mode");
        return;
    }
    if (homebrew_flow::busy()) {
        klog::warn("homebrew", "update all refused: another operation is running");
        ui::info("pulka/homebrew/busy"_i18n);
        return;
    }
    auto todo = std::make_shared<std::vector<size_t>>();
    for (const Item& item : this->items)
        if (item.state == 2 && item.from == Item::From::Server) todo->push_back(item.index);
    klog::info("homebrew", "update all: {} item(s) of the servers", todo->size());
    if (!todo->empty()) this->update_step(this->data, todo, 0, 0);
    else this->update_sources(0);
}

void HomebrewPanel::update_sources(size_t done)
{
    std::vector<source_flow::Pending> pending;
    for (const Item& item : this->items)
        if (item.state == 2 && item.row) pending.push_back({ item.source, *item.row });
    if (!pending.empty()) source_install::update_all(pending, done, [](bool) {});   // the panel hears of each
}

// The `at`th of `todo`; on to the next when it is done or its paths were
// refused, stopped with the reason when it fails. `done` counts the ones
// installed.
void HomebrewPanel::update_step(const Data& from, const std::shared_ptr<std::vector<size_t>>& todo, size_t at, size_t done)
{
    if (at >= todo->size()) {
        klog::info("homebrew", "update all finished: {} of {} installed", done, todo->size());
        this->built_key.clear();
        // The sources' have the last word
        const bool more = std::ranges::any_of(this->items, [](const Item& item) { return item.state == 2 && item.row; });
        this->rebuild();
        if (more) return this->update_sources(done);
        if (done > 0) {
            std::string line = aurore::getStr("pulka/homebrew/updated_all", done);
            if (const std::string note = homebrew_flow::exchange_note(); !note.empty()) line += "\n\n" + note;
            ui::info(line);
        }
        return;
    }
    const std::string name = from->list.items[(*todo)[at]].name;
    klog::debug("homebrew", "update step {}/{}", at + 1, todo->size());
    const auto wait = Waiting::now(aurore::getStr("pulka/homebrew/updating", name, at + 1, todo->size()));
    homebrew_flow::install(from, (*todo)[at], ui::guarded(this->alive, [this, from, wait, name, todo, at, done](std::string why) { wait->close(ui::guarded(this->alive, [this, from, name, todo, at, done, why]() {
        this->built_key.clear();
        if (!why.empty() && why != homebrew_flow::DECLINED) {
            klog::warn("homebrew", "update step {} failed: {}", at + 1, why);
            if (!server_sharing_flow::failed(from->server, why, ui::guarded(this->alive, [this, from, todo, at, done]() { this->update_step(from, todo, at, done); })))
                ui::error(aurore::getStr("pulka/homebrew/install_failed", name), library_flow::reason_text(why));
            this->rebuild();
            return;
        }
        this->update_step(from, todo, at + 1, done + (why.empty() ? 1 : 0));
    })); }));
}

void HomebrewPanel::remove(const std::string& id)
{
    if (ui::refuse_read_only()) {
        klog::warn("homebrew", "removal refused: read-only mode");
        return;
    }
    const std::string why = homebrew_flow::remove(id);
    klog::info("homebrew", "removal of {}: {}", id, why.empty() ? "done" : why);
    if (!why.empty()) ui::error("pulka/homebrew/remove_failed"_i18n, why);
    this->built_key.clear();
    this->rebuild();
}

void HomebrewPanel::check_data(const Data& from, size_t index)
{
    if (!from || index >= from->list.items.size()) return;
    const std::string name = from->list.items[index].name;
    klog::info("homebrew", "check of the game data asked: item {}", std::string(from->list.items[index].entry.id));
    const auto wait = Waiting::now("pulka/homebrew/checking_data"_i18n);
    homebrew_flow::check_data(from->list.items[index], ui::guarded(this->alive, [wait, name](lantern_app::PortData got) { wait->close([name, got]() {
        klog::debug("homebrew", "data check: error \"{}\", ready {}, unverified {}, {} missing", got.error, got.ready, got.unverified,
                    got.missing.size());
        if (!got.error.empty()) {
            ui::error(aurore::getStr("pulka/homebrew/data_failed", name), got.error);
        } else if (got.ready) {
            ui::info(aurore::getStr(got.unverified ? "pulka/homebrew/data_unverified" : "pulka/homebrew/data_ready", name));
        } else {
            std::string lines;
            for (const std::string& m : got.missing) lines += (lines.empty() ? "" : "\n") + m;
            ui::info(aurore::getStr("pulka/homebrew/data_missing", name, lines));
        }
    }); }));
}
