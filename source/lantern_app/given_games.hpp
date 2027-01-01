// lantern_app/given_games — the games this console may give to the consoles nearby while their server is away (SPEC.md
// § 27.4): for each, the map made at its install (install/given) and the list of its chunks as the server gave it,
// kept in config/boreale/pulka/given/<sha256>.json. Nothing of a game is kept there but the few bytes the console does not
// hold itself.
//
// GivenShelf is what the peers' service reads them by: a game is on the shelf while its contents are still installed
// as they were, and no byte leaves before its chunk was read whole and found to be the one its server listed. A chunk
// that is not takes the game off the shelf for good: its map is erased. A file of 4 MiB or less has no list, and is
// checked whole by its SHA-256; a larger one without a list is not given.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <lantern/lantern.hpp>

#include "install/given.hpp"

namespace lantern_app
{

struct GivenGame
{
    std::string    sha256;             // the package's, 64 hex digits: what the catalogue lists
    bool           internal = false;   // installed to the console's own memory, not the SD card
    install::Given given;
    std::string    index;              // the list of its chunks, as canonical JSON; "" for none
};

// The folder. Any thread.
class GivenGames
{
  public:
    explicit GivenGames(std::string folder);
    // False when it could not be written, or when what is there is of a newer schema (left as it is).
    bool                     keep(const GivenGame& game);
    std::optional<GivenGame> find(const std::string& sha256) const;
    void                     forget(const std::string& sha256);
    std::vector<std::string> all() const;   // their SHA-256

  private:
    std::string path_of(const std::string& sha256) const;
    std::string folder;
};

class GivenShelf
{
  public:
    // The console's storage the game was installed to; null when it cannot be opened.
    using Open = std::function<std::shared_ptr<install::Console>(bool internal)>;
    GivenShelf(GivenGames games, Open open);

    // The size of the game of that SHA-256 when it may be given now, of its list of chunks when it has one.
    std::optional<uint64_t> size_of(const lantern::Digest& sha256);
    std::optional<uint64_t> index_size_of(const lantern::Digest& sha256);
    // [offset, offset + length) of the game, or of its list: to `sink` in pieces, each chunk checked first. False when
    // the game is not on the shelf, a chunk is wrong (the game then leaves it), or `sink` says stop.
    bool read(const lantern::Digest& sha256, bool index, uint64_t offset, uint64_t length,
              const std::function<bool(const char*, size_t)>& sink);
    // A game installed since, or one gone: looked for again at the next question.
    void changed();
    size_t count();   // those on the shelf now

  private:
    struct Game
    {
        GivenGame                          game;
        std::optional<lantern::ChunkIndex> index;
        std::shared_ptr<install::Console>  console;
    };
    Game* find(const lantern::Digest& sha256);   // under `lock`
    void  drop(const std::string& sha256, const char* why);

    std::mutex                                   lock;
    GivenGames                                   games;
    Open                                         open;
    std::map<std::string, std::unique_ptr<Game>> shelf;    // by SHA-256; null: looked for, not to be given
    std::vector<uint8_t>                         chunk;    // the last one checked ...
    std::string                                  chunk_of; // ... of this game ...
    uint64_t                                     chunk_at = 0;   // ... from this offset
};

}   // namespace lantern_app
