// The parts a game's sheet is made of (GameActivity): the banner, the chips
// and cards, the facts' rows, the full-screen screenshot, and the few words
// they are given (language, date, eShop address).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "action/library_icons.hpp"
#include "library/catalog.hpp"
#include "library/release_dates.hpp"
#include <aurore.hpp>
#include <aurore/cadran/ui/guarded.hpp>
#include <aurore/cadran/ui/ui.hpp>

namespace game_parts
{

constexpr int SHOT_W = 320, SHOT_H = 180;   // a screenshot's tile

// The banner: its picture, its lower part fading into the page for the
// head laid over it to read on any picture.
class Banner : public aurore::Image
{
  public:
    Banner();
    void draw(NVGcontext* vg, float x, float y, float width, float height, aurore::Style style,
              aurore::FrameContext* ctx) override;
};

// `text` on `lines` lines of `width` at most (in pixels), the rest cut after a word: a label with
// more lines than its room shows only one. `smallest`: the size of the letters it may go down to first
// (0: its own only), since the end of a name is what tells the games of a series apart.
void set_lines(aurore::Label* label, const std::string& text, float width, int lines, float smallest = 0);

// A chip: its mark and its text, on a tint of its ink.
aurore::Box* chip(const std::string& text, const char* icon_name, const char* ink, const char* tint);

// A caption over a row of chips (languages, age ratings); the `on` ones
// stand out.
struct Pill
{
    std::string text;
    bool        on = false;
};
aurore::Box* chip_block(const std::string& name, const std::vector<Pill>& pills, const char* ink, const char* tint);

// How good a score (0-100) is, as the ink and the tint of its chip or tile:
// teal from 75, amber from 50, coral below.
const char* score_ink(int score);
const char* score_tint(int score);

// A tile of a score: its value big in the display face, its caption, and a
// line under it (how many gave it, nothing when none).
aurore::Box* score_tile(const std::string& value, const std::string& caption, const std::string& sub, const char* ink,
                        const char* tint);

// The space a game takes: a bar of its parts side by side in a track as long
// as the free space (or the parts, when they are longer), a legend of the
// parts and the `caption` under it, in the `caption_ink`.
struct Part
{
    std::string label;
    uint64_t    bytes = 0;
    const char* ink = "cadran/teal";
};
aurore::Box* size_bar(const std::vector<Part>& parts, uint64_t free_bytes, const std::string& caption, const char* caption_ink);

// Where the console stands on a tab's items: a mark in a round of its tint,
// a line in the display face, a line under it.
aurore::Box* status_card(const std::string& title, const std::string& line, const char* icon_name, const char* ink,
                         const char* tint);

// A row of a card of facts: its name, its value (nothing when it has none:
// the row is not made, nullptr).
aurore::DetailCell* fact(aurore::Box* card, const std::string& name, const std::string& value);

// A game's language in the language Pulka speaks ("ko" -> "coréen"),
// Nlib API's code itself for one Pulka has no word for.
std::string language_name(const std::string& code);

// "3 March 2017", in the language's order.
std::string date_text(uint32_t ymd);

// "Today", "Yesterday", "3 days ago" for a moment (POSIX) within a month, its
// date beyond; "" when it has none.
std::string since_text(uint64_t when);
// The same for a day (YYYYMMDD); "" when 0.
std::string since_day(uint32_t ymd);
// The same for the day a game came on a server (insights::first_seen).
std::string added_text(uint32_t ymd);

constexpr uint64_t PLAYERS_TRUSTED = 20;   // IGDB ratings below which the players' rating is not shown

// How long the console played it ("12 h played"), "" when never.
std::string played_text(uint64_t title_id);

// The one score worth a chip: the critics' when there is one, else the
// players' (IGDB, from enough of them), else Steam's share of positive
// reviews. 0 when none.
int score_of(uint64_t title_id);
// The same for a game's page: its server's sheet's first, the critics before the players.
// `players`: whether players gave it.
int score_of(uint64_t title_id, const library::Sheet& sheet, bool* players = nullptr);

// A link for a phone: its QR code in a window, only ever on demand and as the server gave it.
void show_link(const std::string& title, const std::string& url);

// Who a text comes from, under it ("Source: Wikipedia · CC BY-SA 4.0 · en.wikipedia.org/…"), "" without one.
std::string credit_line(const library::Sheet& sheet, std::string_view about);

// The game's wide picture, 854 x 480 at most: its server's own (`server_url`,
// "" none), else Nlib API's, else IGDB's by Atlas' name for it. `done` on the UI
// thread, with nullptr when there is none.
void banner_of(uint64_t base_id, const std::string& server_url, const library_icons::Done& done);

// Its eShop page: ec.nintendo.com sends a phone to the shop of the country
// Pulka's language is spoken in.
std::string eshop_url(uint64_t nsu_id);

// When a game comes out and its eShop page (Atlas' dates.json), in the region of Pulka's language.
std::optional<library::Release> release_of(uint64_t base_id);
// Its day ("12 November 2026"; `brief`: the month cut short) or the period announced ("March 2027", "2027"),
// "" when neither is known.
std::string release_period(const library::Release& release, bool brief = false);

// One screenshot on the whole screen, black around it: ◀ ▶ the others, B
// back to the page.
class ShotActivity : public aurore::Activity
{
  public:
    // A game's, from Nlib API; or the pictures at these addresses. `first`: from 1.
    ShotActivity(uint64_t base_id, int shots, int first);
    ShotActivity(std::vector<std::string> addresses, int first) : urls(std::move(addresses)), count((int)urls.size()), at(first) {}
    ~ShotActivity() override;

    aurore::View* createContentView() override;

  private:
    std::vector<std::string> urls;
    int            count, at;
    aurore::Image* image = nullptr;
    aurore::Label* counter = nullptr;
    ui::Alive      alive = ui::make_alive();

    void load();
};

}   // namespace game_parts
