// install/given — an installed game read again as the package it came from, so that a console may give it to another
// (SPEC.md § 27.4) without having kept the package: the contents the console holds are the package's own bytes, and the
// little it does not hold (the tables, the ticket and its certificate, a sector of a header that installing changes) is
// kept at the install. note_given() makes that map once the package is installed; Given::read() gives any range of the
// package back from it.
//
// Nothing here says the bytes are right: who gives them checks each chunk by the list its server gave before any leaves
// (lantern_app/given_games), and who takes them checks again. A package the console holds too little of is not given:
// a compressed one (.ncz: installed decompressed), a game card image with its unused zones, a content compressed or
// merged since. Plain C++ for the host tests (tests/install_given).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/installer.hpp"
#include "install/package.hpp"

namespace install
{

// What is kept of a package beside the console's contents, at most: more than this and the game is not given.
constexpr uint64_t GIVEN_KEPT_MAX = 1u << 20;
// A content's first bytes are compared with the package's, by sectors of this size: installing changes its header alone.
constexpr size_t GIVEN_HEAD = 0x4000;
constexpr size_t GIVEN_SECTOR = 512;

struct Given
{
    // [offset, offset + length) of the package: a content's bytes from `at`, or those kept from `at`.
    struct Piece
    {
        uint64_t                 offset = 0, length = 0;
        std::optional<ContentId> content;
        uint64_t                 at = 0;
        bool                     operator==(const Piece&) const = default;
    };
    uint64_t             size = 0;   // the package's
    std::vector<Piece>   pieces;     // in order, with no hole
    std::vector<uint8_t> kept;

    bool operator==(const Given&) const = default;
    // Whether the pieces are the whole package, each within what it reads from.
    bool whole() const;
    // The contents it reads, each with the bytes it needs of it.
    std::map<ContentId, uint64_t> contents() const;
    // [offset, offset + out.size()) of the package. Why not: past its end, or a content the console has no more.
    [[nodiscard]] Done read(Console& console, uint64_t offset, std::span<uint8_t> out) const;

    // As JSON, with its `schema`; and back. An error for anything else, a newer schema included: not to be written over.
    std::string                        write() const;
    [[nodiscard]] static Parsed<Given> parse(std::string_view text);
    // Whether `text` is of a schema this version does not know.
    static bool newer(std::string_view text);
};

// A source that remembers what passes of the little note_given() asks again: the small reads (tables, content metas,
// tickets) and the first bytes of each stream. Everything else goes through untouched.
class HeadsSource : public Source
{
  public:
    explicit HeadsSource(Source& source) : inner(source) {}
    uint64_t size() const override { return inner.size(); }
    Done     read(uint64_t offset, uint8_t* out, size_t n) override;
    Done     stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override;
    bool     again(uint64_t offset, uint64_t length, bool blame = true) override { return inner.again(offset, length, blame); }
    void     compared(bool same) override { inner.compared(same); }
    void     alone(bool on) override { inner.alone(on); }

    // The same as read(), from what was remembered when it is all there.
    [[nodiscard]] Done recall(uint64_t offset, uint8_t* out, size_t n);
    size_t             remembered() const { return this->total; }

  private:
    void remember(uint64_t offset, const uint8_t* data, size_t n);

    Source&                                  inner;
    std::map<uint64_t, std::vector<uint8_t>> had;   // by where it begins
    size_t                                   total = 0;
};

// The map of the package `pkg`, of `size` bytes, once installed on `console`: `read` gives its bytes (a HeadsSource's
// recall, or the source itself). Why not: the console holds too little of it, or a read failed.
using ReadAt = std::function<Done(uint64_t offset, uint8_t* out, size_t n)>;
[[nodiscard]] Parsed<Given> note_given(uint64_t size, const ReadAt& read, const Package& pkg, Console& console);

}   // namespace install
