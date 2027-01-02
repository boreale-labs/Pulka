// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/play_since.hpp"

#include <algorithm>
#include <numeric>

#include "library/catalog.hpp"
#include "util/klog.hpp"

namespace library
{
namespace
{
constexpr size_t AT_ONCE = 256;   // entries asked for in one read
}

PlayedSince played_since(const PlayLog& log, const PlayMark& kept)
{
    PlayedSince out;
    uint64_t    start = 0, end = 0;
    if (!log.range(&start, &end) || end <= start) {
        klog::debug("library", "play log: none");
        return out;
    }
    const std::vector<PlayEntry> last = log.read(end - 1, 1);
    if (last.size() != 1) {
        klog::warn("library", "play log: its last entry is not readable");
        return out;
    }
    out.mark = { end, last[0].when };
    if (!kept.upto || kept.upto > end || kept.upto <= start || end - kept.upto > PLAY_SINCE_MAX) {
        klog::debug("library", "play log: [{}, {}[, kept up to {}: every game asked for", start, end, kept.upto);
        return out;
    }
    const std::vector<PlayEntry> same = log.read(kept.upto - 1, 1);
    if (same.size() != 1 || same[0].when != kept.when) {
        klog::info("library", "play log: another one than at the last read, every game asked for");
        return out;
    }
    std::set<uint64_t> games;
    for (uint64_t at = kept.upto; at < end;) {
        const size_t                 want = (size_t)std::min<uint64_t>(AT_ONCE, end - at);
        const std::vector<PlayEntry> some = log.read(at, want);
        if (some.empty() || some.size() > want) {
            klog::warn("library", "play log: not readable at {}, every game asked for", at);
            return out;
        }
        for (const PlayEntry& e : some)
            if (e.app) games.insert(base_of(e.app) & ~0xFFFull);   // another of its programs: the same game
        at += some.size();
    }
    klog::debug("library", "play log: {} entries since the last read, {} game(s)", end - kept.upto, games.size());
    out.games = std::move(games);
    return out;
}

std::vector<uint64_t> played_lately(const PlayLog& log, size_t most)
{
    std::vector<uint64_t> out;
    uint64_t              start = 0, end = 0;
    if (!log.range(&start, &end) || end <= start) return out;
    std::vector<PlayEntry> entries;
    for (uint64_t at = end - std::min<uint64_t>(most, end - start); at < end;) {
        const std::vector<PlayEntry> some = log.read(at, (size_t)std::min<uint64_t>(AT_ONCE, end - at));
        if (some.empty()) break;
        entries.insert(entries.end(), some.begin(), some.end());
        at += some.size();
    }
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
