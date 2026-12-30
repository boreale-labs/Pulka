// install/package.cpp and install/installer.cpp against a console in
// memory: an NSP, an NSZ and an XCI built here installed whole (contents
// registered byte for byte, the content meta record ncm keeps, the
// application record, the ticket); what prepare() refuses before writing
// anything (a missing content, no room, a newer system, a ticket without its
// certificate); and a failure or a cancel at every step of run() leaving the
// console as it was, a content meta record it replaced put back.
// With PULKA_WRITE_SEEDS=1, the packages are written to
// build/seeds/ as the fuzzer's seeds (tests/fuzz/install_package/corpus).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <thread>

#include "../install/fake_console.hpp"
#include "../install/packages.hpp"
#include "check.h"
#include "install/installer.hpp"
#include "install/package.hpp"
#include "install/relay_source.hpp"

using namespace install;
using namespace test_install;

namespace
{
// Why an install step failed; "" when it did not.
template <class T> std::string error_of(const std::expected<T, std::string>& r) { return r ? "" : r.error(); }

void write_seed(const std::string& name, const Bytes& b)
{
    if (!std::getenv("PULKA_WRITE_SEEDS")) return;
    std::filesystem::create_directories("build/seeds");
    std::ofstream(std::string("build/seeds/") + name, std::ios::binary).write((const char*)b.data(), (long)b.size());
}


struct Run
{
    bool        prepared = false, ok = false, stopped_compressed = false;
    std::string why;
    std::map<uint64_t, bool> programs;
};

Run install(FakeConsole& console, const Bytes& package, InstallOptions options = {SignaturePolicy::Off, false},
            InstallCallbacks cb = {})
{
    Run          r;
    MemorySource src(package, 0x1000);
    const auto   pkg = package_open(src);
    if (!pkg) {
        r.why = pkg.error();
        return r;
    }
    Installer inst(src, *pkg, console, test_keys(), options, std::move(cb));
    const Done prepared = inst.prepare();
    r.prepared = prepared.has_value();
    r.why = error_of(prepared);
    if (r.prepared) {
        const Done ran = inst.run();
        r.ok = ran.has_value();
        r.why = error_of(ran);
        r.stopped_compressed = inst.stopped_at_compressed();
        r.programs = inst.programs();
    }
    return r;
}

void check_installed(FakeConsole& c, const Title& t)
{
    CHECK(c.contents.size() == 3);
    CHECK(c.contents[t.program_info.id] == t.program);
    CHECK(c.contents[t.control_info.id] == t.control);
    CHECK(c.contents[t.meta_id] == t.meta_nca);
    CHECK(c.held.empty());
    const MetaKey key{0x0100000000010000ull, 0, MetaType::Application};
    const auto    rec = c.get_meta(key);
    if (CHECK(rec)) {
        const auto meta = cnmt_parse(t.cnmt);
        ContentInfo mc = info_of(t.meta_nca, ContentType::Meta, 0x44);
        mc.id = t.meta_id;
        CHECK(*rec == cnmt_install_record(*meta, mc));
    }
    CHECK(c.app_records.size() == 1 && c.app_records[0].first == 0x0100000000010000ull);
    // The console is told once, after the record: a game has no update version to launch at.
    CHECK(c.changed.size() == 1 && c.changed[0].first == 0x0100000000010000ull && c.changed[0].second == 0);
    CHECK(c.tickets.size() == 1 && c.tickets[0].first.size() == 0x2c0 && c.tickets[0].second.size() == 0x700);
}

// ---------------------------------------------------------------- tests

void test_packages()
{
    for (bool compressed : {false, true}) {
        const Title t = application(compressed);
        write_seed(compressed ? "nsz" : "nsp", nsp(t));
        write_seed(compressed ? "xcz" : "xci", xci(t));
        for (const Bytes& pkg : {nsp(t), xci(t)}) {
            FakeConsole c;
            uint64_t    last = 0, total = 0;
            InstallCallbacks cb;
            cb.progress = [&](uint64_t done, uint64_t all, const std::string&) {
                CHECK(done >= last);
                last = done;
                total = all;
            };
            const Run r = install(c, pkg, {SignaturePolicy::Off, false}, cb);
            CHECK(r.prepared && r.ok);
            if (!r.ok) fprintf(stderr, "  %s\n", r.why.c_str());
            check_installed(c, t);
            CHECK(total == t.program.size() + t.control.size() + t.meta_nca.size() && last == total);
            // Again: everything is there, nothing to write; the record set anew.
            const Run again = install(c, pkg);
            CHECK(again.ok);
            CHECK(c.contents.size() == 3 && c.app_records.size() == 2);
        }
    }
    // A game card image cut short, as the tools that trim one leave it (no
    // empty space after the last file, nor the padding that rounds it up),
    // installs like the whole one; so does one with the card's empty space
    // (0xFF) after the last file.
    {
        const Title t = application();
        Bytes       trimmed = xci(t), padded = xci(t);
        while (trimmed.size() > 1 && trimmed.back() == 0) trimmed.pop_back();
        padded.resize(padded.size() + 0x5000, 0xff);
        CHECK(trimmed.size() < padded.size());
        for (const Bytes& pkg : {trimmed, padded}) {
            FakeConsole c;
            const Run   r = install(c, pkg, {SignaturePolicy::Off, false});
            CHECK(r.prepared && r.ok);
            if (!r.ok) fprintf(stderr, "  %s\n", r.why.c_str());
            check_installed(c, t);
        }
    }
    // The package's kind.
    const Title  t = application();
    MemorySource a(nsp(t)), b(xci(t));
    CHECK(package_open(a)->kind == PackageKind::Nsp);
    CHECK(package_open(b)->kind == PackageKind::Xci);
    CHECK(package_open(b)->tickets().size() == 1);
    MemorySource junk(stream(0x400, "junk"));
    CHECK(!package_open(junk));

    // A secure partition said to be empty: its files have no bounds to be
    // checked against, so the image is refused, not opened without the check.
    Bytes          card = xci(t);
    const uint64_t root = le64(card.data() + 0x130);
    uint8_t*       secure = card.data() + root + PFS_BASE_HEADER + 0x40;
    const uint64_t at = root + pfs_header_size(std::span(card).subspan(root))->size + le64(secure);
    put_le64(secure + 8, 0);
    put_le32(secure + 20, 0);
    put_le64(card.data() + at + PFS_BASE_HEADER + 8, 1ull << 40);
    MemorySource hollow(card);
    CHECK(!package_open(hollow));
}

// A title whose content meta lists more control NCAs than programs (a second
// and a third control beside the one program). Goldleaf once crashed on such a
// package; here every content is written and registered like any other.
void test_several_controls()
{
    Title t = application();
    std::vector<ContentInfo> infos = {t.program_info, t.control_info};
    size_t extras = 0;
    for (uint8_t i = 0; i < 2; i++) {
        const Bytes extra = content_nca(2, 0x600 + 0x100u * i, i ? "control-c" : "control-b");
        extras += extra.size();
        infos.push_back(info_of(extra, ContentType::Control, (uint8_t)(0x23 + i)));
        t.files.push_back({content_id_hex(infos.back().id) + ".nca", extra});
    }
    t.cnmt = packaged_cnmt(MetaType::Application, 0x0100000000010000ull, 0, infos);
    put_le32(t.cnmt.data() + 0x20 + 8, 0x0c000000);
    t.meta_nca = cnmt_nca(t.cnmt);
    t.files[0] = {content_id_hex(t.meta_id) + ".cnmt.nca", t.meta_nca};
    for (const Bytes& pkg : {nsp(t), xci(t)}) {
        FakeConsole c;
        uint64_t    last = 0, total = 0;
        InstallCallbacks cb;
        cb.progress = [&](uint64_t done, uint64_t all, const std::string&) { last = done; total = all; };
        const Run r = install(c, pkg, {SignaturePolicy::Off, false}, cb);
        CHECK(r.prepared && r.ok);
        if (!r.ok) fprintf(stderr, "  %s\n", r.why.c_str());
        CHECK(c.contents.size() == 5);   // the meta, the program, three controls
        for (const ContentInfo& i : infos) CHECK(c.contents.count(i.id) == 1);
        CHECK(c.held.empty() && c.app_records.size() == 1 && c.tickets.size() == 1);
        CHECK(total == last && total == t.meta_nca.size() + t.program.size() + t.control.size() + extras);
        // Again: nothing to write, the record set anew.
        const Run again = install(c, pkg);
        CHECK(again.ok && c.contents.size() == 5);
    }
}

void test_prepare_refuses()
{
    const Title t = application();
    // A content the package lacks.
    Title missing = t;
    missing.files.erase(missing.files.begin() + 2);
    FakeConsole c1;
    Run         r = install(c1, nsp(missing));
    CHECK(!r.prepared && r.why.find("lacks") != std::string::npos);
    CHECK(c1.contents.empty() && c1.held.empty());
    // Made for Switch 2 (platform 1 in its cnmt): refused before anything is written; platform 0 is
    // the Switch's and installs.
    Title switch2 = t;
    switch2.cnmt[0xd] = 1;
    switch2.meta_nca = cnmt_nca(switch2.cnmt);
    switch2.files[0].data = switch2.meta_nca;
    FakeConsole c0;
    r = install(c0, nsp(switch2));
    CHECK(!r.prepared && r.why.find("Switch 2") != std::string::npos);
    CHECK(c0.contents.empty() && c0.held.empty() && c0.app_records.empty());
    // ...unless the console has it already.
    FakeConsole c2;
    c2.contents[t.control_info.id] = t.control;
    CHECK(install(c2, nsp(missing)).ok);
    // No room.
    FakeConsole c3;
    c3.space = t.program.size();
    r = install(c3, nsp(t));
    CHECK(!r.prepared && r.why.find("space") != std::string::npos);
    // The margin: the smallest space that installs leaves SPACE_MARGIN over.
    {
        uint64_t lo = 0, hi = 1ull << 40;   // lo fails, hi installs
        while (hi - lo > 1) {
            const uint64_t mid = lo + (hi - lo) / 2;
            FakeConsole    c;
            c.space = mid;
            (install(c, nsp(t)).ok ? hi : lo) = mid;
        }
        FakeConsole at;
        at.space = hi;
        CHECK(install(at, nsp(t)).ok);
        FakeConsole below;
        below.space = hi - 1;
        r = install(below, nsp(t));
        CHECK(!r.prepared && r.why.find("not enough free space") != std::string::npos);
        CHECK(r.why.find("1 MiB more") != std::string::npos);
        CHECK(hi > SPACE_MARGIN && hi - SPACE_MARGIN < (1u << 20) * 64);   // the package itself is small
    }
    // A newer system than the console's: refused, unless told to ignore it.
    const Title newer = application(false, (13u << 26));
    FakeConsole c4;
    r = install(c4, nsp(newer));
    CHECK(!r.prepared && r.why.find("13.0.0") != std::string::npos);
    FakeConsole c5;
    r = install(c5, nsp(newer), {SignaturePolicy::Off, true});
    CHECK(r.ok);
    const auto rec = c5.get_meta(MetaKey{0x0100000000010000ull, 0, MetaType::Application});
    CHECK(rec && le32(rec->data() + 8 + 8) == 0);
    // A ticket without its certificate.
    Title no_cert = t;
    no_cert.files.pop_back();
    FakeConsole c6;
    r = install(c6, nsp(no_cert));
    CHECK(!r.prepared && r.why.find("certificate") != std::string::npos);
    // No content meta at all.
    FakeConsole c7;
    r = install(c7, archive(PfsKind::Pfs0, {t.files[1]}));
    CHECK(!r.prepared);
}

void test_signatures()
{
    const Title t = application();
    FakeConsole c1;
    Run         r = install(c1, nsp(t), {SignaturePolicy::Require, false});
    CHECK(!r.ok && r.why.find("not signed by Nintendo") != std::string::npos);
    CHECK(c1.contents.empty() && c1.held.empty());
    // Asked: once yes, the rest of the package is taken.
    int              asked = 0;
    InstallCallbacks yes;
    yes.accept_signature = [&](const std::string&) { return ++asked > 0; };
    FakeConsole c2;
    CHECK(install(c2, nsp(t), {SignaturePolicy::Ask, false}, yes).ok);
    CHECK(asked == 1);
    InstallCallbacks no;
    no.accept_signature = [](const std::string&) { return false; };
    FakeConsole c3;
    CHECK(!install(c3, nsp(t), {SignaturePolicy::Ask, false}, no).ok);
    CHECK(c3.contents.empty());
}

// A program stored compressed and not signed by Nintendo is a rebuilt game: said
// when the install stops at it, and noted by base game once installed. A plain
// unsigned one is not; official compressed ones (signed) are not either, which
// the tests' signing key cannot make, so the line is the signature's.
void test_rebuilt()
{
    const uint64_t base = 0x0100000000010000ull;
    const Title    packed = application(false, 0x0c000000, true), plain = application();
    FakeConsole    c1;
    Run            r = install(c1, nsp(packed), {SignaturePolicy::Require, false});
    CHECK(!r.ok && r.stopped_compressed && r.why.find("not signed by Nintendo") != std::string::npos);
    FakeConsole c2;
    r = install(c2, nsp(plain), {SignaturePolicy::Require, false});
    CHECK(!r.ok && !r.stopped_compressed);
    FakeConsole c3;
    r = install(c3, nsp(packed), {SignaturePolicy::Off, false});
    CHECK(r.ok && r.programs.size() == 1 && r.programs.at(base));
    FakeConsole c4;
    r = install(c4, nsp(plain), {SignaturePolicy::Off, false});
    CHECK(r.ok && r.programs.size() == 1 && !r.programs.at(base));
}

void test_undo()
{
    const Title   t = application(true);
    const MetaKey key{0x0100000000010000ull, 0, MetaType::Application};
    const Bytes   before = stream(0x40, "an older record");
    // A failure at each call of each step: the console as it was.
    for (const char* step : {"create", "write", "register", "ticket", "set_meta", "commit", "record"})
        for (int n = 1; n <= 4; n++) {
            FakeConsole c;
            c.meta[FakeConsole::key(key)] = before;
            c.fail_at = step;
            c.fail_n = n;
            const Run r = install(c, nsp(t));
            if (c.calls < n) {   // the step happens fewer times than that
                CHECK(r.ok);
                continue;
            }
            CHECK(r.prepared && !r.ok);
            CHECK(r.why.find("injected") != std::string::npos);
            CHECK(c.contents.empty());
            CHECK(c.held.empty());
            CHECK(c.meta.size() == 1 && c.meta[FakeConsole::key(key)] == before);
        }
    // Cancelled from the progress callback, midway.
    FakeConsole       c;
    std::atomic<bool> stop{false};
    InstallCallbacks  cb;
    cb.cancel = &stop;
    cb.progress = [&](uint64_t done, uint64_t, const std::string&) {
        if (done > 0x6000) stop = true;
    };
    const Run r = install(c, nsp(t), {SignaturePolicy::Off, false}, cb);
    CHECK(!r.ok && r.why == "cancelled");
    CHECK(c.contents.empty() && c.held.empty() && c.meta.empty());
    // A broken content (a byte changed): its hash says so, the rest undone.
    Title broken = application();
    broken.files[2].data[0x4100] ^= 1;
    FakeConsole cb2;
    const Run   rb = install(cb2, nsp(broken));
    CHECK(!rb.ok && rb.why.find("SHA-256") != std::string::npos);
    CHECK(cb2.contents.empty() && cb2.held.empty());
}
// Paused halfway through the program, then started again from the journal
// (as after a restart): the contents registered are kept, a .nca goes on
// where it stood, a .ncz starts again; cancelled then, every run is undone.
// A point of resume is kept only for what the console has on the card: the placeholder is flushed first, and when
// the console cannot say so, no point is kept (the content starts again).
void test_flush_before_checkpoint()
{
    const Title t = application(false);
    const Bytes pkg = nsp(t);
    const std::string program = content_id_hex(t.program_info.id);
    for (bool flush_fails : {false, true}) {
        FakeConsole       c;
        if (flush_fails) {
            c.fail_at = "flush";
            c.fail_n = 1;
        }
        std::atomic<bool> pause{false};
        Journal           journal;
        uint64_t          program_start = UINT64_MAX;
        InstallCallbacks  cb;
        cb.pause = &pause;
        cb.journal = [&](const Journal& j) { journal = j; };
        cb.progress = [&](uint64_t done, uint64_t, const std::string& content) {
            if (content.compare(0, program.size(), program) != 0) return;
            if (program_start == UINT64_MAX) program_start = done;
            if (done - program_start >= 0x5000) pause = true;
        };
        MemorySource src(pkg, 0x1000);
        auto         opened = package_open(src);
        if (!CHECK(opened)) return;
        Installer first(src, *opened, c, test_keys(), {SignaturePolicy::Off, false}, cb);
        CHECK(first.prepare());
        const Done ran = first.run();
        CHECK(!ran && first.paused());
        if (!flush_fails) {
            // The point kept is on the card.
            if (CHECK(journal.writing == t.program_info.id && journal.at)) CHECK(c.flushed[t.program_info.id] >= journal.at->offset);
        } else {
            // Not on the card: no point, no placeholder, the program is written again from its start.
            CHECK(!journal.writing && !journal.at && c.held.empty());
        }
    }
}

void test_pause_resume()
{
    for (bool compressed : {false, true}) {
        const Title t = application(compressed);
        const Bytes pkg = nsp(t);
        const std::string program = content_id_hex(t.program_info.id);

        FakeConsole       c;
        std::atomic<bool> pause{false};
        Journal           journal;
        int               journals = 0;
        uint64_t          program_start = UINT64_MAX;
        InstallCallbacks  cb;
        cb.pause = &pause;
        cb.journal = [&](const Journal& j) {
            journal = j;
            journals++;
        };
        cb.progress = [&](uint64_t done, uint64_t, const std::string& content) {
            if (content.compare(0, program.size(), program) != 0) return;
            if (program_start == UINT64_MAX) program_start = done;
            if (done - program_start >= 0x5000) pause = true;
        };
        MemorySource src(pkg, 0x1000);
        auto         opened = package_open(src);
        if (!CHECK(opened)) return;
        Installer first(src, *opened, c, test_keys(), {SignaturePolicy::Off, false}, cb);
        CHECK(first.prepare());
        const Done ran = first.run();
        CHECK(!ran && first.paused() && error_of(ran) == "paused");
        CHECK(journals >= 2);   // the meta content registered, then the pause
        // What came before the program is registered (the meta content first).
        const auto& reg = journal.registered;
        CHECK(!reg.empty() && reg[0] == t.meta_id);
        // (A small .ncz's program may come out in one piece, before the pause.)
        CHECK(compressed || std::find(reg.begin(), reg.end(), t.program_info.id) == reg.end());
        CHECK(c.contents.size() == reg.size() && c.meta.empty() && c.app_records.empty());
        if (!compressed) {
            // The .nca is kept where it stood.
            CHECK(journal.writing == t.program_info.id && journal.at && journal.at->offset >= 0x5000);
            CHECK(c.held.count(t.program_info.id) == 1);
        } else {
            // A .ncz's placeholder is of no use: gone, written again from its start.
            CHECK(!journal.writing && !journal.at && c.held.empty());
        }

        // Started again, from a journal kept on the SD card: done.
        InstallCallbacks cb2;
        uint64_t         last = 0, total = 0;
        cb2.progress = [&](uint64_t done, uint64_t all, const std::string&) {
            CHECK(done >= last);
            last = done;
            total = all;
        };
        MemorySource src2(pkg, 0x1000);
        Installer    second(src2, *package_open(src2), c, test_keys(), {SignaturePolicy::Off, false}, cb2);
        second.resume_from(journal);
        CHECK(second.prepare());
        const Done again = second.run();
        if (!CHECK(again)) fprintf(stderr, "  %s\n", error_of(again).c_str());
        check_installed(c, t);
        CHECK(last == total);
        CHECK(compressed ? second.resumed_bytes() == 0 : second.resumed_bytes() == journal.at->offset);

        // Paused, then cancelled: what both runs did goes.
        FakeConsole       c3;
        std::atomic<bool> pause3{false}, cancel3{false};
        Journal           j3;
        InstallCallbacks  cb3;
        cb3.pause = &pause3;
        cb3.journal = [&](const Journal& j) { j3 = j; };
        program_start = UINT64_MAX;
        cb3.progress = [&](uint64_t done, uint64_t, const std::string& content) {
            if (content.compare(0, program.size(), program) != 0) return;
            if (program_start == UINT64_MAX) program_start = done;
            if (done - program_start >= 0x5000) pause3 = true;
        };
        MemorySource src3(pkg, 0x1000);
        Installer    third(src3, *package_open(src3), c3, test_keys(), {SignaturePolicy::Off, false}, cb3);
        CHECK(third.prepare() && !third.run() && third.paused());
        InstallCallbacks cancelling;
        cancel3 = true;
        cancelling.cancel = &cancel3;
        MemorySource src4(pkg, 0x1000);
        Installer    fourth(src4, *package_open(src4), c3, test_keys(), {SignaturePolicy::Off, false}, cancelling);
        fourth.resume_from(j3);
        const Done prepared = fourth.prepare();
        const Done cancelled = prepared ? fourth.run() : prepared;
        CHECK(prepared && !cancelled && !fourth.paused() && error_of(cancelled) == "cancelled");
        CHECK(c3.contents.empty() && c3.held.empty() && c3.meta.empty());
    }

    // A source that stops by itself on the pause (a download cut at once,
    // HttpSource saying "cancelled"): paused, nothing undone.
    for (const char* says : { "aborted", "cancelled" }) {
        struct Stopping : MemorySource
        {
            using MemorySource::MemorySource;
            std::atomic<bool>* pause = nullptr;
            const char*        says = "";
            Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
            {
                if (length > 0x3000) {
                    *pause = true;
                    return fail(says);
                }
                return MemorySource::stream(offset, length, sink);
            }
        };
        const Title       t = application();
        const Bytes       pkg = nsp(t);
        FakeConsole       c;
        std::atomic<bool> pause{false};
        Stopping          src(pkg, 0x1000);
        src.pause = &pause;
        src.says = says;
        InstallCallbacks cb;
        cb.pause = &pause;
        Installer inst(src, *package_open(src), c, test_keys(), {SignaturePolicy::Off, false}, cb);
        const Done prepared = inst.prepare();
        const Done ran = prepared ? inst.run() : prepared;
        CHECK(prepared && !ran && inst.paused() && error_of(ran) == "paused");
        CHECK(!c.contents.empty());   // the meta content stays
    }

    // The same on the tickets, every content written: paused too, and the
    // next run has nothing left to write.
    {
        struct AtTicket : MemorySource
        {
            using MemorySource::MemorySource;
            std::atomic<bool>* pause = nullptr;
            Done read(uint64_t offset, uint8_t* out, size_t n) override
            {
                if (pause && n == 0x2c0) {
                    *pause = true;
                    return fail("cancelled");
                }
                return MemorySource::read(offset, out, n);
            }
        };
        const Title       t = application();
        FakeConsole       c;
        std::atomic<bool> pause{false};
        AtTicket          src(nsp(t), 0x1000);
        src.pause = &pause;
        Journal          kept;
        InstallCallbacks cb;
        cb.pause = &pause;
        cb.journal = [&](const Journal& j) { kept = j; };
        Installer  inst(src, *package_open(src), c, test_keys(), {SignaturePolicy::Off, false}, cb);
        const Done prepared = inst.prepare();
        const Done ran = prepared ? inst.run() : prepared;
        CHECK(prepared && !ran && inst.paused() && error_of(ran) == "paused");
        const size_t written = c.contents.size();
        CHECK(written >= 3 && c.tickets.empty() && c.app_records.empty());
        src.pause = nullptr;
        Installer again(src, *package_open(src), c, test_keys(), {SignaturePolicy::Off, false});
        again.resume_from(kept);
        CHECK(again.prepare() && again.bytes_to_write() == 0 && again.run());
        CHECK(c.contents.size() == written && c.tickets.size() == 1 && c.app_records.size() == 1);
    }

    // A journal whose placeholder went meanwhile (cleaned up): the content
    // is written again from its start.
    {
        const Title t = application();
        Journal     j;
        j.writing = t.program_info.id;
        j.at = ContentStream::Checkpoint{0x4100, t.program.size(), {}};
        FakeConsole  c;
        MemorySource src(nsp(t), 0x1000);
        Installer    inst(src, *package_open(src), c, test_keys(), {SignaturePolicy::Off, false});
        inst.resume_from(j);
        CHECK(inst.prepare() && inst.run());
        check_installed(c, t);
    }
}

// A server's copy of a package, lost at a byte of it.
struct Lost final : MemorySource
{
    Lost(Bytes b, uint64_t at) : MemorySource(std::move(b), 0x1000), lost_at(at) {}
    Done read(uint64_t offset, uint8_t* out, size_t n) override
    {
        if (offset + n > lost_at) return fail("transport: connection reset");
        return MemorySource::read(offset, out, n);
    }
    Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        const uint64_t here = std::min(length, lost_at > offset ? lost_at - offset : 0);
        if (here)
            if (const Done r = MemorySource::stream(offset, here, sink); !r) return r;
        return here == length ? Done{} : fail("transport: connection reset");
    }
    uint64_t lost_at;
};

