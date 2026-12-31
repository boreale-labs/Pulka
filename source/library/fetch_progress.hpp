// fetch_progress — how far a fetch of several files is, for a line that shows
// it: the files to come and their sizes (Atlas' index.json), the bytes of the
// one coming in. A file counts for nine tenths once all its bytes are there,
// the rest once it is read and kept, so the figure does not sit still at the
// end; never 100 while the fetch goes on. A size not known: no percentage, only
// the bytes received. Plain C++ for the host tests (tests/library_progress).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace library
{

class FetchProgress
{
  public:
    // The files to fetch, in order: each one's size in bytes, 0 when unknown.
    explicit FetchProgress(std::vector<uint64_t> sizes = {}) : files(std::move(sizes))
    {
        for (const uint64_t size : this->files) {
            this->total += size;
            this->known = this->known && size > 0;
        }
    }

    // The bytes of the current file received so far.
    void received(uint64_t bytes) { this->current = bytes; }

    // The current file is over (kept, or given up).
    void next()
    {
        if (this->at >= this->files.size()) return;
        this->finished += this->files[this->at];
        this->before += this->current;
        this->current = 0;
        this->at++;
    }

    // 0 to 99, or -1 when a size is not known.
    int percent() const
    {
        if (!this->known || !this->total) return -1;
        const uint64_t size = this->at < this->files.size() ? this->files[this->at] : 0;
        const uint64_t done = this->finished + std::min(this->current, size) * 9 / 10;
        return (int)std::min<uint64_t>(done * 100 / this->total, 99);
    }

    // Every byte received so far.
    uint64_t bytes() const { return this->before + this->current; }

  private:
    std::vector<uint64_t> files;
    uint64_t              total = 0, finished = 0, before = 0, current = 0;
    size_t                at = 0;
    bool                  known = true;
};

}   // namespace library
