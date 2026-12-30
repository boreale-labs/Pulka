// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "activity/shore_page.hpp"

#include <algorithm>
#include <utility>

#include <aurore/cadran/ui/cadran_kit.hpp>
#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/ui/live_prefs.hpp>
#include <aurore/cadran/ui/mosaic.hpp>
#include <aurore/cadran/view/cadran_icon.hpp>

#include "action/download_flow.hpp"
#include "action/insights.hpp"
#include "action/installed_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/play_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/safe_sheet.hpp"
#include "action/sheet_flow.hpp"
#include "action/space_logic.hpp"
#include "action/wishlist.hpp"
#include "activity/tabs.hpp"
#include "core/capabilities.h"
#include "library/titles.hpp"
#include "titledb/nlib.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/patches.hpp"
#include "util/perf.hpp"
#include "view/game_parts.hpp"
#include "view/line_text.hpp"

using namespace aurore::literals;
namespace scene_ = horizon_scene;
namespace kit = cadran::kit;

namespace
{
constexpr float  SHORE = 500;
constexpr float  WORDS_TOP = 104, BUTTONS_TOP = 398, PANE_TOP = 104, FACTS_TOP = 536;
constexpr float  PANE_W = 420, PANE_H = 372, WORDS_W = 680, LINE_H = 44;
constexpr size_t LINES = 4;         // on the pane; the add-ons go on one line past it
constexpr int    LONG_NAME = 18;    // letters from which a name goes on two lines

int letters(const std::string& text)
{
    return (int)std::ranges::count_if(text, [](char c) { return ((unsigned char)c & 0xC0) != 0x80; });
}

// What is taken: a square, filled with a tick in it, or empty.
class Tick : public aurore::Box
{
  public:
    Tick()
    {
        this->setWidth(aurore::dp(26));
        this->setHeight(aurore::dp(26));
        this->setShrink(0);
        this->setCornerRadius(aurore::dp(7));
        this->setBorderThickness(aurore::dp(2));
        this->setAlignItems(aurore::AlignItems::CENTER);
        this->setJustifyContent(aurore::JustifyContent::CENTER);
        this->mark = kit::icon("check", 18, "aurore/background");
        this->addView(this->mark);
        this->set(true);
    }
    void set(bool on)
    {
        this->setThemeColor("backgroundColor", on ? "cadran/text" : "cadran/none");
        this->setThemeColor("borderColor", on ? "cadran/text" : "cadran/text3");
        ui::set_visible(this->mark, on);
    }

  private:
    CadranIcon* mark = nullptr;
};
}   // namespace

ShorePage::ShorePage(Page shown) : page(std::move(shown))
{
}

ShorePage::~ShorePage()
{
    klog::debug("game", "shore page closed: {:016X}", this->page.title_id);
    download_flow::unlisten(this->listener);
    insights::unlisten(this->insights_listener);
    maintenance_flow::unlisten(this->maintenance_listener);
    *this->alive = false;
}

void ShorePage::show(Page page)
{
    klog::info("game", "opening {:016X} on the shore, installed {}, {} update(s), {} DLC(s)", page.title_id, page.lines.installed,
               page.lines.update_count, page.lines.dlc_count);
    aurore::Application::pushActivity(new ShorePage(std::move(page)));
}

aurore::View* ShorePage::createContentView()
{
    this->screen = new scene_::Screen();
    return this->screen;
}

