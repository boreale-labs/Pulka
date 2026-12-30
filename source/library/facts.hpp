// facts — what is known of a game beyond what its catalogue says, gathered
// as the games show (Nlib API's details: action/nlib_flow) and kept on the
// SD card: its publisher and developer, its date, its genres, how many play
// it, its languages, its age rating, whether it is a demo, its eShop id;
// its name, for a game known only by its title id. The
// pages show them; the Catalogue and the Library sort and filter by them.
//
// Plain C++ for the host tests (tests/library_facts).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace library
{

struct Facts
{
    std::string              name;               // Nlib API's ("" when unknown)
    std::string              publisher, developer;
    uint32_t                 release_date = 0;   // YYYYMMDD, 0 when unknown
    std::vector<std::string> categories;         // the eShop's genres, in English
    std::vector<std::string> languages;          // "en", "fr", "zh"…
    std::vector<std::string> rating;             // its age rating's descriptors, in English
    int                      players = 0;        // the most at once, 0 when unknown
    bool                     demo = false;
    uint64_t                 nsu_id = 0;         // its eShop id, 0 when unknown
};

// The games known so far, by their base game's title id; MAX_FACTS at most
// (a game more is not kept).
// Genres in one set of words, once each: a server writes them its own way
// ("action-adventure", "3D platformer"), Nlib API as "Action", "Adventure",
// "Platformer". One it has no word for stays, with a capital.
std::vector<std::string> genre_words(const std::vector<std::string>& genres);

// What `into` does not say, taken from `from`, field by field. True when
// something was added.
bool fill_facts(Facts& into, Facts from);

class FactsBook
{
  public:
    static constexpr size_t MAX_FACTS = 50000;

    const Facts* find(uint64_t base_id) const;
    // Kept (in place of what was known of it), its genres by genre_words(); false when the book is full.
    bool put(uint64_t base_id, Facts facts);
    // What the book does not say of it, field by field: what it says stays. True when something was added.
    bool fill(uint64_t base_id, Facts facts);
    size_t size() const { return this->games.size(); }
    // Every game of `from`, field by field: what this book says stays.
    void add_missing_fields(const FactsBook& from);
    // The games of `older` this book does not know yet, kept (as room allows).
    void add_missing(const FactsBook& older);

    // As facts.json holds it; read back, the entries that hold together
    // (false: not JSON, or not the book's).
    std::string to_json() const;
    bool        from_json(const std::string& text);
    // Whether facts.json's text is of a newer schema than this build's: not
    // read, and never written over.
    static bool newer(const std::string& text);

    // Every genre and every publisher known, sorted, each once.
    std::vector<std::string> categories() const;
    std::vector<std::string> publishers() const;

  private:
    std::map<uint64_t, Facts> games;
};

// What a list of games keeps of them by their facts (each field "" or 0:
// any); state: what the console has of them, applied by the list itself.
struct Filter
{
    // NeverPlayed: the Library's, the console's games never started.
    enum class State : uint8_t { Any, Missing, Installed, ToUpdate, DlcsMissing, NeverPlayed };

    std::string genre;       // Nlib API's English word
    std::string publisher;
    std::string language;    // Nlib API's code ("fr")
    std::string series;      // Atlas' games.json: a series' English name (the lists ask `Selection::traits`)
    std::string studio;      // and a developer's
    std::string mode;        // a game mode's Wikidata id ("Q1758804": co-op), from the same traits
    std::string theme;       // an IGDB theme's English name ("Survival"), from the same file
    int         players = 0;   // 1: one at a time only; 2: two or more
    bool        hide_demos = false;
    State       state = State::Any;

    // How many of them are set.
    size_t active() const;
};

// Whether a game of these facts is kept (all but the state, the series, the
// studio, the mode and the theme, which Atlas' traits tell: the lists apply them themselves). One whose
// facts are not known yet is left out by a genre, a publisher, players or a
// language asked.
bool matches(const Filter& filter, const Facts& facts);

// "20170303" from Nlib API's "2017-03-03" (0 when it is not a date).
uint32_t date_of(const std::string& ymd);

}   // namespace library
