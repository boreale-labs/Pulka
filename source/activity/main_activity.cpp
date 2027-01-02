// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "bl_app.h"
#include "ui/keys.hpp"
#include "activity/main_activity.hpp"

#include "util/paths.hpp"
#include "action/shared_bell_logic.hpp"
#include "action/direct_flow.hpp"
#include "action/changes_flow.hpp"
#include "core/capabilities.h"
#include "action/download_flow.hpp"
#include "action/agent_setup.hpp"
#include "action/link_flow.hpp"
#include "action/homebrew_flow.hpp"
#include "action/peer_flow.hpp"
#include "action/insights.hpp"
#include "action/local_saves_flow.hpp"
#include "action/installed_flow.hpp"
#include "action/newer_files.hpp"
#include "action/notices.hpp"
#include "action/registry_flow.hpp"
#include "action/nlib_flow.hpp"
#include "action/popular_flow.hpp"
#include "action/rollback_flow.hpp"
#include "action/titledb_flow.hpp"
#include <algorithm>

#include <aurore/cadran/ui/cadran_frame.hpp>
#include <aurore/cadran/ui/horizon.hpp>
#include <aurore/cadran/view/tab_badge.hpp>

#include "action/companion_flow.hpp"
#include "action/maintenance_flow.hpp"
#include "action/sent_games_flow.hpp"
#include "action/server_messages_flow.hpp"
#include "action/server_screen_flow.hpp"
#include "action/server_sharing_flow.hpp"
#include "action/start_path.hpp"
#include "action/support_flow.hpp"
#include "action/update_flow.hpp"
#include "action/not_interested.hpp"
#include "action/compress_flow.hpp"
#include "action/rebuilt.hpp"
#include "action/sidebar_logic.hpp"
#include "action/wish_sync_flow.hpp"
#include "action/wishlist.hpp"
#include "activity/insight_notices.hpp"
#include "activity/look_activity.hpp"
#include "activity/maintenance_sheet.hpp"
#include "activity/message_links.hpp"
#include "activity/reading_activity.hpp"
#include "activity/sent_games_activity.hpp"
#include "activity/shore_home.hpp"
#include "activity/tab_screen_activity.hpp"
#include "activity/tabs.hpp"
#include "activity/whats_new_activity.hpp"
#include "activity/wishes_activity.hpp"
#include "app.hpp"
#include "lantern_app/peers.hpp"
#include "lantern_app/without_server.hpp"
#include "tab/tab_base.hpp"
#include "ui/ui.hpp"
#include "util/appearance.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/look_extra.hpp"
#include "util/look_palette.hpp"
#include "view/notice_bell.hpp"

using namespace aurore::literals;