void ShorePage::onContentAvailable()
{
    perf::Timed timed("Game screen open");   // the diagnostic report's timings
    // For the smoke test
    klog::info("game", "shore page shown: {:016X}", this->page.title_id);
    scene_::Canvas& canvas = this->screen->canvas();

    this->words = new aurore::Box(aurore::Axis::COLUMN);
    this->words->setAlignItems(aurore::AlignItems::FLEX_START);
    this->words->setJustifyContent(aurore::JustifyContent::FLEX_END);
    this->words->setHeight(aurore::dp(BUTTONS_TOP - 26 - WORDS_TOP));
    const bool     two = letters(this->page.name) > LONG_NAME;
    aurore::Label* name = scene_::words(this->page.name, two ? 52 : 66, "cadran/text", true);
    name->setMaxWidth(aurore::dp(WORDS_W));
    if (two) {
        name->setShrinkToFit(false);
        name->setSingleLine(false);
        name->setLineHeight(1.05f);
    }
    this->words->addView(name);
    auto* stands = new aurore::Box(aurore::Axis::ROW);
    stands->setAlignItems(aurore::AlignItems::CENTER);
    stands->setMarginTop(aurore::dp(14));
    this->answer_icon = kit::icon("info", 24, "cadran/text2");
    this->answer_icon->setShrink(0);
    this->answer_icon->setMarginRight(aurore::dp(10));
    stands->addView(this->answer_icon);
    this->answer = scene_::words(" ", 24, "cadran/text2", true);
    this->answer->setMaxWidth(aurore::dp(WORDS_W - 34));
    stands->addView(this->answer);
    this->words->addView(stands);
    this->about = scene_::words("", 22, "cadran/text");
    this->about->setShrinkToFit(false);
    this->about->setSingleLine(false);
    this->about->setMaxWidth(aurore::dp(WORDS_W));
    this->about->setMarginTop(aurore::dp(12));
    this->words->addView(this->about);
    this->credit = scene_::words("", 15, "cadran/text2");
    this->credit->setMaxWidth(aurore::dp(WORDS_W));
    this->credit->setMarginTop(aurore::dp(4));
    this->words->addView(this->credit);
    canvas.put(this->words, WORDS_TOP);

    this->buttons = new horizon_parts::Actions();
    canvas.put(this->buttons, BUTTONS_TOP);
    this->buttons->setPositionRight(aurore::dp(scene_::SIDES + PANE_W + 24));
    this->facts = canvas.row(FACTS_TOP);
    this->facts->setGap(aurore::dp(48));
    this->facts->setAlignItems(aurore::AlignItems::FLEX_START);

    this->sheet = sheet_flow::kept(this->page.title_id);
    this->tell();
    this->lay();
    this->show_facts();
    this->sky = std::make_unique<shore_parts::Sky>(this->screen->scene(), SHORE, [this]() { this->wear(); });
    this->sky->show(this->page.title_id, this->sheet.banner_url);

    aurore::View* content = this->getContentView();
    content->registerAction("hints/back"_i18n, aurore::BUTTON_B, [](aurore::View*) {
        aurore::Application::popActivity(aurore::TransitionAnimation::FADE);
        return true;
    }, false, false, aurore::SOUND_BACK);
    content->registerAction("pulka/shore/whole"_i18n, aurore::BUTTON_RB, [this](aurore::View*) {
        this->open_whole();
        return true;
    });
    // In the downloads, or installed: said as it happens
    const auto changed = ui::guarded(this->alive, [this]() { this->refresh(); });
    this->listener = download_flow::listen(changed);
    this->insights_listener = insights::listen(changed);
    this->maintenance_listener = maintenance_flow::listen(changed);
    if (!this->page.title_id) return;
    this->offer_shots();
    sheet_flow::read(this->page.title_id, ui::guarded(this->alive, [this](const library::Sheet& fresh) { this->take_sheet(fresh); }));
    nlib_flow::details(this->page.title_id, ui::guarded(this->alive, [this](const std::shared_ptr<const titledb::Details>& d) {
        if (!d) return;
        this->details = d;
        this->tell();
        this->show_facts();
        this->offer_shots();
    }));
}

void ShorePage::take_sheet(const library::Sheet& fresh)
{
    if (fresh == this->sheet) return;
    klog::debug("game", "shore page: its sheet changed");
    const bool banner = fresh.banner_url != this->sheet.banner_url;
    this->sheet = fresh;
    this->tell();
    this->show_facts();
    this->offer_shots();
    if (banner) this->sky->show(this->page.title_id, this->sheet.banner_url);
}

void ShorePage::offer_shots()
{
    const bool offered = !this->shots.empty();
    this->shots.clear();
    if (this->details && this->details->screens > 0)
        for (int n = 1; n <= this->details->screens; n++)
            this->shots.push_back(titledb::nlib_screen_url(library::base_of(this->page.title_id), n));
    else
        this->shots = this->sheet.screenshots;
    if (offered || this->shots.empty()) return;
    this->getContentView()->registerAction("pulka/game/screenshots"_i18n, aurore::BUTTON_X, [this](aurore::View*) {
        if (this->shots.empty()) return true;
        klog::info("game", "X: {} screenshot(s)", this->shots.size());
        aurore::Application::pushActivity(new game_parts::ShotActivity(this->shots, 1), aurore::TransitionAnimation::FADE);
        return true;
    });
    aurore::Application::getGlobalHintsUpdateEvent()->fire();
}

