// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/info_order.hpp"

#include <algorithm>
#include <utility>

namespace info_order
{
namespace
{
constexpr Source LISTED[] = { Source::Console, Source::Server, Source::Nlib, Source::Atlas };

// What can give a kind of information at all.
bool gives(Source s, Kind kind)
{
    switch (kind) {
        case Kind::Identity: return true;
        case Kind::Banner: return s == Source::Server || s == Source::Nlib || s == Source::Atlas;
        case Kind::Text: return s == Source::Server || s == Source::Nlib;
        case Kind::Rank: return s == Source::Server || s == Source::Atlas;
    }
    return false;
}

// Each kind's own order, while the user has none: what Pulka always showed, the
// server's icon and name only where nothing else had one.
std::vector<Source> own(Kind kind)
{
    switch (kind) {
        case Kind::Identity: return { Source::Console, Source::Database, Source::Nlib, Source::Server, Source::Atlas };
        case Kind::Banner: return { Source::Server, Source::Nlib, Source::Atlas };
        case Kind::Text: return { Source::Nlib, Source::Server };
        case Kind::Rank: return { Source::Server, Source::Atlas };
    }
    return {};
}
}   // namespace

const char* word(Source source)
{
    switch (source) {
        case Source::Console: return "console";
        case Source::Server: return "server";
        case Source::Nlib: return "nlib";
        case Source::Atlas: return "atlas";
        case Source::Database: return "database";
    }
    return "";
}

bool Prefs::uses(Source s) const
{
    switch (s) {
        case Source::Console: return this->console;
        case Source::Server: return this->server;
        case Source::Nlib: return this->nlib;
        case Source::Atlas: return this->atlas;
        case Source::Database: return true;
    }
    return false;
}

std::vector<Source> listed(const Prefs& prefs)
{
    std::vector<Source> out;
    size_t              at = 0;
    while (at < prefs.order.size()) {
        const size_t      comma = std::min(prefs.order.find(',', at), prefs.order.size());
        const std::string one = prefs.order.substr(at, comma - at);
        for (const Source s : LISTED)
            if (one == word(s) && !std::ranges::contains(out, s)) out.push_back(s);
        at = comma + 1;
    }
    for (const Source s : LISTED)
        if (!std::ranges::contains(out, s)) out.push_back(s);
    return out;
}

std::vector<Source> of(Kind kind, const Prefs& prefs)
{
    std::vector<Source> out;
    const bool          automatic = prefs.order.empty();
    for (const Source s : automatic ? own(kind) : listed(prefs)) {
        if (!gives(s, kind)) continue;
        // The title database just before Nlib API, on or off.
        if (!automatic && kind == Kind::Identity && s == Source::Nlib) out.push_back(Source::Database);
        if (prefs.uses(s)) out.push_back(s);
    }
    return out;
}

bool before(Kind kind, Source a, Source b, const Prefs& prefs)
{
    for (const Source s : of(kind, prefs)) {
        if (s == a) return true;
        if (s == b) return false;
    }
    return false;
}

std::string moved(const Prefs& prefs, Source source, int by)
{
    std::vector<Source> order = listed(prefs);
    const auto          at = std::ranges::find(order, source) - order.begin();
    const auto          to = at + by;
    if (at == (std::ptrdiff_t)order.size() || to < 0 || to >= (std::ptrdiff_t)order.size()) return prefs.order;
    std::swap(order[(size_t)at], order[(size_t)to]);
    std::string out;
    for (const Source s : order) out += (out.empty() ? "" : ",") + std::string(word(s));
    return out;
}

}   // namespace info_order
