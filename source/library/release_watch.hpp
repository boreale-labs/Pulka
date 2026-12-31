// release_watch — which wished games came out, told once each, however many
// days later Pulka is opened, as data_dir()/releases.json keeps it between
// two runs: for each game wished for, the day it was first seen wished, and
// either the release told (with the day it was) or that nothing is to be told
// of it: it was out already when first seen or before it was wished for, or
// the console has it. lantern-bridge's rules (notice_events.py).
//
// Plain C++ for the host tests (tests/library_releases).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <aurore/extern/nlohmann/json.hpp>

namespace library
{

class ReleaseWatch
{
  public:
    static constexpr int SCHEMA = 1;
    static constexpr int SHOWN_DAYS = 30;   // a release told stays in the bell that long

    struct Wished
    {
        uint64_t id = 0;
        uint32_t day = 0;   // its release, YYYYMMDD; 0: none known
        bool     installed = false;
    };

    // The list as it is now: the games gone from it forgotten, the releases
    // due noted. Whether anything changed.
    bool look(const std::vector<Wished>& wished, uint32_t today);
    // The release day of a game to tell of today; 0 for none.
    uint32_t telling(uint64_t id, uint32_t today) const;

    // False when it is no such file, or of a newer schema: read as empty.
    bool        from_json(const std::string& text);
    static bool newer(const std::string& text);
    // The keys this build does not know are written back.
    std::string to_json() const { return this->root.dump(); }

  private:
    nlohmann::json root{ { "schema", SCHEMA }, { "games", nlohmann::json::object() } };
};

}   // namespace library
