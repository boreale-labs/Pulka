// MainActivity — root screen: a TabFrame (sidebar of tabs) described in
// resources/xml/activity/main.xml. The tabs live in source/tab/. Under the
// "horizon" look, three places on a shore instead (activity/shore_home), and
// the tabs each on a screen of their own.
// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>

#include <aurore.hpp>

namespace horizon_home
{
class HorizonHome;
}

class ReadingWatch;

class MainActivity : public aurore::Activity
{
  public:
    // activity/main.xml, or the places on the shore.
    aurore::View* createContentView() override;

    void onContentAvailable() override;
    void onResume() override;

    ~MainActivity() override;

    // "Pulka", and the header's pill again (read-only says so on every
    // tab).
    void update_title();

    // Shows tab `position` (tabs.hpp) and focuses its content: the view
    // with id `row` when given and shown, else its first one.
    void open_tab(int position, const std::string& row = "");

    // Preferences › Sidebar: shows or hides the sidebar's tabs as
    // config hidden_tabs says, at once; nothing when no main screen is open.
    static void apply_hidden_tabs();

  private:
    horizon_home::HorizonHome* shore = nullptr;   // the content under the horizon look
    // The notification bell: Y opens its list, the footer says how many
    // entries are to do.
    int  notice_listener = 0;
    // The servers' messages (action/server_messages_flow): a look at what may come
    // over this screen, each minute it is in use.
    aurore::RepeatingTimer minute_timer;
    std::shared_ptr<ReadingWatch> reading;   // the first read of the games, said while it goes
    void renew(int frames);   // made again, for the tabs hidden or shown in Preferences

    std::shared_ptr<bool>  alive = std::make_shared<bool>(true);
    // Home's badge and the bell's entries, from action/insights.
    int  insights_listener = 0;
    void update_insights();
    // Home's badge: the games with something to get and the homebrew with an update.
    void update_home_badge();
    void show_tabs();        // the sidebar as it starts
    void start_on(int position);
};