// `first` lost at `at`, then `second` whole, then nobody.
Run install_from_two(FakeConsole& console, const Bytes& first, uint64_t at, const Bytes& second, InstallCallbacks cb = {},
                     std::vector<std::string>* wrong = nullptr)
{
    bool        begun = false;
    RelaySource src(first.size(), [&](const RelaySource::Failure* failed) -> std::expected<Supply, std::string> {
        if (failed && failed->wrong && wrong) wrong->push_back(failed->id);
        if (failed && failed->id == "home" && !failed->doubt) return std::unexpected(failed->why);
        if (!std::exchange(begun, true)) return Supply{ "club", std::make_unique<Lost>(first, at) };
        return Supply{ "home", std::make_unique<MemorySource>(second, 0x1000) };
    });
    Run          r;
    const auto   pkg = package_open(src);
    if (!pkg) {
        r.why = pkg.error();
        return r;
    }
    Installer  inst(src, *pkg, console, test_keys(), { SignaturePolicy::Off, false }, std::move(cb));
    const Done prepared = inst.prepare();
    r.prepared = prepared.has_value();
    r.why = error_of(prepared);
    if (!prepared) return r;
    const Done ran = inst.run();
    r.ok = ran.has_value();
    r.why = error_of(ran);
    return r;
}

