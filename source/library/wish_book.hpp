// wish_book — the wish list tied to the player's account on a Lantern server
// (SPEC.md § 20, the collection "wishes"), as sd:/config/boreale/pulka/wish_sync.json
// keeps it between two runs, for each server signed in to: whether the player
// agreed, how far the server's list was read, the games it holds, and the
// changes made here that it was not told yet. A restart or a cut of the
// network loses no change, and none is guessed: a game missing from the
// server's list is taken off here only when it was there before.
//
// Also how the two lists become one: what the server says is taken, except of
// a game changed here since.
//
// Plain C++ for the host tests (tests/wish_book).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace wish_book
{

// One more when a key changes meaning. A file of a newer schema is read as
// empty and never written over.
constexpr int SCHEMA = 1;

enum class Choice : uint8_t
{
    Unanswered,   // nothing goes to the server, nor is anything read there (L-20.1-1)
    On,
    Off,
};

// A game wished for here, or no longer: `at` by this console's clock, POSIX in milliseconds.
struct Change
{
    uint64_t id = 0;
    bool     wished = false;
    int64_t  at = 0;
    bool operator==(const Change&) const = default;
};

// A game of the server's list, or taken off it.
struct Remote
{
    uint64_t    id = 0;
    bool        deleted = false;
    std::string name;
    int64_t     updated = 0;   // by the server's clock, POSIX in milliseconds
};

struct Of   // a server, by its uid
{
    Choice                          choice = Choice::Unanswered;
    bool                            erased = false;     // the server's copy was deleted since: to be asked again
    bool                            erase = false;      // turned off, and the server's copy still to be deleted
    std::string                     generation;         // of the account's data there
    std::optional<uint64_t>         rev;                // read up to; none: to be read whole
    std::map<uint64_t, std::string> there;              // the games of its list, by name
    std::vector<Change>             changes;            // to be told, one a game, the oldest first
    std::string                     kept;               // its other keys, a JSON object, written back

    // The player agreed: the games wished for here (the latest first) are all to be told.
    void agree(const std::vector<uint64_t>& games, int64_t now);
    // Off, by the player's choice; `erase_too`: the server's copy as well.
    void refuse(bool erase_too);
    // Off, because the account's data was deleted there: nothing of it goes back (L-20.3-2).
    void was_erased();

    void change(uint64_t id, bool wished, int64_t at);
    // `now` against what the list held before.
    void compare(const std::vector<uint64_t>& before, const std::vector<uint64_t>& now, int64_t at);
    // Told, or known there already; a change made since stays.
    void told(const std::vector<Change>& done);
    // The changes the server's list does not say already.
    std::vector<Change> to_tell() const;

    // What the server said, `whole` list or what changed in it, put in `games`
    // (the latest first, `most` at most). How many had no room.
    size_t take(bool whole, std::vector<Remote> said, std::vector<uint64_t>* games, size_t most);

  private:
    bool changed_here(uint64_t id) const;
    void reset();
};

class Book
{
  public:
    static constexpr size_t MAX_CHANGES = 1000;   // of a server: a write of the protocol
    static constexpr size_t MAX_THERE   = 5000;

    Of&       of(const std::string& uid) { return servers[uid]; }
    const Of* find(const std::string& uid) const;
    void      forget(const std::string& uid) { servers.erase(uid); }

    // The name a server gives to a game wished for; "" for none.
    std::string name_of(uint64_t id) const;

    // `previous`: the file's text before, whose other keys are written back.
    std::string to_json(const std::string& previous = "") const;
    // False when it is no such file, or of a newer schema: read as empty.
    bool        from_json(const std::string& text);
    static bool newer(const std::string& text);

  private:
    std::map<std::string, Of> servers;
};

std::string file();

}   // namespace wish_book