// What it is about, on two lines at most: the name and where the console stands are over it. Nlib API's
// introduction, else its server's text with who wrote it, else who publishes it.
void ShorePage::tell()
{
    const bool        own = this->details && !this->details->intro.empty();
    const std::string said = own                          ? this->details->intro
                             : !this->sheet.summary.empty() ? this->sheet.summary
                                                            : nlib_flow::facts(this->page.title_id).publisher;
    game_parts::set_lines(this->about, said, aurore::dp(WORDS_W), 2);
    const std::string by = own || this->sheet.summary.empty() ? "" : game_parts::credit_line(this->sheet, "summary");
    ui::set_text(this->credit, by);
    ui::set_visible(this->credit, !by.empty());
}

game_answer::Game ShorePage::game() const
{
    return { this->page.title_id, this->page.lines, this->page.data, this->page.index };
}

std::string ShorePage::look() const
{
    std::string out = installed_flow::version_of(this->page.title_id) + "|" + game_answer::closed(this->game()) + "|" + (this->page.lines.installed ? "1" : "0");
    if (this->page.data)
        for (const size_t i : library_flow::missing_of(*this->page.data, this->page.index)) out += "," + std::to_string(i);
    if (!this->coming) return out;
    const auto way = group_progress::way_on(*this->coming);
    const auto progress = group_progress::of(*this->coming);
    out += "|" + (way ? way->id + way->text : "") + (progress.pausing ? "p" : "") + std::to_string((int)progress.state);
    for (const size_t i : this->coming->jobs) out += "," + download_flow::jobs()[i].id;
    return out;
}

void ShorePage::refresh()
{
    const bool was = this->coming.has_value();
    this->coming = group_progress::of_game(this->page.title_id);
    const auto now = library_flow::installed();
    if (this->page.again && now != this->had) {
        this->page.lines = this->page.again();
        this->had = now;
    } else if (was && !this->coming && std::ranges::any_of(download_flow::jobs(), [this](const download::Job& job) {
                   return job.state == download::State::Done && job.game_id && library::base_of(job.game_id) == library::base_of(this->page.title_id);
               })) {
        return;   // just installed: the console's games are being read again, and this is told then
    }
    if (this->look() != this->laid) return this->lay();
    this->show_answer();
    if (this->coming) this->show_download(*this->coming);
}

void ShorePage::lay()
{
    // The focus stays on the button it was on, when it is there still
    aurore::View*     focus = this->screen->isChildFocused() ? aurore::Application::getCurrentFocus() : nullptr;
    const std::string button = focus && focus->getParent() == this->buttons ? focus->getId() : "";
    this->coming = group_progress::of_game(this->page.title_id);
    if (!this->had) this->had = library_flow::installed();
    this->laid = this->look();
    this->read_lines();
    klog::debug("game", "shore page: {} line(s) to install, in the downloads {}", this->lines.size(), this->coming.has_value());
    this->show_answer();
    this->add_pane();
    this->add_buttons();
    this->show_choice();
    if (this->coming) this->show_download(*this->coming);
    this->wear();
    this->screen->canvas().setLastFocusedView(this->buttons);
    if (!focus) return;
    aurore::View* again = button.empty() ? nullptr : this->buttons->getView(button);
    aurore::Application::giveFocus(again ? again : this->buttons);
}

void ShorePage::show_answer()
{
    const game_answer::Answer said = game_answer::of(this->game());
    if (this->answer->getFullText() != said.text && !this->coming) klog::info("game", "shore page says: {}", said.text);
    ui::set_text(this->answer, said.text);
    if (this->answer_look == std::string(said.icon) + said.ink) return;
    this->answer_look = std::string(said.icon) + said.ink;
    this->answer->setThemeColor("textColor", said.ink);
    this->answer_icon->setIcon(said.icon);
    this->answer_icon->setThemeColor("color", said.ink);
    if (this->sky) this->wear();
}