// A server lost at any byte: the install goes on from the other one without stopping, a compressed content too.
void test_goes_on_elsewhere()
{
    for (const bool compressed : { false, true }) {
        const Title t = application(compressed);
        const Bytes package = nsp(t);
        for (uint64_t at = 0; at <= package.size(); at += 997) {
            FakeConsole      c;
            uint64_t         last = 0;
            InstallCallbacks cb;
            cb.progress = [&](uint64_t done, uint64_t, const std::string&) {
                CHECK(done >= last);   // nothing written twice
                last = done;
            };
            const Run r = install_from_two(c, package, at, package, cb);
            if (!CHECK(r.ok)) fprintf(stderr, "  lost at %llu: %s\n", (unsigned long long)at, r.why.c_str());
            check_installed(c, t);
        }
    }
}

// Where the bytes of `file` begin in `package`.
uint64_t offset_of(const Bytes& package, const Bytes& file)
{
    return (uint64_t)(std::search(package.begin(), package.end(), file.begin(), file.end()) - package.begin());
}

// The same title, its content meta named after its hash as a real one is.
Title named(Title t)
{
    Sha256 sha;
    sha.update(t.meta_nca);
    const auto digest = sha.digest();
    std::copy_n(digest.begin(), t.meta_id.size(), t.meta_id.begin());
    t.files[0].name = content_id_hex(t.meta_id) + ".cnmt.nca";
    return t;
}

