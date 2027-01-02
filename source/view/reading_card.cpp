// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "view/reading_card.hpp"

#include <format>

#include <aurore/cadran/ui/cadran_kit.hpp>

#include "ui/ui.hpp"

using namespace aurore::literals;
namespace kit = cadran::kit;

namespace
{
constexpr float WIDTH = 360, BAR = 6;
}   // namespace

std::string reading_count(const library::ReadProgress& p)
{
    return aurore::getStr("pulka/reading/count", p.done, p.total);
}

std::string reading_share(const library::ReadProgress& p)
{
    return std::format("{} %", library::percent(p));
}

ReadingCard::ReadingCard() : Glass(aurore::Axis::COLUMN)
{
    this->setId("reading/card");
    this->setWidth(aurore::dp(WIDTH));
    this->setAlignItems(aurore::AlignItems::STRETCH);
    this->setPadding(aurore::dp(14), aurore::dp(20), aurore::dp(14), aurore::dp(20));
    auto* head = new aurore::Box(aurore::Axis::ROW);
    head->setAlignItems(aurore::AlignItems::CENTER);
    aurore::Label* title = kit::label("pulka/reading/title"_i18n, 18, "cadran/text");
    title->setSingleLine(true);
    title->setGrow(1);
    title->setShrink(1);
    head->addView(title);
    this->share = kit::label("", 18, "cadran/text");
    this->share->setSingleLine(true);
    this->share->setMarginLeft(aurore::dp(12));
    head->addView(this->share);
    this->addView(head);
    this->bar = new LoadingBar();
    this->bar->setHeight(aurore::dp(BAR));
    this->bar->setMarginTop(aurore::dp(10));
    this->bar->setMarginBottom(aurore::dp(10));
    this->addView(this->bar);
    this->detail = kit::label("", 16, "cadran/text2");
    this->detail->setSingleLine(true);
    this->addView(this->detail);
}

void ReadingCard::set(const library::ReadProgress& p)
{
    ui::set_text(this->share, reading_share(p));
    ui::set_text(this->detail, p.name.empty() ? reading_count(p) : reading_count(p) + " · " + p.name);
    this->bar->setProgress((float)library::percent(p) / 100);
}
