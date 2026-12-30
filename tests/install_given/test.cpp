// install/given.cpp against a console in memory: a game installed from an NSP and from a game card image is read again
// as the very package it came from, with the little the console does not keep; a compressed package is not; the map
// round-trips, a newer schema is left alone; a content that is gone is said so; and what passed at the install is
// enough to make the map without asking the source twice.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <algorithm>

#include "../install/fake_console.hpp"
#include "../install/packages.hpp"
#include "check.h"
#include "install/given.hpp"

using namespace install;
using namespace test_install;

namespace
{
// A game with a program larger than what is compared of it: `distribution` 1 is a game card's.
Title game(bool compressed, uint8_t distribution, size_t program = 3u << 20)
{
    Title t = application(false);
    t.program = content_nca(0, program, "an invented game", distribution);
    t.control = content_nca(2, 300000, "its control", distribution);
    t.program_info = info_of(t.program, ContentType::Program, 0x11);
    t.control_info = info_of(t.control, ContentType::Control, 0x22);
    t.cnmt = packaged_cnmt(MetaType::Application, 0x0100000000010000ull, 0, {t.program_info, t.control_info});
    put_le32(t.cnmt.data() + 0x20 + 8, 0x0c000000);
    t.meta_nca = cnmt_nca(t.cnmt);
    const std::string p = content_id_hex(t.program_info.id), c = content_id_hex(t.control_info.id);
    t.files[0] = {content_id_hex(t.meta_id) + ".cnmt.nca", t.meta_nca};
    t.files[1] = compressed ? File{p + ".ncz", ncz_of(t.program)} : File{p + ".nca", t.program};
    t.files[2] = {c + ".nca", t.control};
    return t;
}

// A source that counts what is asked of it.
struct Counted : MemorySource
{
    using MemorySource::MemorySource;
    size_t reads = 0;
    Done   read(uint64_t offset, uint8_t* out, size_t n) override
    {
        reads++;
        return MemorySource::read(offset, out, n);
    }
};

struct Installed
{
    FakeConsole   console;
    bool          ok = false;
    Parsed<Given> given = fail("not installed");
    size_t        asked_again = 0;   // reads of the source made for the map alone
};

// The package installed through a HeadsSource, as Pulka does, then its map made.
void install_noted(Installed& out, const Bytes& package)
{
    out.console.space = 1u << 30;
    Counted     memory(package, 0x1000);
    HeadsSource src(memory);
    const auto  pkg = package_open(src);
    if (!pkg) return;
    Installer inst(src, *pkg, out.console, test_keys(), {SignaturePolicy::Off, false}, {});
    if (!inst.prepare() || !inst.run()) return;
    out.ok = true;
    const size_t before = memory.reads;
    out.given = note_given(src.size(), [&](uint64_t at, uint8_t* to, size_t n) { return src.recall(at, to, n); }, *pkg, out.console);
    out.asked_again = memory.reads - before;
}

Bytes read_back(const Given& g, Console& console, uint64_t offset, size_t n)
{
    Bytes out(n);
    if (!g.read(console, offset, out)) out.clear();
    return out;
}

void test_same_package()
{
    for (const bool card : {false, true}) {
        const Bytes package = card ? xci(game(false, 1)) : nsp(game(false, 0));
        Installed   i;
        install_noted(i, package);
        CHECK(i.ok);
        if (!CHECK(i.given)) continue;
        const Given& g = *i.given;
        CHECK(g.size == package.size() && g.whole());
        CHECK(g.contents().size() == 3);
        // The tables, the ticket and its certificate; a game card's image has its headers and a sector of each content's too.
        CHECK(!g.kept.empty() && g.kept.size() < (card ? 0x20000u : 0x1000u));
        CHECK(read_back(g, i.console, 0, package.size()) == package);
        // Any range, across pieces.
        for (const uint64_t at : {uint64_t{0}, uint64_t{0x1ff}, uint64_t{0x3fff}, package.size() / 2, package.size() - 0x333}) {
            const size_t n = (size_t)std::min<uint64_t>(0x5001, package.size() - at);
            CHECK(read_back(g, i.console, at, n) == Bytes(package.begin() + (long)at, package.begin() + (long)(at + n)));
        }
        CHECK(read_back(g, i.console, package.size() - 1, 2).empty());
        // The sectors that installing changed are kept, not read from the content.
        if (card) {
            bool differs = false;
            MemorySource again(package);
            const auto   opened = package_open(again);
            for (const auto& [id, bytes] : i.console.contents)
                if (const PackageFile* f = opened->content(id))
                    differs = differs || !std::equal(bytes.begin(), bytes.end(), package.begin() + (long)f->offset);
            CHECK(differs);
        }
        // What passed at the install was enough for an NSP: the source is not asked again for the tables nor the
        // contents' heads. A game card's image has zones that nothing reads at the install: those are asked for.
        CHECK(card ? i.asked_again > 0 : i.asked_again == 0);
    }
}

void test_not_given()
{
    // A compressed package is installed decompressed: nothing of its program is kept as it came.
    Installed z;
    install_noted(z, nsp(game(true, 0)));
    CHECK(z.ok && !z.given);
    // A content gone since (deleted, compressed, merged): said at the read, nothing made up.
    Installed   i;
    const Bytes package = nsp(game(false, 0));
    install_noted(i, package);
    if (CHECK(i.given)) {
        const auto      needed = i.given->contents();
        const ContentId program = std::max_element(needed.begin(), needed.end(), [](const auto& x, const auto& y) { return x.second < y.second; })->first;
        i.console.contents.erase(program);
        bool any_fails = false;
        for (uint64_t at = 0; at < package.size(); at += 0x10000) any_fails = any_fails || read_back(*i.given, i.console, at, 1).empty();
        CHECK(any_fails);
    }
    // A package of no known size has no map.
    FakeConsole  c;
    MemorySource src(package);
    CHECK(!note_given(0, [&](uint64_t at, uint8_t* to, size_t n) { return src.read(at, to, n); }, *package_open(src), c));
}

void test_from_the_source_again()
{
    // After a restart nothing passed through this source: the little needed is asked of it.
    const Bytes package = nsp(game(false, 0));
    Installed   i;
    install_noted(i, package);
    if (!CHECK(i.ok)) return;
    Counted    memory(package);
    const auto pkg = package_open(memory);
    const size_t before = memory.reads;
    const auto g = note_given(memory.size(), [&](uint64_t at, uint8_t* to, size_t n) { return memory.read(at, to, n); }, *pkg, i.console);
    CHECK(g && i.given && *g == *i.given);
    CHECK(memory.reads > before);
    // A source that fails then: no map.
    CHECK(!note_given(memory.size(), [](uint64_t, uint8_t*, size_t) -> Done { return fail("cut"); }, *pkg, i.console));
}

void test_written_and_read()
{
    Installed i;
    install_noted(i, nsp(game(false, 0)));
    if (!CHECK(i.given)) return;
    const std::string text = i.given->write();
    const auto        back = Given::parse(text);
    CHECK(back && *back == *i.given);
    CHECK(!Given::newer(text));
    // A newer schema is not read, and known as newer: its file is not written over.
    std::string newer = text;
    newer.replace(newer.find("\"schema\":1"), 10, "\"schema\":2");
    CHECK(!Given::parse(newer) && Given::newer(newer));
    // An unknown member is skipped.
    std::string more = text;
    more.insert(1, "\"later\":[1,2],");
    CHECK(Given::parse(more) && *Given::parse(more) == *i.given);
    // Not a map, a hole in it, a piece past the bytes kept.
    CHECK(!Given::parse("") && !Given::parse("[]") && !Given::parse("{\"schema\":1}"));
    Given hole = *i.given;
    hole.pieces.erase(hole.pieces.begin() + 1);
    CHECK(!hole.whole() && !Given::parse(hole.write()));
    Given past = *i.given;
    past.kept.resize(1);
    CHECK(!past.whole() && !Given::parse(past.write()));
}

}   // namespace

int main()
{
    test_same_package();
    test_not_given();
    test_from_the_source_again();
    test_written_and_read();
    return CHECK_DONE("given games: an NSP and a game card image read again as they came, a compressed one refused, the map kept and read back");
}