// The game's name is on the screen already: its packages without it.
std::string ShorePage::short_name(const std::string& name) const
{
    if (!name.starts_with(this->page.name)) return name;
    const size_t at = name.find_first_not_of(" -:", this->page.name.size());
    if (at == std::string::npos) return name;
    for (const std::string_view dash : { "\u2013 ", "\u2014 " })
        if (name.compare(at, dash.size(), dash) == 0 && at + dash.size() < name.size()) return name.substr(at + dash.size());
    return at == this->page.name.size() ? name : name.substr(at);
}

void ShorePage::read_lines()
{
    this->lines.clear();
    if (!this->page.data) return;
    const library::Title&             t = this->page.data->titles[this->page.index];
    const std::vector<library::Item>& items = this->page.data->fetch.catalog.items;
    std::vector<size_t>               dlcs;
    for (const size_t i : library_flow::missing_of(*this->page.data, this->page.index)) {
        const library::Item& item = items[i];
        if (library::is_game_item(t, i)) this->lines.push_back({ library_flow::game_text(t, i), { i }, item.size });
        else if (std::ranges::contains(t.updates, i))
            this->lines.push_back({ library_flow::update_text(item), { i }, item.size });
        else dlcs.push_back(i);
    }
    if (this->lines.size() + dlcs.size() <= LINES) {
        for (const size_t i : dlcs) this->lines.push_back({ this->short_name(library::clean_name(items[i].name)), { i }, items[i].size });
    } else {
        const uint64_t size = library_flow::size_of(*this->page.data, dlcs);
        this->lines.push_back({ aurore::getStr("pulka/library/dlc_count", dlcs.size()), std::move(dlcs), size });
    }
}

void ShorePage::add_pane()
{
    scene_::Canvas& canvas = this->screen->canvas();
    if (this->pane) canvas.removeView(this->pane);
    this->total = this->left = this->stage = this->far = this->pace = nullptr;
    this->parts.clear();
    this->room = nullptr;
    this->pane = new horizon_parts::Glass(aurore::Axis::COLUMN);
    this->pane->setAlignItems(aurore::AlignItems::STRETCH);
    this->pane->setPadding(aurore::dp(24), aurore::dp(28), aurore::dp(22), aurore::dp(28));
    this->pane->setMaxHeight(aurore::dp(PANE_H));
    canvas.put(this->pane, PANE_TOP);
    this->pane->setPositionLeft(aurore::View::AUTO);
    this->pane->setWidth(aurore::dp(PANE_W));
    if (this->coming) this->add_download(this->pane, *this->coming);
    else if (this->lines.empty()) this->add_console(this->pane);
    else this->add_lines(this->pane);
    for (aurore::View* view : this->pane->getChildren())
        if (auto* label = dynamic_cast<aurore::Label*>(view)) label->setMaxHeight(aurore::View::AUTO);
}

namespace
{
aurore::Box* pane_row(const std::string& name, const std::string& value, aurore::Label** said = nullptr)
{
    auto* row = new aurore::Box(aurore::Axis::ROW);
    row->setAlignItems(aurore::AlignItems::CENTER);
    row->setHeight(aurore::dp(LINE_H - 8));
    aurore::Label* left = scene_::words(name, 19, "cadran/text2");
    left->setGrow(1);
    left->setWidth(0);
    row->addView(left);
    aurore::Label* right = scene_::words(value, 19, "cadran/text", true);
    right->setShrink(0);
    right->setMarginLeft(aurore::dp(12));
    row->addView(right);
    if (said) *said = right;
    return row;
}

aurore::Label* pane_note(const std::string& text, const char* ink)
{
    aurore::Label* note = scene_::words(text, 17, ink);
    note->setShrinkToFit(false);
    note->setSingleLine(false);
    note->setMarginTop(aurore::dp(10));
    return note;
}
}   // namespace