namespace
{
constexpr int            LEAVING_FRAMES = 120;   // more than a screen takes to fade away
MainActivity*            s_live = nullptr;   // the main screen on show, for apply_hidden_tabs()
std::vector<std::string> s_revealed;         // hidden tabs a link opened: shown until the next change of the setting

// The id (config::HIDEABLE_TABS) of the sidebar's tab at `position` (tabs.hpp); "" for a tab that cannot be hidden.
std::string tab_id_at(int position)
{
    int n = 0;
    for (const char* t : config::HIDEABLE_TABS) {
        if (tabs::hideable(n++) == position) return t;
    }
    return "";
}

// Shows or hides the sidebar's lines as Preferences › Sidebar says
// (config hidden_tabs, minus the ones a link opened), a separator only while a
// tab on each side stays. Items keep their positions (tabs.hpp): nothing is removed.
void apply_hidden(aurore::View* tab_frame)
{
    auto* sidebar = tab_frame ? dynamic_cast<aurore::Sidebar*>(tab_frame->getView("aurore/tab_frame/sidebar")) : nullptr;
    aurore::SidebarItem* first = sidebar ? sidebar->getItem(0) : nullptr;
    aurore::Box* list = first ? first->getParent() : nullptr;
    if (!list) {
        klog::warn("ui", "sidebar: no list to hide tabs in");
        return;
    }
    const auto& children = list->getChildren();
    std::vector<sidebar_logic::Entry> entries;
    std::vector<std::string>          ids;
    int position = 0;
    for (aurore::View* v : children) {
        const bool item = dynamic_cast<aurore::SidebarItem*>(v) != nullptr;
        const std::string id = item ? tab_id_at(position) : "";
        const bool hidden = !id.empty() && sidebar_logic::is_hidden(config::get().hidden_tabs, id) && !sidebar_logic::is_hidden(s_revealed, id);
        entries.push_back({ !item, !hidden });
        ids.push_back(item ? (id.empty() ? "tab " + std::to_string(position) : id) : "separator");
        position++;
    }
    const std::vector<bool> shown = sidebar_logic::layout(entries);
    int hidden_count = 0;
    for (size_t i = 0; i < children.size(); i++) {
        const bool was = children[i]->getVisibility() == aurore::Visibility::VISIBLE;
        children[i]->setVisibility(shown[i] ? aurore::Visibility::VISIBLE : aurore::Visibility::GONE);
        if (!shown[i]) hidden_count++;
        if (was != shown[i]) klog::verbose("ui", "sidebar: line {} ({}) {}", i, ids[i], shown[i] ? "shown" : "hidden");
    }
    list->invalidate();
    klog::debug("ui", "sidebar: {} of {} lines hidden (config: {}, opened by a link: {})", hidden_count, children.size(),
                config::get().hidden_tabs.size(), s_revealed.size());
}

// A tab a link or the bell opens while it is hidden: shown until the setting
// changes, rather than a link that goes nowhere.
void reveal_if_hidden(aurore::View* tab_frame, int position)
{
    const std::string id = tab_id_at(position);
    if (id.empty() || !sidebar_logic::is_hidden(config::get().hidden_tabs, id) || sidebar_logic::is_hidden(s_revealed, id)) return;
    klog::info("ui", "sidebar: '{}' is hidden, shown for this start since something opens it", id);
    s_revealed.push_back(id);
    apply_hidden(tab_frame);
}

// The picture of Home in a look, for its card (tools/look_previews.py makes them).
std::string look_picture(const std::string& look, const std::string& palette, bool dark)
{
    const bool plain = look == appearance::BOREALE && palette != look_palette::LANDSCAPE;
    return "img/looks/" + look + (plain ? "_plain" : "") + (dark ? "_dark" : "_light") + ".jpg";
}

// Whether the looks are still to be offered: a new install, or settings from
// before Pulka asked. Not when the answer could not be kept.
bool look_to_choose()
{
    if (config::loaded() == config::Loaded::Stuck || config::loaded() == config::Loaded::Newer) return false;
    return look_extra::ask(config::get().look) != look_extra::Ask::NO;
}

// A new install: the look. Settings from before: what's new when the version
// changed, then the look. Not when another homebrew opened Pulka somewhere: at
// the next start. Without a look to choose, "What's new" comes later
// (support_flow::at_start).
void open_start_path()
{
    if (!look_to_choose() || !app::open_route().empty()) return;
    if (!ui::claim_start_screen("the choice of a look")) return;
    std::vector<start_path::Step> path;
    if (support_flow::take_whats_new()) path.push_back({ "what's new", "kit/notices/whats_new", []() { return new WhatsNewActivity(); } });
    path.push_back({ "look", "kit/prefs/appearance", []() { return new LookActivity(look_picture); } });
    aurore::sync([path]() { start_path::run(path); });
}
}   // namespace

void MainActivity::apply_hidden_tabs()
{
    if (!s_live) {
        klog::debug("ui", "sidebar: no main screen to apply the hidden tabs to");
        return;
    }
    s_revealed.clear();
    klog::info("ui", "sidebar: {} hidden tab(s)", config::get().hidden_tabs.size());
    if (s_live->shore) return;   // made again once it is back on top (onResume)
    apply_hidden(s_live->getView("main_tabs"));
}

aurore::View* MainActivity::createContentView()
{
    if (!cadran::horizon::wanted()) return aurore::View::createFromXMLResource("activity/main.xml");
    this->shore = shore_home::make([this](bool first) {   // B quits from Home, goes back to it from elsewhere
        this->getContentView()->updateActionHint(aurore::BUTTON_B, aurore::getStr(first ? "hints/exit" : "hints/back"));
        aurore::Application::getGlobalHintsUpdateEvent()->fire();
    });
    return this->shore;
}