// One gave wrong bytes: the content is written again from the other, whether the first gave it all or was lost on the way.
void test_wrong_bytes_elsewhere()
{
    for (const bool compressed : { false, true }) {
        const Title    t = named(application(compressed));
        const Bytes    package = nsp(t);
        const uint64_t program = offset_of(package, t.files[1].data);
        Bytes          damaged = package;
        damaged[program + NCA_FULL_HEADER + (compressed ? 0x100 : 0x900)] ^= 0x40;
        for (const uint64_t at : { (uint64_t)package.size(), program + NCA_FULL_HEADER + 0x1000 }) {
            FakeConsole              c;
            uint64_t                 done = 0, total = 0;
            InstallCallbacks         cb;
            std::vector<std::string> wrong;
            cb.progress = [&](uint64_t now, uint64_t all, const std::string&) {
                done = now;
                total = all;
            };
            const Run r = install_from_two(c, damaged, at, package, cb, &wrong);
            if (!CHECK(r.ok)) fprintf(stderr, "  %s\n", r.why.c_str());
            check_installed(c, t);
            CHECK(done == total);
            CHECK(wrong == (at == package.size() ? std::vector<std::string>{ "club" } : std::vector<std::string>{}));
        }
        // Wrong everywhere: refused, nothing left
        FakeConsole c;
        const Run   r = install_from_two(c, damaged, package.size(), damaged);
        CHECK(!r.ok && c.contents.empty() && c.held.empty());
    }
}

