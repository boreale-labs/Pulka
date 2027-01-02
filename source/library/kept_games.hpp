// kept_games — what the console said of its games at the last read, kept on
// the SD card (cache/installed.json) so that the next start shows them at
// once: a game's name and the version it shows (ns' control data), the room
// it takes (ns works it out, slowly) and how much it was played. Reading
// them from the console takes about half a second a game, two minutes for
// two hundred; a game made of the same titles as when it was kept is not
// asked again, nor for its play time when the play log has nothing of it
// since (library/play_since).
//
// Plain C++ for the host tests (tests/library_kept_games).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "library/installed.hpp"
#include "library/play_since.hpp"

namespace library
{

struct KeptGame
{
    // What the game was made of then (made_of): its name, its version and its
    // room hold while it is made of the same.
    std::string made;
    std::string name, version;   // the console's, "" when it has none
    uint64_t    size = 0;        // the bytes it takes, 0 when the console did not say
    bool        icon = false;    // it has an icon, kept beside the file: one without is not asked for it again
    // How much it was played then: shown until the console is asked again.
    bool        play_known = false;
    uint64_t    play_s = 0, last_played = 0;
    uint32_t    launches = 0;
    std::string more;            // the members this build does not know, written back as read (a JSON object, or "")
};

// What a game is made of, in a few characters: its base game or not, each
// version, its add-ons. Another update or one add-on more or less: another
// text, so its name, version and room are read again.
std::string made_of(const InstalledGame& g);

class KeptGames
{
  public:
    static constexpr int    SCHEMA = 1;
    static constexpr size_t MAX_GAMES = 4096;

    // The console language the names are in (SetLanguage + 1, 0 unknown):
    // read in another one, they are all asked again.
    uint8_t language = 0;

    // How far the console's play log was read when the play times kept were all up to date.
    PlayMark played;

    // What is kept of `g`, when it is still made of the same; nullptr else.
    const KeptGame* same(const InstalledGame& g) const;
    // What is kept of the game `id`, whatever it is made of now.
    const KeptGame* find(uint64_t id) const;
    // Kept in place of what was; false when full.
    bool put(uint64_t id, KeptGame game);
    // The games that are not among `ids` any more forgotten; how many were.
    size_t keep_only(const std::vector<uint64_t>& ids);
    size_t size() const { return this->games.size(); }
    // The games kept, in title id order.
    std::vector<uint64_t> ids() const;
    bool   operator==(const KeptGames& other) const;

    // As installed.json holds it; read back, the entries that hold together
    // (false: not JSON, not this file, or of another schema: nothing kept).
    std::string to_json() const;
    bool        from_json(const std::string& text);
    // Whether the text is of a newer schema than this build's: not read, and
    // never written over.
    static bool newer(const std::string& text);

  private:
    std::map<uint64_t, KeptGame> games;
    std::string                  more;   // the file's members this build does not know (a JSON object, or "")
};

}   // namespace library
