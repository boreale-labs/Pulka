// about — what a game's page says of it, from Nlib API and the servers' sheet,
// each field from the first of the two that has it in the user's order
// (library/info_order).
//
// Plain C++ for the host tests (tests/info_order).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <vector>

#include "library/catalog.hpp"
#include "library/info_order.hpp"

namespace library
{

// What Nlib API says (empty: nothing, or not read).
struct Told
{
    std::string              intro, description;
    std::vector<std::string> screenshots;
};

struct About
{
    std::string              intro, description;
    std::string              summary;   // the server's credited text, when Nlib API's introduction took its place
    std::vector<std::string> screenshots;
    // Whether each is the server's (and so shows who it comes from).
    bool intro_served = false, description_served = false, screenshots_served = false;
};

About about_of(const Told& nlib, const Sheet& sheet, const info_order::Prefs& prefs);

}   // namespace library