// A console that refuses is not a server that is wrong: nothing is asked again.
void test_console_failure_is_not_the_bytes()
{
    const Title              t = application();
    const Bytes              package = nsp(t);
    FakeConsole              c;
    std::vector<std::string> wrong;
    c.fail_at = "write";
    c.fail_n = 3;
    const Run r = install_from_two(c, package, package.size(), package, {}, &wrong);
    CHECK(!r.ok && r.why.contains("injected: write") && wrong.empty());
    CHECK(c.contents.empty() && c.held.empty());
}

// A content meta whose bytes are damaged is read again elsewhere; one that is only not named after its bytes is taken.
void test_content_meta_elsewhere()
{
    const Title t = named(application());
    const Bytes package = nsp(t);
    Bytes       damaged = package;
    damaged[offset_of(package, t.meta_nca) + t.meta_nca.size() - 1] ^= 1;
    FakeConsole              c;
    std::vector<std::string> wrong;
    CHECK(install_from_two(c, damaged, package.size(), package, {}, &wrong).ok);
    CHECK(c.contents[t.meta_id] == t.meta_nca && wrong == std::vector<std::string>{ "club" });
    // Named otherwise everywhere: nobody is wrong
    const Title odd = application();
    FakeConsole other;
    wrong.clear();
    CHECK(install_from_two(other, nsp(odd), UINT64_MAX, nsp(odd), {}, &wrong).ok && wrong.empty());
}

