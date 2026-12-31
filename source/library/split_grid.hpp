// split_grid — a grid of tiles, `per_row` a row, in two parts: the item at
// `split` and those after it start on a row of their own, under a heading.
// A `split` of 0, or past the last item, leaves one plain grid. Plain C++,
// tested in tests/homebrew_map.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <algorithm>
#include <cstddef>

namespace library
{

struct Cell
{
    size_t row = 0, column = 0;
};

inline Cell split_cell(size_t index, size_t split, size_t per_row)
{
    if (split == 0 || index < split) return { index / per_row, index % per_row };
    return { (split + per_row - 1) / per_row + (index - split) / per_row, (index - split) % per_row };
}

// The rows of `count` items.
inline size_t split_rows(size_t count, size_t split, size_t per_row)
{
    return count ? split_cell(count - 1, split, per_row).row + 1 : 0;
}

// The item at (`row`, `column`), the last of its row when the row is shorter. `count` > 0.
inline size_t split_index(size_t row, size_t column, size_t split, size_t count, size_t per_row)
{
    const size_t first = split > 0 && split < count ? split : count;   // the items of the first part
    const size_t first_rows = (first + per_row - 1) / per_row;
    if (row < first_rows) return std::min(row * per_row + column, first - 1);
    return std::min(first + (row - first_rows) * per_row + column, count - 1);
}

}   // namespace library