// Its download, followed here: its state and how far, the bar, what is left, each of its packages.
void ShorePage::add_download(aurore::Box* box, const download::Group& group)
{
    auto* head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::CENTER);
    this->stage = scene_::words(" ", 25, "cadran/text", true);
    this->stage->setGrow(1);
    this->stage->setWidth(0);
    head->addView(this->stage);
    this->far = scene_::words(" ", 25, "cadran/text", true);
    this->far->setShrink(0);
    this->far->setMarginLeft(aurore::dp(12));
    head->addView(this->far);
    box->addView(head);
    this->room = new shore_parts::RoomBar();
    this->room->setMarginTop(aurore::dp(12));
    box->addView(this->room);
    this->pace = pane_note(" ", "cadran/text2");
    box->addView(this->pace);
    auto* list = new aurore::Box(aurore::Axis::COLUMN);
    list->setAlignItems(aurore::AlignItems::STRETCH);
    list->setMarginTop(aurore::dp(10));
    for (size_t n = 0; n < group.jobs.size() && n < LINES; n++) {
        const download::Job& job = download_flow::jobs()[group.jobs[n]];
        aurore::Label*       state = nullptr;
        list->addView(pane_row(this->short_name(job.label.empty() ? job.name : job.label), " ", &state));
        this->parts.push_back(state);
    }
    if (group.jobs.size() > LINES) {
        list->addView(pane_row(aurore::getStr("pulka/downloads/packages", group.jobs.size()), library_flow::size_text(group_progress::size_of(group))));
    }
    box->addView(list);
}

void ShorePage::show_download(const download::Group& group)
{
    if (!this->stage) return;
    group_progress::Progress progress = group_progress::of(group);
    const auto               place = group_progress::place_of(group);
    const std::string        word = group_progress::word(progress, group);
    ui::set_text(this->stage, word);
    if (!progress.said.empty() && progress.said.front() == word) progress.said.erase(progress.said.begin());   // said already
    ui::set_text(this->far, place ? line_text::rank(*place) : std::to_string(group_progress::percent(progress)) + " %");
    static_cast<shore_parts::RoomBar*>(this->room)->set(0, (float)progress.done);
    const std::string how = group_progress::line(progress);
    if (!how.empty()) ui::set_text(this->pace, how);
    this->pace->setThemeColor("textColor", progress.state == download::State::Running ? "cadran/text2" : group_progress::ink(progress));
    const download_flow::Live live = download_flow::live();
    for (size_t n = 0; n < this->parts.size() && n < group.jobs.size(); n++) {
        const download::Job& job = download_flow::jobs()[group.jobs[n]];
        const bool           runs = job.id == live.id && live.total;
        ui::set_text(this->parts[n], job.state == download::State::Done     ? "pulka/downloads/state_done"_i18n
                                     : runs                                 ? std::to_string(live.done * 100 / live.total) + " %"
                                     : job.state == download::State::Failed ? "pulka/shore/failed"_i18n
                                                                            : library_flow::size_text(job.size));
        this->parts[n]->setThemeColor("textColor", job.state == download::State::Done     ? "cadran/teal"
                                                   : job.state == download::State::Failed ? "cadran/coral"
                                                                                          : "cadran/text");
    }
}

void ShorePage::add_lines(aurore::Box* box)
{
    box->addView(scene_::words("pulka/shore/to_install"_i18n, 25, "cadran/text", true));
    auto* list = new aurore::Box(aurore::Axis::COLUMN);
    list->setAlignItems(aurore::AlignItems::STRETCH);
    list->setMargins(aurore::dp(10), aurore::dp(-10), aurore::dp(8), aurore::dp(-10));
    for (size_t i = 0; i < this->lines.size(); i++) {
        Line& line = this->lines[i];
        auto* row = new aurore::Box(aurore::Axis::ROW);
        row->setAlignItems(aurore::AlignItems::CENTER);
        row->setHeight(aurore::dp(LINE_H));
        row->setPaddingLeft(aurore::dp(10));
        row->setPaddingRight(aurore::dp(10));
        row->setHighlightCornerRadius(aurore::dp(12));
        auto* tick = new Tick();
        tick->setMarginRight(aurore::dp(14));
        line.mark = tick;
        row->addView(tick);
        aurore::Label* name = scene_::words(line.name, 20);
        name->setGrow(1);
        name->setWidth(0);
        row->addView(name);
        aurore::Label* size = scene_::words(library_flow::size_text(line.size), 19, "cadran/text2");
        size->setShrink(0);
        size->setMarginLeft(aurore::dp(12));
        row->addView(size);
        const bool chooses = this->lines.size() > 1;   // one line alone has nothing to choose
        ui::set_visible(tick, chooses);
        row->setFocusable(chooses);
        if (chooses) {
            const auto toggle = [this, i, tick](aurore::View*) {
                Line& one = this->lines[i];
                one.taken = !one.taken;
                klog::info("game", "A: line {} {}", i, one.taken ? "taken" : "left out");
                tick->set(one.taken);
                this->show_choice();
                this->wear();
                return true;
            };
            row->registerClickAction(toggle);
            row->addGestureRecognizer(new aurore::TapGestureRecognizer(row));
        }
        list->addView(row);
    }
    box->addView(list);
    auto* rule = new aurore::Rectangle();
    rule->setHeight(1);
    rule->setThemeColor("color", "cadran/line");
    rule->setMarginBottom(aurore::dp(10));
    box->addView(rule);
    box->addView(pane_row("pulka/shore/in_all"_i18n, "", &this->total));
    if (installed_flow::space().known) {
        this->room = new shore_parts::RoomBar();
        this->room->setMarginTop(aurore::dp(4));
        box->addView(this->room);
        this->left = pane_note("", "cadran/text2");
        box->addView(this->left);
    }
    // Why it cannot come now, else what may keep it from starting
    if (const std::string closed = game_answer::closed(this->game()); !closed.empty()) box->addView(pane_note(closed, "cadran/amber"));
    // A game to install where nothing patches the signature checks: said before
    else if (!this->page.lines.installed && sys_capable(SysCap_Installer) && patches::status(ui::patch_report()) == patches::Status::None)
        box->addView(pane_note("pulka/game/no_sigpatches"_i18n, "cadran/amber"));
}

