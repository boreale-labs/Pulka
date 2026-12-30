// install/recompress.cpp: a Program NCA built here (an ExeFS section and a
// RomFS section with its integrity tree, hash levels first as the system's
// own are, both in CTR) made over with its RomFS compressed, then read back
// by code that does not share the builder's logic: the header parses and
// its hashes match, the first section is the same bytes decrypted, the
// tree verifies, the compression table opens and the RomFS comes out whole,
// byte for byte. And what is refused before a byte is made, and what stops
// it half way (a sink that fails, a cancel, a read that fails).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <cstring>
#include <random>

#include "../install/patch_builders.hpp"
#include "check.h"
#include "install/aes.hpp"
#include "install/ivfc.hpp"
#include "install/recompress.hpp"

using namespace install;
using namespace test_install;

namespace
{
struct Output
{
    Bytes    nca;
    uint64_t before = 0, after = 0;
};

ProgramRecompressor make(const Bytes& nca, uint32_t block = 65536, NcaKeys keys = test_keys())
{
    return ProgramRecompressor(
        [&nca](uint64_t off, std::span<uint8_t> out) {
            if (off > nca.size() || out.size() > nca.size() - off) return false;
            std::memcpy(out.data(), nca.data() + off, out.size());
            return true;
        },
        nca.size(), std::move(keys), lz4_compress, lz4_decompress, block);
}

bool run(ProgramRecompressor& rc, Output& out, std::string* why = nullptr)
{
    Bytes body;
    if (auto d = rc.inspect(); !d) {
        if (why) *why = d.error();
        return false;
    }
    uint64_t last_done = 0, last_total = 0;
    auto     d = rc.build(
        [&](std::span<const uint8_t> b) {
            body.insert(body.end(), b.begin(), b.end());
            return true;
        },
        [&](uint64_t done, uint64_t total) {
            CHECK(done >= last_done && done <= total);
            last_done = done;
            last_total = total;
        });
    if (!d) {
        if (why) *why = d.error();
        return false;
    }
    CHECK(last_done == last_total && last_total > 0);
    out.nca = rc.new_header();
    out.nca.insert(out.nca.end(), body.begin(), body.end());
    out.before = rc.romfs_before();
    out.after = rc.romfs_after();
    return true;
}

// The section's bytes decrypted, from an NCA made here.
Bytes plain_section(const Bytes& nca, const NcaHeader& h, int i)
{
    const NcaSection& s = h.sections[i];
    Bytes             b(nca.begin() + (long)s.start, nca.begin() + (long)s.end);
    const auto        iv = nca_section_iv(s);
    Aes128Ctr(SECTION_KEY, iv.data()).crypt(b, s.start);
    return b;
}

void check_output(const Built& in, const Output& out)
{
    CHECK(out.nca.size() % 0x200 == 0);
    uint8_t head[NCA_HEADER];
    std::memcpy(head, out.nca.data(), NCA_HEADER);
    nca_header_crypt(head, HEADER_KEY, false);
    auto h = nca_parse_header(head, out.nca.size());   // size and every fs header hash agree
    if (!CHECK(h.has_value())) return;
    CHECK(h->distribution == 0 && h->content_type == 0 && h->program_id == 0x0100000000020000ull);
    CHECK(h->compressed());
    CHECK(h->sections[0].present && h->sections[1].present && !h->sections[2].present);
    CHECK(h->sections[0].start == NCA_FULL_HEADER && h->sections[0].end == h->sections[1].start);
    CHECK(h->sections[1].end == out.nca.size());
    if (in.packed) {   // the original had a section there: the new header's padding is zeros
        for (size_t i = NCA_HEADER; i < NCA_FULL_HEADER; i++) CHECK(out.nca[i] == 0);
    } else {
        CHECK(std::memcmp(out.nca.data() + NCA_HEADER, in.nca.data() + NCA_HEADER, NCA_FULL_HEADER - NCA_HEADER) == 0);
    }

    // The ExeFS: the same bytes.
    const Bytes ex = plain_section(out.nca, *h, 0);
    CHECK(ex.size() >= 0x20 + in.exefs_plain.size() && std::memcmp(ex.data() + 0x20, in.exefs_plain.data(), in.exefs_plain.size()) == 0);

    // The RomFS: tree, table, image.
    const Bytes       s1 = plain_section(out.nca, *h, 1);
    const NcaSection& sec = h->sections[1];
    auto              l = ivfc::read_fs_header(sec.fs_header.data());
    if (!CHECK(l.has_value())) return;
    CHECK(l->offset[5] == 0);
    CHECK(ivfc::verify(*l, [&](uint64_t off, std::span<uint8_t> o) {
        if (off > s1.size() || o.size() > s1.size() - off) return false;
        std::memcpy(o.data(), s1.data() + off, o.size());
        return true;
    }).has_value());
    const uint8_t* fs = sec.fs_header.data();
    const uint64_t table_offset = le64(fs + 0x178), table_size = le64(fs + 0x180);
    CHECK(table_offset % 0x4000 == 0 && table_size % 0x4000 == 0 && table_offset + table_size == l->size[5]);
    CHECK(le32(fs + 0x188) == 0x52544b42 && le32(fs + 0x18c) == 1);
    CHECK(sec.compressed());
    auto reader = cstore::Reader::open({s1.data() + table_offset, (size_t)table_size}, (int32_t)le32(fs + 0x190), table_offset, lz4_decompress);
    if (!CHECK(reader.has_value())) return;
    CHECK(reader->virtual_size() == in.image.size());
    Bytes image(in.image.size());
    CHECK(reader->read(0, image, [&](uint64_t off, std::span<uint8_t> o) {
        if (off > table_offset || o.size() > table_offset - off) return false;
        std::memcpy(o.data(), s1.data() + off, o.size());
        return true;
    }));
    CHECK(image == in.image);
}

void test_roundtrips()
{
    for (size_t n : {size_t(1), size_t(5000), size_t(0x4000), size_t(70'000), size_t(1'200'000)}) {
        for (uint32_t block : {4096u, 65536u}) {
            const Built in = program_nca(n, (uint32_t)n, false);
            auto        rc = make(in.nca, block);
            Output      out;
            std::string why;
            if (!CHECK(run(rc, out, &why))) {
                fprintf(stderr, "size %zu block %u: %s\n", n, block, why.c_str());
                continue;
            }
            check_output(in, out);
            if (n >= 1'000'000) CHECK(out.after < out.before);   // text and zeros shrink
        }
    }
}

// The same NCA, bit for bit, with several compressing threads.
void test_threads()
{
    for (size_t n : {size_t(70'000), size_t(1'200'000)}) {
        const Built in = program_nca(n, (uint32_t)n, false);
        auto        one = make(in.nca);
        Output      base;
        CHECK(run(one, base));
        for (unsigned t : {2u, 4u}) {
            auto rc = make(in.nca);
            rc.set_threads(t);
            Output many;
            CHECK(run(rc, many) && many.nca == base.nca && many.after == base.after);
        }
    }
}

ReadAtFn reader_of(const Bytes& b)
{
    return [&b](uint64_t off, std::span<uint8_t> out) {
        if (off > b.size() || out.size() > b.size() - off) return false;
        std::memcpy(out.data(), b.data() + off, out.size());
        return true;
    };
}

void test_verify()
{
    const Built in = program_nca(900'000, 8);
    auto        rc = make(in.nca, 4096);
    Output      out;
    CHECK(run(rc, out));
    uint64_t last = 0, total = 0;
    CHECK(rc.verify(reader_of(out.nca), out.nca.size(), [&](uint64_t d, uint64_t t) { CHECK(d >= last && d <= t); last = d; total = t; }).has_value());
    CHECK(last == total && total > 0);

    // The NCA's layout, to aim at its parts.
    uint8_t head[NCA_HEADER];
    std::memcpy(head, out.nca.data(), NCA_HEADER);
    nca_header_crypt(head, HEADER_KEY, false);
    const auto h = nca_parse_header(head, out.nca.size());
    if (!CHECK(h.has_value())) return;
    const uint64_t s0 = h->sections[0].start, s1 = h->sections[1].start;
    const uint8_t* fs = h->sections[1].fs_header.data();
    const uint64_t table_offset = le64(fs + 0x178);

    auto flips = [&](const char* what, uint64_t at) {
        Bytes bad = out.nca;
        bad[at] ^= 0x10;
        auto       rc2 = make(in.nca, 4096);
        CHECK(rc2.inspect().has_value());
        const bool refused = !rc2.verify(reader_of(bad), bad.size()).has_value();
        if (!refused) fprintf(stderr, "not found: %s\n", what);
        CHECK(refused);
    };
    flips("a byte of the header", 0x300);
    flips("a byte of the fs header", 0x400 + 0x200 + 0x10);
    flips("a byte of the ExeFS", s0 + 0x100);
    flips("a byte of the compressed data", s1 + 100);
    flips("a byte of the compressed data, late", s1 + table_offset - 40);
    flips("a byte of the table", s1 + table_offset + 0x4000 + 0x20);
    flips("a byte of the hash levels", s1 + table_offset + le64(fs + 0x180) + 5);
    {   // cut short, or longer
        Bytes cut(out.nca.begin(), out.nca.end() - 0x200);
        auto  rc2 = make(in.nca, 4096);
        CHECK(rc2.inspect().has_value());
        CHECK(!rc2.verify(reader_of(cut), cut.size()).has_value());
        CHECK(!rc2.verify(reader_of(out.nca), 0x100).has_value());
    }
    {   // another NCA altogether: the same program, a different RomFS
        const Built other = program_nca(900'000, 9);
        auto        rc3 = make(other.nca, 4096);
        Output      out3;
        CHECK(run(rc3, out3));
        auto rc2 = make(in.nca, 4096);
        CHECK(rc2.inspect().has_value());
        CHECK(!rc2.verify(reader_of(out3.nca), out3.nca.size()).has_value());
    }
    {   // a cancel
        std::atomic<bool> stop{true};
        auto              rc2 = make(in.nca, 4096);
        CHECK(rc2.inspect().has_value());
        CHECK(!rc2.verify(reader_of(out.nca), out.nca.size(), {}, &stop).has_value());
    }
    {   // before inspect()
        auto rc2 = make(in.nca, 4096);
        CHECK(!rc2.verify(reader_of(out.nca), out.nca.size()).has_value());
    }
}

// A program packed for homebrew (sections right after the header) is made over too.
void test_packed_original()
{
    const Built in = program_nca(300'000, 21, false, 0, true);
    if (!CHECK(in.packed)) return;
    auto        rc = make(in.nca, 16384);
    Output      out;
    std::string why;
    if (!CHECK(run(rc, out, &why))) {
        fprintf(stderr, "packed original: %s\n", why.c_str());
        return;
    }
    check_output(in, out);
    auto rc2 = make(in.nca, 16384);
    CHECK(rc2.inspect().has_value());
    CHECK(rc2.verify(reader_of(out.nca), out.nca.size()).has_value());
}

// The update merged into the game: the program the game runs with it on.
void test_merge()
{
    for (const size_t image_size : {size_t(250'000), size_t(900'000)}) {
        const Built     base = program_nca(image_size, (uint32_t)image_size + 1);
        const UpdateNca upd = update_nca(base, 5);
        CHECK(upd.patch.patched_image != base.image);

        auto rc = make(base.nca, 16384);
        rc.with_update(reader_of(upd.nca), upd.nca.size());
        std::string why;
        if (!CHECK(rc.inspect().has_value())) continue;
        CHECK(rc.merges_update());
        uint64_t last = 0, total = 0;
        const Done src = rc.check_source([&](uint64_t d, uint64_t t) { CHECK(d <= t); last = d; total = t; });
        if (!CHECK(src.has_value())) {
            fprintf(stderr, "check_source: %s\n", src.error().c_str());
            continue;
        }
        CHECK(last == total && total > 0);

        Bytes body;
        CHECK(rc.build([&](std::span<const uint8_t> b) { body.insert(body.end(), b.begin(), b.end()); return true; }).has_value());
        Output out;
        out.nca = rc.new_header();
        out.nca.insert(out.nca.end(), body.begin(), body.end());

        // What the game runs with the update on: the update's ExeFS and the patched RomFS, under the game's id and key.
        Built expect = base;
        expect.exefs_plain = upd.exefs_plain;
        expect.image = upd.patch.patched_image;
        check_output(expect, out);
        uint8_t head[NCA_HEADER];
        std::memcpy(head, out.nca.data(), NCA_HEADER);
        nca_header_crypt(head, HEADER_KEY, false);
        CHECK(le32(head + 0x21c) == 0x00abcdef);
        CHECK(le64(head + 0x210) == 0x0100000000020000ull);

        auto again = make(base.nca, 16384);
        again.with_update(reader_of(upd.nca), upd.nca.size());
        CHECK(again.inspect().has_value());
        CHECK(again.verify(reader_of(out.nca), out.nca.size()).has_value());
        // The same output checked against the game alone: it is not the game's.
        auto alone = make(base.nca, 16384);
        CHECK(alone.inspect().has_value());
        CHECK(!alone.verify(reader_of(out.nca), out.nca.size()).has_value());
    }
}

// The source is checked against its integrity tree before anything is made.
void test_check_source()
{
    const Built base = program_nca(250'000, 31);
    {   // a game alone
        auto rc = make(base.nca, 16384);
        CHECK(rc.inspect().has_value() && rc.check_source().has_value());
        Bytes bad = base.nca;
        const NcaSection s1 = [&] {
            uint8_t head[NCA_HEADER];
            std::memcpy(head, bad.data(), NCA_HEADER);
            nca_header_crypt(head, HEADER_KEY, false);
            return nca_parse_header(head, bad.size())->sections[1];
        }();
        bad[s1.start + (s1.end - s1.start) / 2] ^= 1;   // inside the RomFS data
        auto rb = make(bad, 16384);
        CHECK(rb.inspect().has_value());
        const Done d = rb.check_source();
        CHECK(!d.has_value() && d.error().find("integrity tree") != std::string::npos);
        std::atomic<bool> stop{true};
        auto              rs = make(base.nca, 16384);
        CHECK(rs.inspect().has_value() && !rs.check_source({}, &stop).has_value());
    }
    {   // an update: a damaged patch, a damaged game
        const UpdateNca upd = update_nca(base, 6);
        Bytes           bad = upd.nca;
        bad[upd.patch.start + 100] ^= 1;   // inside the update's patch data
        auto rc = make(base.nca, 16384);
        rc.with_update(reader_of(bad), bad.size());
        const Done opened = rc.inspect();
        if (opened) CHECK(!rc.check_source().has_value());   // a table damaged is refused at inspect(), data at check_source()
        Bytes bad_base = base.nca;
        {
            uint8_t head[NCA_HEADER];
            std::memcpy(head, bad_base.data(), NCA_HEADER);
            nca_header_crypt(head, HEADER_KEY, false);
            const NcaSection s1 = nca_parse_header(head, bad_base.size())->sections[1];
            bad_base[s1.start + ivfc::read_fs_header(s1.fs_header.data())->offset[5] + 100] ^= 1;   // the start of the game's RomFS data, which the update keeps
        }
        auto rb = make(bad_base, 16384);
        rb.with_update(reader_of(upd.nca), upd.nca.size());
        CHECK(rb.inspect().has_value());
        CHECK(!rb.check_source().has_value());
    }
}

void test_merge_refusals()
{
    const Built base = program_nca(250'000, 41);
    auto        refuses = [&](const char* what, const UpdateNca& upd) {
        auto rc = make(base.nca, 16384);
        rc.with_update(reader_of(upd.nca), upd.nca.size());
        const bool r = !rc.inspect().has_value();
        if (!r) fprintf(stderr, "not refused: %s\n", what);
        CHECK(r);
    };
    refuses("another game's update", update_nca(base, 7, false, 0x0100000000030800ull));
    refuses("the base's own id", update_nca(base, 7, false, 0x0100000000020000ull));
    refuses("an update with a ticket", update_nca(base, 7, true));
    {   // not an NCA
        auto rc = make(base.nca, 16384);
        const Bytes junk(0x5000, 0x11);
        rc.with_update(reader_of(junk), junk.size());
        CHECK(!rc.inspect().has_value());
    }
    {   // too small
        auto rc = make(base.nca, 16384);
        const Bytes tiny(0x100);
        rc.with_update(reader_of(tiny), tiny.size());
        CHECK(!rc.inspect().has_value());
    }
    {   // a patch that points past the game's section: reading fails, not a garbage output
        const UpdateNca upd = update_nca(base, 8);
        const Built     small_base = program_nca(60'000, 9);
        auto            rc = make(small_base.nca, 16384);
        rc.with_update(reader_of(upd.nca), upd.nca.size());
        if (rc.inspect()) CHECK(!rc.check_source().has_value());
    }
}

void test_inspect_refusals()
{
    auto refused = [](const char* what, const Bytes& nca, uint32_t block = 65536, NcaKeys keys = test_keys()) {
        auto        rc = make(nca, block, std::move(keys));
        const bool  r = !rc.inspect().has_value();
        if (!r) fprintf(stderr, "not refused: %s\n", what);
        CHECK(r);
    };
    refused("rights id", program_nca(70'000, 1, true).nca);
    refused("not a program", program_nca(70'000, 1, false, 2).nca);
    refused("block size", program_nca(70'000, 1).nca, 5000);
    NcaKeys wrong = test_keys();
    wrong.header_key[0] ^= 1;
    refused("header key", program_nca(70'000, 1).nca, 65536, wrong);
    NcaKeys nokey = test_keys();
    nokey.unwrap = [](uint8_t, uint8_t, const uint8_t*, uint8_t*) { return false; };
    refused("no section key", program_nca(70'000, 1).nca, 65536, nokey);
    refused("too small", Bytes(0x3000));
    {   // already compressed: the output of a run
        const Built in = program_nca(300'000, 2);
        auto        rc = make(in.nca);
        Output      out;
        CHECK(run(rc, out));
        refused("already compressed", out.nca);
    }
}

void test_stops()
{
    const Built in = program_nca(900'000, 4);
    {   // a sink that fails, early and late
        for (size_t fail_at : {size_t(0), size_t(3), size_t(50)}) {
            auto   rc = make(in.nca, 4096);
            CHECK(rc.inspect().has_value());
            size_t calls = 0;
            CHECK(!rc.build([&](std::span<const uint8_t>) { return calls++ != fail_at; }).has_value());
        }
    }
    {   // a cancel
        std::atomic<bool> stop{false};
        auto              rc = make(in.nca, 4096);
        CHECK(rc.inspect().has_value());
        CHECK(!rc.build([&](std::span<const uint8_t>) { stop = true; return true; }, {}, &stop).has_value());
    }
    {   // a read that fails after the header
        size_t reads = 0;
        ProgramRecompressor rc(
            [&](uint64_t off, std::span<uint8_t> out) {
                if (++reads > 2) return false;
                std::memcpy(out.data(), in.nca.data() + off, out.size());
                return true;
            },
            in.nca.size(), test_keys(), lz4_compress, lz4_decompress, 4096);
        CHECK(rc.inspect().has_value());
        CHECK(!rc.build([](std::span<const uint8_t>) { return true; }).has_value());
    }
    {   // build() before inspect()
        auto rc = make(in.nca);
        CHECK(!rc.build([](std::span<const uint8_t>) { return true; }).has_value());
    }
    {   // a codec that lies stops the build, nothing is claimed
        ProgramRecompressor rc(
            [&](uint64_t off, std::span<uint8_t> out) {
                std::memcpy(out.data(), in.nca.data() + off, out.size());
                return true;
            },
            in.nca.size(), test_keys(), lz4_compress,
            [](std::span<const uint8_t>, std::span<uint8_t> o) { std::memset(o.data(), 1, o.size()); return true; }, 4096);
        CHECK(rc.inspect().has_value());
        CHECK(!rc.build([](std::span<const uint8_t>) { return true; }).has_value());
    }
}
}   // namespace

int main()
{
    test_roundtrips();
    test_threads();
    test_verify();
    test_packed_original();
    test_merge();
    test_check_source();
    test_merge_refusals();
    test_inspect_refusals();
    test_stops();
    return CHECK_DONE("recompress: ok");
}