void MainActivity::show_tabs()
{
    apply_hidden(this->getView("main_tabs"));
    // The frame after the design boards.
    cadran::style_frame(dynamic_cast<aurore::AppletFrame*>(this->getContentView()), this->getView("main_tabs"));
}

void MainActivity::onContentAvailable()
{
    // For the desktop smoke test: the start screens lead here.
    aurore::Logger::info("main screen opened");
    klog::info("ui", "main screen opened, start tab \"{}\", route \"{}\"", config::get().start_tab, app::open_route());
    titledb_flow::start();
    nlib_flow::start();
    popular_flow::start();
    changes_flow::start();
    wishlist::start();
    wish_sync_flow::load();   // the names a server gives to what is wished for
    not_interested::start();
    rebuilt::start();
    if (sys_capable(SysCap_Compression)) compress_flow::recover_at_start();
    download_flow::init();
    agent_setup::install();   // boreale-kit's Components screen: the agent and where it is carried, the probe
    link_flow::start();   // the state to Home Assistant, through the agent when one runs
    peer_flow::apply();   // serves the homebrew files to the network, and gives the installed games, when its user turned that on
    lantern_app::let_nearby(config::get().take_nearby, lantern_app::peers_of);
    direct_flow::apply();
    this->update_title();
    s_live = this;
    s_revealed.clear();
    if (!this->shore) this->show_tabs();

    // B on the sidebar quits (the tabs themselves send B back to the sidebar),
    // but only when pressed twice within 2 s: one stray B never closes the app.
    this->getContentView()->registerAction("hints/exit"_i18n, aurore::BUTTON_B, [this](aurore::View*) {
        // From another place of the shore, back to Home first
        if (this->shore && this->shore->place_shown() != shore_home::PLAY) return this->shore->show_place(shore_home::PLAY);
        static aurore::Time last_press = 0;
        const aurore::Time now = aurore::getCPUTimeUsec();
        // Downloads that stop with Pulka: said, and the time to read it
        const bool downloads = std::ranges::any_of(download_flow::jobs(), [](const download::Job& j) {
            return j.state == download::State::Running || j.state == download::State::Waiting;
        });
        if (last_press && now - last_press < (downloads ? 4000000 : 2000000)) {
            last_press = 0;
            klog::info("ui", "B pressed twice: quitting");
            aurore::Application::quit();
            return true;
        }
        last_press = now;
        klog::debug("ui", "B pressed once on the sidebar: asking to confirm quit, downloads going on {}", downloads);
        ui::notify(downloads ? "pulka/hints/exit_downloads"_i18n : "pulka/hints/exit_again"_i18n);
        return true;
    });

    // Y: the notification bell's list, from any tab, its count in the
    // footer. A tab with its own Ⓨ shows that one instead (the focused
    // view's wins). And the tabs' badges (notices::Setup::tabs, main.cpp).
    this->notice_listener = NoticeBell::attach(this->getContentView());

    // What Pulka makes of the console and its servers: the bell's
    // entries, and Home's entry of the sidebar counting the games with
    // something to get.
    this->insights_listener = insights::listen([this]() { this->update_insights(); });
    insights::start();
    local_saves_flow::recover_at_start();   // a save restore that was cut: the copy made before it, offered back
    local_saves_flow::at_start();   // when Preferences asks: the saves copied to the SD card
    homebrew_flow::on_change([this]() { this->update_home_badge(); });
    homebrew_flow::preload();

    // −: Preferences. Left out of the footer first when a screen's own keys
    // need its room (Aurore, patch 0020).
    aurore::setHintsOptionalOwner(this->getContentView());
    const auto preferences = [](aurore::View*) {
        klog::info("ui", "-: opening Preferences");
        ui::open_tab(tabs::preferences);
        return true;
    };
    this->getContentView()->registerAction("pulka/tabs/preferences"_i18n, keys::PREFERENCES, preferences);
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    // The desktop build: the keyboard has no −, so the minus key (smoke test).
    this->getContentView()->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_MINUS), preferences);
