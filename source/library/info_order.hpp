// info_order — which source says what of a game, and in which order: the
// console (an installed game's own name and icon), the user's servers (their
// title sheets), Nlib API and Atlas. A source gives a field only when it has
// it; what the first one lacks comes from the next, field by field.
//
// The order is the user's (config info_order), one for everything. Without
// one ("", as Pulka starts) each kind of information keeps the order it
// always had: see of().
//
// The title database is not one of them: it stays just before Nlib API (the
// copy of the same kind of data kept on the SD card).
//
// Plain C++ for the host tests (tests/info_order).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace info_order
{

enum class Source : uint8_t { Console, Server, Nlib, Atlas, Database };

enum class Kind : uint8_t
{
    Identity,   // a game's name and icon
    Banner,     // its wide picture
    Text,       // its texts, screenshots, publisher, genres, languages, age rating...
    Rank,       // its scores, popularity, other stores
};

struct Prefs
{
    std::string order;   // "server,console,nlib,atlas", "" for each kind's own order
    bool        console = true, server = true, nlib = true, atlas = true;

    bool uses(Source s) const;
};

// The four sources as the settings list them: the user's order, each once (one
// the text lacks comes after those it has), else Console, Server, Nlib, Atlas.
std::vector<Source> listed(const Prefs& prefs);

// The sources that give `kind`, the first first, those turned off left out.
// The title database (Identity) is there whatever is turned off.
std::vector<Source> of(Kind kind, const Prefs& prefs);

// Whether `a` comes before `b` for `kind` (false when `a` is not asked).
bool before(Kind kind, Source a, Source b, const Prefs& prefs);

// The order's text once `source` moved by `by` places (-1: up), from listed();
// unchanged when it cannot.
std::string moved(const Prefs& prefs, Source source, int by);

// "console", "server", "nlib", "atlas", "database".
const char* word(Source source);

}   // namespace info_order
