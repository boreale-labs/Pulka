// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "ui/keys.hpp"
#include "activity/tab_screen_activity.hpp"

#include "action/server_screen_flow.hpp"

#include <functional>
#include <utility>

#include "action/notices.hpp"
#include "activity/tabs.hpp"
#include "tab/about_tab.hpp"
#include "tab/catalogue_tab.hpp"
#include "tab/connections_tab.hpp"
#include "tab/downloads_tab.hpp"
#include "tab/home_tab.hpp"
#include "tab/library_tab.hpp"
#include "tab/preferences_tab.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "view/notice_bell.hpp"

using namespace aurore::literals;

namespace
{
aurore::View* make_tab(int position)
{
    switch (position) {
        case tabs::library: return new LibraryTab();
        case tabs::catalogue: return new CatalogueTab();
        case tabs::downloads: return new DownloadsTab();
        case tabs::connections: return new ConnectionsTab();
        case tabs::preferences: return new PreferencesTab();
        case tabs::about: return new AboutTab();
        default: return new HomeTab();
    }
}

aurore::AppletFrame* make_frame(int position)
{
    auto* frame = new aurore::AppletFrame(make_tab(position));
    frame->setTitle(TabScreenActivity::name_of(position));
    frame->setId("tab_screen");
    return frame;
}

bool preferences(aurore::View*)
{
    klog::info("ui", "-: opening Preferences");
    TabScreenActivity::open(tabs::preferences);
    return true;
}
}   // namespace

TabScreenActivity::TabScreenActivity(int position) : aurore::Activity(make_frame(position)), tab(position)
{
}

std::string TabScreenActivity::name_of(int position)
{
    return position == tabs::home ? "pulka/shore/discover"_i18n : aurore::getStr(std::string("pulka/tabs/") + tabs::name_of(position));
}

TabScreenActivity::~TabScreenActivity()
{
    klog::debug("ui", "tab screen '{}' closed", tabs::name_of(this->tab));
    notices::unlisten(this->notice_listener);
    if (aurore::getHintsOptionalOwner() == this->getContentView()) aurore::setHintsOptionalOwner(nullptr);
}

void TabScreenActivity::onContentAvailable()
{
    klog::debug("ui", "tab '{}' opened on its own screen", tabs::name_of(this->tab));
    aurore::View* content = this->getContentView();
    aurore::setHintsOptionalOwner(content);
    this->notice_listener = NoticeBell::attach(content);
    content->registerAction("pulka/tabs/preferences"_i18n, keys::PREFERENCES, preferences, this->tab == tabs::preferences);
#if !defined(__SWITCH__) && !defined(__EMSCRIPTEN__)
    content->registerAction(aurore::AuroreKeyCombination(aurore::AURORE_KBD_KEY_MINUS), preferences);
#endif
}

void TabScreenActivity::onResume()
{
    klog::verbose("ui", "tab screen '{}' resumed", tabs::name_of(this->tab));
    aurore::setHintsOptionalOwner(this->getContentView());
    ui::keep_focus(this);
    server_screen_flow::look();
}

void TabScreenActivity::focus_row(const std::string& row)
{
    if (row.empty()) return;
    aurore::View* view = this->getView(row);
    if (view && view->getVisibility() == aurore::Visibility::VISIBLE) aurore::Application::giveFocus(view);
    else klog::debug("ui", "tab screen '{}': no row '{}' to focus", tabs::name_of(this->tab), row);
}

void TabScreenActivity::back_to(aurore::Activity* screen, const std::function<void()>& next)
{
    if (ui::on_top(screen) || !aurore::Application::popActivity(aurore::TransitionAnimation::NONE, [screen, next]() { back_to(screen, next); }))
        next();
}

void TabScreenActivity::open(int position, const std::string& row)
{
    const auto& stack = aurore::Application::getActivitiesStack();
    for (size_t i = stack.size(); i-- > 0;) {
        auto* screen = dynamic_cast<TabScreenActivity*>(stack[i]);
        if (!screen) break;
        if (screen->tab != position) continue;
        klog::debug("ui", "tab screen '{}' is open already: back to it", tabs::name_of(position));
        back_to(screen, [screen, row]() { screen->focus_row(row); });
        return;
    }
    auto* screen = new TabScreenActivity(position);
    aurore::Application::pushActivity(screen);
    screen->focus_row(row);
}