void ShorePage::add_console(aurore::Box* box)
{
    box->addView(scene_::words(this->page.lines.installed ? "pulka/installed/summary"_i18n : "pulka/game/sources"_i18n, 25, "cadran/text", true));
    auto* list = new aurore::Box(aurore::Axis::COLUMN);
    list->setAlignItems(aurore::AlignItems::STRETCH);
    list->setMarginTop(aurore::dp(10));
    bool       same = false;
    const auto games = installed_flow::games();
    if (this->page.lines.installed && games) {
        for (const installed_flow::Game& g : *games) {
            if (g.game.id != this->page.title_id) continue;
            // As the game names it, when that is the newest the server has
            const library_flow::GameLines& l = this->page.lines;
            const bool                     named = l.latest_version && l.installed_version == l.latest_version && !l.latest_version_name.empty();
            if (const std::string version = named ? l.latest_version_name : installed_flow::version_text(g); !version.empty())
                list->addView(pane_row("pulka/game/installed"_i18n, version));
            if (this->page.lines.dlc_count)
                list->addView(pane_row("pulka/game/size_dlcs"_i18n, aurore::getStr("pulka/shore/some_of", this->page.lines.dlcs_installed, this->page.lines.dlc_count)));
            if (g.play_s) list->addView(pane_row("pulka/game/play_time"_i18n, installed_flow::play_text(g.play_s)));
            if (const std::string when = game_parts::since_text(g.last_played); !when.empty())
                list->addView(pane_row("pulka/game/last_played"_i18n, when));
            if (g.size) list->addView(pane_row("pulka/shore/takes"_i18n, library_flow::size_text(g.size)));
        }
    } else {
        const std::vector<library_flow::Source> sources = library_flow::sources(this->page.title_id);
        for (const library_flow::Source& source : sources) list->addView(pane_row(source.server, source.what));
        same = library_flow::same_file(sources);
    }
    box->addView(list);
    if (same) box->addView(pane_note("pulka/shore/same_file"_i18n, "cadran/teal"));
    if (!this->page.note.empty()) box->addView(pane_note(this->page.note, "cadran/text3"));
}