#endif

    // Preferences › At start-up: that tab rather than the library; the one
    // another Boréale homebrew's bell opened Pulka at, if any.
    int position = -1;
    if (!app::open_route().empty()) {
        position = tabs::position_of("tab/" + app::open_route());
    } else {
        // A hidden tab never starts the app, unless another homebrew's bell asked for it.
        const std::string start_tab = sidebar_logic::start_tab(tabs::SIDEBAR, config::get().start_tab, config::get().hidden_tabs);
        int start = 0;
        for (const char* t : config::START_TABS) {
            if (start_tab == t) break;
            start++;
        }
        if (start > 0 && start < (int)(sizeof(config::START_TABS) / sizeof(config::START_TABS[0]))) position = tabs::of(start);
    }
    klog::debug("ui", "start tab position {}", position);
    if (position > 0) this->start_on(position);
    // What the other Boréale homebrews read of Pulka: its entry in their
    // registry and its bell, once per start (then at each change of the bell).
    newer_files::notify();   // files a newer Pulka wrote, left as they are
    // Then link.conf's password, sealed or in clear, as the homebrews and the agent can read it (the kit's rule).
    registry_flow::start(app::build(BL_APP_VERSION_MAX), config::get().link_publish ? 1 : 0);
    notices::publish();

    // The look, still to be chosen; a newer version (daily when opted in, and
    // while one is known and not installed: its screen); a build gone back
    // from; then, with nothing else in front, "What's new" after an update,
    // else the monthly "Support Pulka" reminder.
    open_start_path();
    update_flow::at_start(this);
    rollback_flow::note_went_back();
    support_flow::at_start(this);
    // Then what the servers have to say, once they answered and this screen is free.
    server_sharing_flow::start(this);   // first: its question is asked once, their messages stay
    message_links::start();
    maintenance_flow::start({ .servers = lantern_kit::load_servers,
                              .see_label = "pulka/shore/see"_i18n,
                              .see = [](const lantern_kit::Server& server) { maintenance_sheet::open(server); } });
    // The other servers that one of the player's names: added, its games join the others at once
    companion_flow::start({ .changed = ui::guarded(this->alive, [this]() {
        download_flow::sources_changed();
        insights::refresh();
        if (this->shore) this->shore->refresh();
        ui::refresh_shown_tab();
    }) });
    sent_games_flow::start([]() { SentGamesActivity::open(); });
    wish_sync_flow::start([]() { WishesActivity::open(); });
    this->reading = std::make_shared<ReadingWatch>(this);
    this->minute_timer.setPeriod(60000);
    this->minute_timer.setCallback([this]() {
        if (!app::in_focus() || !ui::on_top(this)) return;
        maintenance_flow::tick();
        companion_flow::tick();
        server_messages_flow::tick();
        server_sharing_flow::tick();
        sent_games_flow::tick();
        wish_sync_flow::tick();
    });
    this->minute_timer.start();
}

void MainActivity::start_on(int position)
{
    aurore::sync([this, position]() {
        if (!ui::on_top(this)) return;
        if (this->shore) return this->open_tab(position);
        auto* frame = dynamic_cast<aurore::TabFrame*>(this->getView("main_tabs"));
        if (!frame) return;
        reveal_if_hidden(frame, position);
        frame->focusTab(position);
    });
}

MainActivity::~MainActivity()
{
    klog::debug("ui", "main screen closed");
    if (s_live == this) s_live = nullptr;
    notices::unlisten(this->notice_listener);
    insights::unlisten(this->insights_listener);
    homebrew_flow::on_change(nullptr);
    if (aurore::getHintsOptionalOwner() == this->getContentView()) aurore::setHintsOptionalOwner(nullptr);
}

void MainActivity::update_insights()
{
    const auto snap = insights::now();
    klog::debug("ui", "insights changed: to-get {}, homebrew updates {}", snap->to_get_games, homebrew_flow::updates_count());
    insight_notices::publish(*snap);
    this->update_home_badge();
}