// Taken up with another package of the same version: a content of the first one that this one does not have goes.
void test_other_package_leaves_nothing()
{
    const Title  t = application();
    FakeConsole  c;
    const ContentId stray = id_of(0x77);
    c.contents[stray] = { 1, 2, 3 };
    c.contents[t.control_info.id] = t.control;
    c.contents[id_of(0x66)] = { 4 };   // not this job's
    Journal j;
    j.registered = { t.control_info.id, stray };
    MemorySource src(nsp(t), 0x1000);
    Installer    inst(src, *package_open(src), c, test_keys(), { SignaturePolicy::Off, false });
    inst.resume_from(j);
    CHECK(inst.prepare() && inst.run());
    CHECK(!c.contents.contains(stray) && c.contents.contains(id_of(0x66)));
    c.contents.erase(id_of(0x66));
    check_installed(c, t);
}

// Where the time went: the console's writes apart from the work on the bytes.
void test_times()
{
    const Title  t = application();
    FakeConsole  c;
    // Far slower than the work on the bytes, also with sanitizers on a busy machine.
    c.slow = std::chrono::milliseconds(100);
    MemorySource src(nsp(t), 0x1000);
    Installer    inst(src, *package_open(src), c, test_keys(), {SignaturePolicy::Off, false});
    CHECK(inst.times().writes == 0 && inst.times().writing == 0);
    CHECK(inst.prepare() && inst.run());
    const InstallTimes& s = inst.times();
    // The content meta, written whole from memory, is not among them.
    CHECK(s.writes > 0 && s.written == t.program.size() + t.control.size());
    CHECK(s.writing >= 0.01 * (double)s.writes && s.processing > 0 && s.processing < s.writing);
}

}   // namespace

int main()
{
    test_packages();
    test_several_controls();
    test_prepare_refuses();
    test_signatures();
    test_rebuilt();
    test_undo();
    test_pause_resume();
    test_flush_before_checkpoint();
    test_goes_on_elsewhere();
    test_wrong_bytes_elsewhere();
    test_console_failure_is_not_the_bytes();
    test_content_meta_elsewhere();
    test_other_package_leaves_nothing();
    test_times();
    return CHECK_DONE("install transaction: NSP, NSZ and XCI installed; refusals before writing; every failure undone; paused, resumed, cancelled, gone on from another server passed");
}
