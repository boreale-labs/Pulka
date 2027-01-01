// sent_games — the games a server's people left for this console (SPEC.md
// § 23), as sd:/config/boreale/pulka/sent_games.json keeps them between two runs, for
// each server signed in to: what the player chose to do with one (ask first,
// take it, none), whether that server was told so, the answers it was not
// given yet, in their order, and the games of theirs in the downloads. A
// restart or a cut of the network loses no answer.
//
// Also what became of one of those games, read from the downloads.
//
// Plain C++ for the host tests (tests/sent_games).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "download/queue.hpp"

namespace sent_games
{

// One more when a key changes meaning. A file of a newer schema is read as
// empty and never written over.
constexpr int SCHEMA = 1;

inline constexpr const char* ACCEPTS[] = { "ask", "auto", "none" };

// What this console says of one: "seen", "queued", "installed", "declined",
// or "failed" with a reason.
struct Word
{
    std::string id, state, reason;
    bool operator==(const Word&) const = default;
};

// One in the downloads: its pickup, its game.
struct Follow
{
    std::string id;
    uint64_t    title_id = 0;
    bool operator==(const Follow&) const = default;
};

struct Of   // a server, by its uid
{
    std::string         accept = "ask";   // one of ACCEPTS, the player's choice
    std::string         told;             // what the server was last told, "" when nothing was
    std::string         console;          // this console's id there
    std::vector<Word>   words;            // to say, the oldest first
    std::vector<Follow> follows;
    std::string         kept;             // its other keys, a JSON object, written back

    // To be said once the server answers. A state already waiting to be said
    // of the same game is not said twice; what is final has the last word.
    void say(const std::string& id, const std::string& state, const std::string& reason = "");
    // Said, or no longer worth saying.
    void said(const Word& word);
    // This console is done with it, or has begun it: the server may not know yet.
    bool decided(const std::string& id) const;
    bool follows_it(const std::string& id) const;
};

class Book
{
  public:
    static constexpr size_t MAX_WORDS = 512, MAX_FOLLOWS = 256;   // of a server

    Of&       of(const std::string& uid) { return servers[uid]; }
    const Of* find(const std::string& uid) const;
    void      forget(const std::string& uid) { servers.erase(uid); }

    // `previous`: the file's text before, whose other keys are written back.
    std::string to_json(const std::string& previous = "") const;
    // False when it is no such file, or of a newer schema: read as empty.
    bool        from_json(const std::string& text);
    static bool newer(const std::string& text);

  private:
    std::map<std::string, Of> servers;
};

std::string file();
Book        load();
bool        save(const Book& book, std::string* why);

// What became of a game taken into the downloads.
enum class End : uint8_t
{
    Pending,     // waiting, coming, paused, or tried again by itself
    Installed,
    Failed,      // `reason` says why
    Removed,     // no longer in the downloads, and not on the console: the player took it out
};
struct Outcome
{
    End         end = End::Pending;
    std::string reason;
};
// `here`: its base game is on the console.
Outcome outcome(uint64_t title_id, const std::vector<download::Job>& jobs, bool here);

// Why a job failed, in the words a server knows (SPEC.md § 23.3).
std::string_view reason_of(const download::Job& job);

}   // namespace sent_games