void ShorePage::add_buttons()
{
    this->buttons->reset();
    this->go = nullptr;
    aurore::Box*            first = nullptr;
    const game_stand::Known known = game_answer::known(this->game());
    const auto              play = [this]() { play_flow::play(this->page.title_id, this->page.name); };
    switch (game_stand::first(known)) {
        case game_stand::First::Follow: {
            const auto way = this->coming ? group_progress::way_on(*this->coming) : std::nullopt;
            const auto progress = this->coming ? group_progress::of(*this->coming) : group_progress::Progress{};
            const bool stopped = progress.state == download::State::Paused;
            klog::debug("game", "shore page: {}", stopped ? "paused" : progress.pausing ? "pausing" : "on its way");
            if (way) first = shore_parts::filled(way->id, way->icon, way->text, way->run);
            else
                first = shore_parts::filled("pause", stopped ? "refresh" : "pause",
                                            progress.pausing ? "pulka/downloads/state_pausing"_i18n
                                            : stopped        ? "pulka/downloads/resume"_i18n
                                                             : "pulka/downloads/pause"_i18n,
                                            [this, stopped, pausing = progress.pausing]() {
                    if (!this->coming || pausing) return;
                    klog::info("game", "its download {}", stopped ? "resumed" : "paused");
                    std::vector<std::string> ids;
                    for (const size_t i : this->coming->jobs)
                        if (download_flow::jobs()[i].state != download::State::Done) ids.push_back(download_flow::jobs()[i].id);
                    for (const std::string& id : ids) stopped ? download_flow::resume(id) : download_flow::pause(id);
                });
            if (progress.pausing) first->setAlpha(0.45f);
            break;
        }
        case game_stand::First::Get:
            first = shore_parts::filled("install", "download", " ", [this]() { this->install(); });
            for (aurore::View* part : first->getChildren())
                if (auto* label = dynamic_cast<aurore::Label*>(part)) this->go = label;
            break;
        case game_stand::First::Play: first = shore_parts::filled("play", "gamepad", "pulka/play/play"_i18n, play); break;
        case game_stand::First::Read:
            first = shore_parts::filled("whole", "info", "pulka/shore/whole"_i18n, [this]() { this->open_whole(); });
            break;
    }
    this->buttons->add(first);
    std::vector<aurore::View*> icons;
    if (first->getChildren().size() > 1) icons.push_back(first->getChildren().front());
    const auto second = [this, &icons](const char* id, const char* icon, const std::string& text, std::function<void()> run) {
        aurore::Box* box = scene_::button(id, icon, text, std::move(run));
        this->buttons->add(box);
        icons.push_back(box->getChildren().front());
    };
    if (this->coming)
        second("downloads", "download", "pulka/shore/in_downloads"_i18n, []() {
            aurore::Application::popActivity(aurore::TransitionAnimation::FADE, []() { ui::open_tab(tabs::downloads); });
        });
    if (game_stand::can_play(known) && game_stand::first(known) != game_stand::First::Play) second("play", "gamepad", "pulka/play/play"_i18n, play);
    if (game_stand::first(known) == game_stand::First::Play) second("whole", "info", "pulka/shore/page"_i18n, [this]() { this->open_whole(); });
    if (!this->page.lines.installed && this->page.title_id && !this->coming) {   // what comes is not wished for any more
        const auto   text = [id = this->page.title_id]() { return wishlist::has(id) ? "pulka/wishlist/remove"_i18n : "pulka/wishlist/add"_i18n; };
        const auto   said = std::make_shared<aurore::Label*>(nullptr);
        aurore::Box* wish = scene_::button("wish", "heart", text(), [this, text, said]() {
            klog::info("game", "wishlist toggled for {:016X}", this->page.title_id);
            wishlist::toggle(this->page.title_id, this->page.name);
            if (*said) ui::set_text(*said, text());
        });
        for (aurore::View* part : wish->getChildren())
            if (auto* label = dynamic_cast<aurore::Label*>(part)) {
                *said = label;
                label->setShrink(1);
                label->setShrinkToFit(true);
                label->setShrinkToFitMin(11);
            }
        this->buttons->add(wish);
        wish->setShrink(1);   // its words smaller rather than the row under the pane
        this->buttons->may_go({ wish->getChildren().front() });
    }
    if (!this->page.lines.more.empty()) {
        aurore::Box* more = scene_::button("more", "", "…", [this]() { this->open_more(); });
        for (aurore::View* part : more->getChildren()) part->setShrink(0);   // its dots, whatever the others say
        this->buttons->add(more);
    }
    this->buttons->may_go(icons);
    this->buttons->setLastFocusedView(first);
}

