// nlib_flow — what Nlib API (titledb/nlib) knows of the games, when config
// nlib_api allows it. A game's details in the language Pulka speaks,
// asked off the UI thread and kept a week in cache_dir()/nlib/ (the ones past
// their week removed at start-up, util/cache_purge; what
// data_cleanup empties); a game it does not know is not asked again until
// Pulka starts again. Its banner and screenshots come through
// library_icons' picture().
//
// What they say beyond the text (publisher, developer, date, genres,
// players, languages, rating, demo, eShop id) is kept for good in
// data_dir()/nlib/facts.json (library/facts), gathered as the games show:
// a page opened, and the covers on screen (enrich(): one game at a time,
// those not known yet; a failure of the network stops the rest). The
// Catalogue and the Library sort and filter by it.
//
// details() and the facts: called on the UI thread.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "library/facts.hpp"
#include "titledb/nlib.hpp"

namespace nlib_flow
{

// The facts kept, read off the UI thread (at start-up).
void start();

// The details of the game `title_id` belongs to (its base game's):
// `done(details)` on the UI thread, nullptr when there are none (Nlib API
// off in the settings, out of reach, the game unknown to it).
void details(uint64_t title_id, std::function<void(std::shared_ptr<const titledb::Details>)> done);

// The facts kept so far.
const library::FactsBook& book();
// What is known of a game, field by field from the sources in the order the
// user set (library/info_order: Nlib API's kept facts, the servers' sheets),
// its publisher and date from the title database when neither says them.
library::Facts facts(uint64_t title_id);
// Whether Nlib API or a server says anything of it.
bool known(uint64_t title_id);
// Nlib API's name of it ("" when it was not read, or does not know it).
std::string name_of(uint64_t title_id);

// A server's own sheet of a game, when it says something beyond the name:
// `offered()` once those of a catalogue are all offered, in place of what
// that server said before. Several servers: field by field, in the servers'
// order. Held in memory: the catalogues give them again. UI thread.
void offer(uint64_t base_id, library::Facts facts);
void offered(const std::string& server_id);

// The sources or their order changed: the listeners told, and generation() moved
// on, for a list to know it must be made again. UI thread.
void     changed();
uint32_t generation();

// The games on screen: those not known yet asked of Nlib API, one after
// the other, in place of the ones asked before and not done.
void enrich(const std::vector<uint64_t>& title_ids);
// Whether a game's facts may still come: not known yet, nor a game Nlib
// API said it does not know (false too with nlib_api off).
bool waiting(uint64_t title_id);

// The eShop's genres Pulka has words for, as genre_name() turns Nlib
// API's into keys (pulka/genres/<one of them>).
constexpr const char* GENRES[] = {
    "action", "adventure", "arcade", "board_game", "communication", "education", "fighting", "first_person",
    "fitness", "lifestyle", "multiplayer", "music", "other", "party", "platformer", "practical", "puzzle",
    "racing", "rpg", "role_playing", "shooter", "simulation", "sports", "strategy", "study", "training",
    "utility", "video"
};

// A genre (Nlib API's English word) in the language Pulka speaks
// ("Role-Playing" -> pulka/genres/role_playing), the word itself when
// it has none.
std::string genre_name(const std::string& genre);

// A theme (IGDB's English word, as Atlas has it) the same way ("Open world"
// -> pulka/themes/open_world). IGDB has the few of THEMES.
constexpr const char* THEMES[] = {
    "action", "fantasy", "science_fiction", "horror", "thriller", "survival", "historical", "stealth", "comedy", "business", "drama",
    "non_fiction", "sandbox", "educational", "kids", "open_world", "warfare", "party", "erotic", "mystery", "romance", "4x",
};
std::string theme_name(const std::string& theme);

// Told on the UI thread when facts came (a few at a time); an id for
// unlisten().
int  listen(std::function<void()> changed);
void unlisten(int id);

}   // namespace nlib_flow
