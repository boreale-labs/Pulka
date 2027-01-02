// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/read_progress.hpp"

#include <algorithm>

namespace library
{

namespace
{
constexpr int64_t SURE_MS = 800;         // before, the time left is a guess
constexpr int64_t WORTH_SAYING_MS = 3000;   // less left than that: it ends before it is read
}   // namespace

int percent(const ReadProgress& p)
{
    if (!p.total) return 0;
    return (int)(std::min(p.done, p.total) * 100 / p.total);
}

std::optional<int64_t> left_ms(const ReadProgress& p)
{
    if (!p.done) return std::nullopt;
    return p.elapsed_ms * (int64_t)(p.total - std::min(p.done, p.total)) / (int64_t)p.done;
}

ReadShown read_shown(const ReadProgress& p, ReadShown before)
{
    if (!p.reading) return ReadShown::NOTHING;
    if (before != ReadShown::NOTHING) return before;
    // One game alone longer than that: the rest will not be quick either
    const int64_t left = left_ms(p).value_or(p.elapsed_ms * (int64_t)p.total);
    if (p.elapsed_ms < SURE_MS || left < WORTH_SAYING_MS) return ReadShown::NOTHING;
    return p.known * 10 < p.total ? ReadShown::SCREEN : ReadShown::CARD;
}

}   // namespace library