// Home's badge: the console's games with something to get, and the server's
// homebrew with an update.
void MainActivity::update_home_badge()
{
    if (this->shore) return this->shore->refresh();   // it says what there is to get
    auto* frame   = this->getView("main_tabs");
    auto* sidebar = frame ? dynamic_cast<aurore::Sidebar*>(frame->getView("aurore/tab_frame/sidebar")) : nullptr;
    if (!sidebar) return;
    if (TabBadge* badge = TabBadge::of(sidebar->getItem(tabs::home)))
        badge->set_count((int)(insights::now()->to_get_games + homebrew_flow::updates_count()));
}

void MainActivity::open_tab(int position, const std::string& row)
{
    if (this->shore) {
        const std::string place = shore_home::place_of(position, row);
        klog::info("ui", "opening tab {} row \"{}\", place '{}'", position, row, place);
        aurore::sync([this, position, row, place]() {
            if (place.empty()) return TabScreenActivity::open(position, row);
            // A place is on this screen: nothing stays over it. It may be the one shown, what it keeps chosen elsewhere
            TabScreenActivity::back_to(this, [this, position, place]() {
                if (this->shore->show_place(place)) this->shore->refresh();
                else TabScreenActivity::open(position);   // hidden: on a screen of its own
            });
        });
        return;
    }
    auto* frame = dynamic_cast<aurore::TabFrame*>(this->getView("main_tabs"));
    if (!frame) return;
    klog::info("ui", "opening tab {} row \"{}\"", position, row);
    aurore::sync([frame, position, row]() {
        reveal_if_hidden(frame, position);
        frame->focusTab(position);   // replaces the tab content
        const auto& children = frame->getChildren();
        if (children.size() < 2) return;
        aurore::View* focus = children.back();
        if (aurore::View* cell = row.empty() ? nullptr : focus->getView(row))
            if (cell->getVisibility() == aurore::Visibility::VISIBLE) focus = cell;
        aurore::Application::giveFocus(focus);
    });
}

void MainActivity::update_title()
{
    auto* frame = dynamic_cast<aurore::AppletFrame*>(this->getContentView());
    if (!frame) return;
    frame->setTitle("pulka/title"_i18n);
    // The header's pill says when the app is read-only, on every screen.
    cadran::refresh_pill();
}

// The main screen made again with the places of the settings, once the screen that came over it is off the stack:
// it fades away for a few frames after onResume. Another one opened meanwhile: at the next onResume.
void MainActivity::renew(int frames)
{
    aurore::sync([held = std::weak_ptr<bool>(this->alive), this, frames]() {
        if (held.expired() || !shore_home::outdated()) return;
        if (!ui::on_top(this)) {
            if (frames > 0) this->renew(frames - 1);
            return;
        }
        const int tab = shore_home::tab_of(this->shore->place_shown());
        klog::info("ui", "the places changed: the main screen made again, on tab {}", tab);
        aurore::Application::popActivity(aurore::TransitionAnimation::NONE, [tab]() { ui::hooks::get().push_main(tab, ""); });
    });
}

// Back from a dialog or a screen: a tab may have hidden the view that opened
// it meanwhile.
void MainActivity::onResume()
{
    klog::debug("ui", "main screen resumed");
    ui::keep_focus(this);
    server_screen_flow::look();   // a server changed on its screen: read again below
    if (this->shore) {
        // A tab hidden or shown again in Preferences: the places at the top follow, on a screen made again
        if (shore_home::outdated()) {
            this->renew(LEAVING_FRAMES);
            return;
        }
        this->shore->refresh();
        // The console's games may have changed meanwhile: an install, a deletion, a game played
        installed_flow::read([](const std::shared_ptr<const std::vector<installed_flow::Game>>&) { insights::refresh(); });
    }
    // Once the focus is back here, and what came over it gone.
    aurore::sync([held = std::weak_ptr<bool>(this->alive)]() {
        if (held.expired()) return;
        maintenance_flow::tick();
        companion_flow::tick();
        server_messages_flow::tick();
        server_sharing_flow::tick();
        sent_games_flow::tick();
        wish_sync_flow::tick();
    });
}
