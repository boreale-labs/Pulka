// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/home_order.hpp"

#include <algorithm>
#include <numeric>

#include "library/catalog.hpp"

namespace library
{

std::vector<uint64_t> played_lately(const BlPlayLog& log, size_t most)
{
    std::vector<uint64_t> out;
    uint64_t              start = 0, end = 0;
    if (!log.range(log.ctx, &start, &end) || end <= start) return out;
    std::vector<BlPlayEntry> entries(std::min<uint64_t>(most, end - start));
    size_t                   held = 0;
    for (uint64_t at = end - entries.size(); at < end;) {
        const size_t got = log.read(log.ctx, at, entries.data() + held, entries.size() - held);
        if (!got || got > entries.size() - held) break;
        held += got;
        at += got;
    }
    entries.resize(held);
    for (auto e = entries.rbegin(); e != entries.rend(); ++e)
        if (const uint64_t id = e->app ? base_of(e->app) & ~0xFFFull : 0; id && !std::ranges::contains(out, id)) out.push_back(id);
    return out;
}

std::vector<size_t> home_first(const std::vector<LastPlayed>& games, const std::vector<uint64_t>& lately)
{
    std::vector<size_t> out(games.size());
    std::iota(out.begin(), out.end(), size_t{ 0 });
    const auto rank = [&lately](uint64_t id) { return std::ranges::find(lately, base_of(id)) - lately.begin(); };
    std::ranges::stable_sort(out, [&](size_t a, size_t b) {
        const auto ra = rank(games[a].id), rb = rank(games[b].id);
        return ra != rb ? ra < rb : games[a].when > games[b].when;
    });
    return out;
}

}   // namespace library