void ShorePage::show_choice()
{
    uint64_t size = 0;
    size_t   taken = 0;
    for (const Line& line : this->lines)
        if (line.taken) size += line.size, taken++;
    if (this->go) {
        const bool all = taken == this->lines.size() && this->lines.size() > 1;
        ui::set_text(this->go, !taken ? "pulka/shore/nothing"_i18n
                                      : aurore::getStr(all ? "pulka/shore/install_all" : "pulka/shore/install", library_flow::size_text(size)));
        this->go->getParent()->setAlpha(taken ? 1.0f : 0.45f);
    }
    if (this->total) ui::set_text(this->total, library_flow::size_text(size));
    const installed_flow::Space space = installed_flow::space();
    if (!this->left || !space.total) return;
    const uint64_t short_of = space_logic::shortfall(space.free, size);
    static_cast<shore_parts::RoomBar*>(this->room)->set((float)((double)(space.total - space.free) / (double)space.total), (float)((double)size / (double)space.total));
    ui::set_text(this->left, short_of ? aurore::getStr("pulka/shore/short_of", library_flow::size_text(short_of))
                                      : aurore::getStr("pulka/shore/left", library_flow::size_text(space.free - std::min(space.free, size))));
    this->left->setThemeColor("textColor", short_of ? "cadran/coral" : "cadran/text2");
}

void ShorePage::install()
{
    std::vector<size_t> items;
    for (const Line& line : this->lines)
        if (line.taken) items.insert(items.end(), line.items.begin(), line.items.end());
    klog::info("game", "install: {} item(s) of {:016X}", items.size(), this->page.title_id);
    if (!items.empty()) library_flow::take(*this->page.data, items, true);   // the button says it
}

void ShorePage::open_more()
{
    std::vector<ui::Choice> choices = this->page.lines.more;
    // As the whole page does: this one gone first, what they do may end the game it is about
    for (ui::Choice& choice : choices)
        choice.run = [run = choice.run]() {
            aurore::Application::popActivity(aurore::TransitionAnimation::FADE, [run]() {
                if (run) aurore::sync(run);
            });
        };
    safe_sheet::open(this->page.name, choices, this->page.lines.facts);
}

void ShorePage::open_whole()
{
    klog::info("game", "R: the whole page of {:016X}", this->page.title_id);
    GameActivity::show_whole(this->page);
}

// What is known of it under the shore, four facts at most.
void ShorePage::show_facts()
{
    this->facts->clearViews();
    const library::Facts f = nlib_flow::facts(this->page.title_id);
    const auto           add = [this](const std::string& what, const std::string& of) {
        if (what.empty()) return;
        auto* fact = new aurore::Box(aurore::Axis::COLUMN);
        fact->setShrink(1);
        for (aurore::Label* label : { scene_::words(what, 25, "cadran/text", true), scene_::words(of, 17, "cadran/text2") }) {
            label->setMaxHeight(aurore::View::AUTO);
            label->setMaxWidth(aurore::dp(270));
            if (fact->getChildren().size()) label->setMarginTop(aurore::dp(5));
            fact->addView(label);
        }
        this->facts->addView(fact);
    };
    bool players = false;
    if (const int score = game_parts::score_of(this->page.title_id, this->sheet, &players))
        add(aurore::getStr("pulka/game/critics_score", score), players ? "pulka/game/players_rating"_i18n : "pulka/game/critics"_i18n);
    if (f.release_date) add(std::to_string(f.release_date / 10000), f.publisher);
    std::string genres;
    int         shown = 0;
    for (const std::string& g : f.categories)
        if (g != "Other" && shown++ < 2) genres += (genres.empty() ? "" : ", ") + nlib_flow::genre_name(g);
    if (f.players) add(f.players == 1 ? "pulka/game/players_one"_i18n : aurore::getStr("pulka/game/players_many", f.players), genres);
    else if (!genres.empty()) add(genres, "");
    if (std::ranges::contains(f.languages, titledb::nlib_language(live_prefs::locale())))
        add("pulka/game/language_chip"_i18n, f.languages.size() > 1 ? aurore::getStr("pulka/shore/languages", f.languages.size()) : "");
    if (const std::string played = game_parts::played_text(this->page.title_id); !played.empty() && !this->lines.empty())
        add(played, "pulka/installed/summary"_i18n);
}

// Over a banner, the night; the pane keeps the theme's own.
void ShorePage::wear()
{
    const bool night = this->screen->scene().night();
    horizon_parts::wear_night(this->words, night);
    horizon_parts::wear_night(this->buttons, night);
    if (aurore::View* mark = this->screen->getView("cadran_mark"))
        for (aurore::View* bar = mark->getParent(); bar && bar != this->screen; bar = bar->getParent())
            if (bar->getParent() == this->screen) horizon_parts::wear_night(bar, night);
}
