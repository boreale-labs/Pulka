// unpack — an NSZ made over into the NSP it was, and an XCZ into its XCI:
// every .ncz of the package decompressed and encrypted again with what the
// file itself carries (content_stream.hpp, as published: no key is asked and
// no header, signature or ticket is changed), every other byte copied. The
// archives that held one keep their header (the names, their order, the
// string table, the gaps between the files), with the files' offsets and
// sizes made again; a game card image keeps its card header as it is.
//
// A content is named after its SHA-256 (its first half): each one made is
// checked against its name, so one that does not match stops the whole.
//
// plan() reads the headers only and says how large the result is; write()
// gives its bytes in order, the same on every call.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "install/cnmt.hpp"
#include "install/package.hpp"

namespace install
{

struct UnpackPiece
{
    std::vector<uint8_t> bytes;        // given as they are, when not empty
    uint64_t             offset = 0;   // else from the source: where, and how many
    uint64_t             size = 0;
    uint64_t             out_size = 0; // what the piece comes to
    bool                 ncz = false;  // decompressed on the way
    ContentId            id{};         // ... the content it must come to
};

struct UnpackPlan
{
    std::vector<UnpackPiece> pieces;
    uint64_t                 size = 0;   // the result's
    uint32_t                 contents = 0;   // the .ncz it decompresses
};

// `src`: the whole NSZ or XCZ (its size known). An archive with no .ncz comes
// out as it went in.
[[nodiscard]] Parsed<UnpackPlan> unpack_plan(Source& src);

// The result's bytes to `sink`, in order; false from it stops. `progress`:
// the result's bytes given so far.
[[nodiscard]] Done unpack_write(const UnpackPlan& plan, Source& src, const std::function<bool(const uint8_t*, size_t)>& sink,
                                const std::function<void(uint64_t)>& progress = {});

// "nsp" for "nsz", "xci" for "xcz", else "".
std::string unpacked_format(const std::string& format);

}   // namespace install
