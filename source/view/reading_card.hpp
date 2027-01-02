// reading_card — the first read of the console's games, said in a corner of the main screen while
// Pulka is used: the share, a bar, how many of them and the one being read (library/read_progress).
// It takes no focus and no touch. Once the read is over, it is hidden.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

#include <aurore.hpp>
#include <aurore/cadran/view/loading_bar.hpp>

#include "library/read_progress.hpp"
#include "view/horizon_parts.hpp"

// "120 of 280"
std::string reading_count(const library::ReadProgress& p);
// "42 %"
std::string reading_share(const library::ReadProgress& p);
// How long is left, in words: nothing when it is not known, or about to end.
std::string reading_left(const library::ReadProgress& p);

class ReadingCard : public horizon_parts::Glass
{
  public:
    ReadingCard();
    void set(const library::ReadProgress& p);

  private:
    aurore::Label* share  = nullptr;
    LoadingBar*    bar    = nullptr;
    aurore::Label* detail = nullptr;
};
