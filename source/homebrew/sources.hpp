// sources — the sources of homebrew the user reads (config/boreale/pulka/sources.json,
// schema 1): Bivouac, there from the start, which can be turned off and never
// removed, and the ones added by their address. And the programs already on
// the SD card that one of a source's homebrew looks to be. Plain C++,
// host-tested (tests/homebrew_sources); action/source_flow uses it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "homebrew/open_source.hpp"
#include "util/shared_json.hpp"

namespace homebrew
{

struct Source
{
    std::string address, id, name;
    bool        on = true;

    bool ours() const { return this->address == open_source::BIVOUAC; }
};

// A file of a newer version is read as none, and never written over.
class Sources
{
  public:
    static constexpr int    SCHEMA = 1;
    static constexpr size_t MOST = 16;

    void load(const std::string& path);
    bool save(const std::string& path, std::string* why);
    const std::vector<Source>& all() const { return this->list; }
    const Source* find(const std::string& address) const;

    // False: there already, too many, or no address.
    bool add(const Source& source);
    // False: not there, or Bivouac.
    bool remove(const std::string& address);
    void turn(const std::string& address, bool on);
    // What the source says of itself, read again. True when that changed anything.
    bool named(const std::string& address, const std::string& id, const std::string& name);
    // It moved and the user follows it.
    bool move(const std::string& from, const std::string& to);
    bool newer() const { return this->file.newer; }

  private:
    std::vector<Source>  list;
    shared_json::File    file;    // as read: what this version does not know is kept
};

// Where the last copy read of a source is kept, under the cache folder.
std::string copies_dir(const std::string& cache_dir, const std::string& address);

// A program on the SD card, from its root ("/switch/x.nro").
struct Program
{
    std::string path, name, version;
    uint64_t    size = 0;
};
struct ByHand
{
    std::string path, version;
    bool        same = false;   // the very file the source has; else only its name says so
};
// Which of `rows` are on the card with no record of them: `digest` gives a
// file's SHA-256 (asked only when the size is the row's), `owned` whether a
// path is already in the book.
std::map<std::string, ByHand> by_hand(const std::vector<open_source::Row>& rows, const std::vector<Program>& programs,
                                      const std::function<std::string(const std::string& path)>& digest,
                                      const std::function<bool(const std::string& path)>& owned);

}   // namespace homebrew
