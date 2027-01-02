// reading_activity — the first read of the console's games on screen (library/read_progress).
// ReadingActivity, the whole screen of a first start, while next to nothing is known of the games:
// the loading screen's look, the covers as they are read, the share, the game being read and how many are done; A goes on to
// Pulka while the read goes on, and the screen leaves by itself at its end. ReadingWatch, the main
// screen's: opens that screen once a run when it is called for, else shows view/reading_card in
// the corner until the read ends.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <memory>

#include <aurore.hpp>
#include <aurore/cadran/view/loading_bar.hpp>

#include "library/read_progress.hpp"
#include "view/horizon_scene.hpp"
#include "view/reading_covers.hpp"

class ReadingCard;

class ReadingActivity : public aurore::Activity
{
  public:
    CONTENT_FROM_XML_RES("activity/reading.xml");
    ~ReadingActivity() override;

    void onContentAvailable() override;

  private:
    void take_theme();
    void tick();
    void leave(const char* why);

    horizon_scene::Hills*  shore = nullptr;
    aurore::RepeatingTimer timer;
    int                    ticks = 0;
    int                    whole = 0;   // ticks since the read ended
    bool                   leaving = false;
    aurore::Event<aurore::ThemeVariant>::Subscription theme_changed;
    bool                   following = false;

    AURORE_BIND(aurore::Box, root, "reading_root");
    AURORE_BIND(ReadingCovers, covers, "reading_covers");
    AURORE_BIND(aurore::Label, title, "reading_title");
    AURORE_BIND(aurore::Label, name, "reading_name");
    AURORE_BIND(aurore::Label, count, "reading_count");
    AURORE_BIND(LoadingBar, bar, "reading_bar");
};

class ReadingWatch
{
  public:
    // `screen`: the main one, which holds the watch.
    explicit ReadingWatch(aurore::Activity* screen);
    ~ReadingWatch();

  private:
    void tick();

    aurore::Activity*      main;
    ReadingCard*           card = nullptr;   // the main screen's view
    library::ReadShown     shown = library::ReadShown::NOTHING;
    aurore::RepeatingTimer timer;
    std::shared_ptr<bool>  alive = std::make_shared<bool>(true);
};
