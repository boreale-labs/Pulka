// saves/restore.cpp: a save replaced by an archive over a journalled stand-in
// (what is not committed is lost, a commit takes so much at most): a failure
// or a power cut in the middle of the writing, a copy that cannot be made.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <cstdint>
#include <filesystem>
#include <string>

#include "check.h"
#include "fs.hpp"
#include "saves/archive.hpp"
#include "saves/restore.hpp"
#include "temp_dir.hpp"

namespace stdfs = std::filesystem;
using save_restore::Outcome;

namespace
{
struct Console
{
    std::string committed, working;
    int         commits = 0, mounts = 0;
    int         fail_from = 0, fail_to = 0;   // the commits refused, 1-based
    int         cut_at = 0;                   // the power goes before this commit
    bool        cut = false;
    int         no_write_mount = 0;
    uintmax_t   journal = 0;                  // the most one commit takes (0: anything)

    uintmax_t changed() const
    {
        uintmax_t n = 0;
        for (const auto& e : stdfs::recursive_directory_iterator(working)) {
            if (!e.is_regular_file()) continue;
            const auto was = committed / stdfs::relative(e.path(), working);
            if (!stdfs::exists(was) || fs::read(was.string()) != fs::read(e.path().string())) {
                const uintmax_t before = stdfs::exists(was) ? stdfs::file_size(was) : 0;
                n += e.file_size() > before ? e.file_size() - before : e.file_size();
            }
        }
        return n;
    }

    // The note on the card and the save's size: kept across a cut, as the card is.
    bool     noted = false, no_mark = false, can_extend = true;
    uint64_t size = 0, extended = 0;   // 0: the console does not say
    std::string target;

    save_restore::Save with_extras()
    {
        save_restore::Save out = save();
        out.space = [this](uint64_t* s, uint64_t* j) {
            *s = size;
            *j = journal;
            return size != 0;
        };
        out.extend = [this](uint64_t want) {
            if (can_extend) extended = want;
            return can_extend;
        };
        out.mark = [this](const std::string& sha) {
            if (no_mark) return save_restore::Mark::Failed;
            if (noted) return save_restore::Mark::Already;
            noted = true;
            target = sha;
            return save_restore::Mark::Made;
        };
        out.unmark = [this]() {
            if (!cut) noted = false;   // no power, nothing removed
        };
        out.no_room = "no room";
        out.mark_failed = "not noted";
        return out;
    }

    save_restore::Save save()
    {
        return {
            [this](bool writable, std::string* root) {
                if (cut || (writable && no_write_mount)) return false;
                mounts++;
                stdfs::remove_all(working);
                stdfs::copy(committed, working, stdfs::copy_options::recursive);
                *root = working + "/";
                return true;
            },
            [this]() {
                commits++;
                if (cut_at && commits >= cut_at) cut = true;
                if (cut || (commits >= fail_from && commits <= fail_to)) return false;
                if (journal && changed() > journal) return false;
                stdfs::remove_all(committed);
                stdfs::copy(working, committed, stdfs::copy_options::recursive);
                return true;
            },
            []() {},
        };
    }
};

std::string filled(size_t n, unsigned seed)
{
    std::string s;
    s.reserve(n);
    for (size_t i = 0; i < n; i++) s += (char)('a' + (int)((((unsigned)i + seed) * 7919u) % 26u));
    return s;
}

// A console with an old save, and an archive of a new one, `size` bytes each in one large file.
struct Stage
{
    TempDir     t{"save_restore"};
    Console     c;
    std::string zip = t.path() + "/new.zip", kept = t.path() + "/kept.zip", why;
    std::string old_bytes, new_bytes;

    explicit Stage(size_t size)
    {
        c.committed = t.path() + "/committed";
        c.working = t.path() + "/working";
        old_bytes = filled(size, 1);
        new_bytes = filled(size, 2);
        fs::make_dirs(c.committed + "/slot");
        fs::write(c.committed + "/slot/progress.bin", old_bytes);
        fs::write(c.committed + "/only_old.dat", "old");
        const std::string src = t.path() + "/src";
        fs::make_dirs(src + "/slot");
        fs::write(src + "/slot/progress.bin", new_bytes);
        fs::write(src + "/only_new.dat", "new");
        CHECK(save_archive::zip_dir(src, zip, nullptr, &why));
    }
    Outcome run() { return save_restore::run(c.with_extras(), zip, kept, "mount failed", &why); }
    bool    is_old() const
    {
        return fs::read(c.committed + "/slot/progress.bin") == old_bytes && stdfs::exists(c.committed + "/only_old.dat") &&
               !stdfs::exists(c.committed + "/only_new.dat");
    }
    bool is_new() const
    {
        return fs::read(c.committed + "/slot/progress.bin") == new_bytes && !stdfs::exists(c.committed + "/only_old.dat") &&
               stdfs::exists(c.committed + "/only_new.dat");
    }
    bool kept_is_old()
    {
        std::string w;
        const std::string was = t.path() + "/was";
        fs::make_dirs(was);
        return save_archive::unzip_to(kept, was, nullptr, nullptr, &w) && fs::read(was + "/slot/progress.bin") == old_bytes;
    }
};

constexpr size_t SMALL = 1000, LARGE = 3 * save_restore::STEP + 100;

void test_done()
{
    Stage s(SMALL);
    CHECK(s.run() == Outcome::Done && s.is_new() && s.kept_is_old());
    CHECK(s.c.commits == 1);   // small: one commit, a cut leaves the old save
    Stage l(LARGE);
    l.c.journal = save_restore::STEP + 200 * 1024;   // a file larger than the journal
    CHECK(l.run() == Outcome::Done && l.is_new());
}

void test_nothing_without_a_copy()
{
    Stage s(SMALL);
    s.kept = s.t.path() + "/no/such/folder/kept.zip";
    CHECK(s.run() == Outcome::Untouched && s.is_old() && s.c.commits == 0 && !s.why.empty());
    Stage b(SMALL);
    fs::write(b.zip, "no zip");
    CHECK(b.run() == Outcome::Untouched && b.is_old() && b.c.mounts == 0);
    Stage m(SMALL);
    m.c.no_write_mount = 1;
    CHECK(m.run() == Outcome::Untouched && m.is_old() && m.why == "mount failed");
}

void test_failure_in_the_middle()
{
    Stage s(LARGE);
    s.c.fail_from = s.c.fail_to = 3;   // a commit inside the large file
    CHECK(s.run() == Outcome::PutBack && s.is_old() && !s.why.empty());
    Stage d(LARGE);
    d.c.fail_from = 3;
    d.c.fail_to = 1000;   // the console refuses everything from then on
    CHECK(d.run() == Outcome::Broken && d.kept_is_old());
    Stage a(SMALL);
    a.c.fail_from = 1;
    a.c.fail_to = 1000;
    CHECK(a.run() == Outcome::Untouched && a.is_old());
}

void test_power_cut()
{
    // Small: whatever the moment, the old save is whole.
    Stage s(SMALL);
    s.c.cut_at = 1;
    s.run();
    CHECK(s.is_old());
    // Large: the save may be half written, the copy on the card is whole.
    Stage l(LARGE);
    l.c.cut_at = 3;
    l.run();
    CHECK(!l.is_new() && l.kept_is_old());
}
void test_note()
{
    Stage s(SMALL);
    CHECK(s.run() == Outcome::Done && !s.c.noted && !s.c.target.empty());
    Stage f(LARGE);
    f.c.fail_from = f.c.fail_to = 3;
    CHECK(f.run() == Outcome::PutBack && !f.c.noted);
    Stage b(LARGE);
    b.c.fail_from = 3;
    b.c.fail_to = 1000;
    CHECK(b.run() == Outcome::Broken && b.c.noted);
    Stage m(SMALL);
    m.c.no_mark = true;
    CHECK(m.run() == Outcome::Untouched && m.is_old() && m.c.commits == 0 && m.why == "not noted");
    // One left by an earlier cut stays until a restore succeeds.
    Stage a(LARGE);
    a.c.noted = true;
    a.c.fail_from = a.c.fail_to = 3;
    CHECK(a.run() == Outcome::PutBack && a.c.noted);
    a.c.fail_from = a.c.fail_to = 0;
    CHECK(a.run() == Outcome::Done && !a.c.noted);
}

// The power goes before each commit in turn: at the next start the note says so, or the save is whole.
void test_cut_at_every_step()
{
    for (int at = 1;; at++) {
        Stage s(LARGE);
        s.c.cut_at = at;
        s.run();
        if (!s.c.cut) break;   // past the last commit
        CHECK(s.c.noted && s.kept_is_old());
        s.c.cut = false;
        s.c.cut_at = 0;
        const save_restore::Left left = save_restore::look(s.c.save(), s.kept, s.c.target);
        CHECK(left != save_restore::Left::NoCopy && left != save_restore::Left::Unreadable);
        CHECK((left == save_restore::Left::AsBefore) == s.is_old());
        CHECK((left == save_restore::Left::Restored) == s.is_new());
        // Put back from the copy, over whatever the cut left.
        CHECK(save_restore::run(s.c.with_extras(), s.kept, s.t.path() + "/again.zip", "mount failed", &s.why) == Outcome::Done);
        CHECK(s.is_old() && !s.c.noted);
    }
}

void test_look()
{
    Stage s(SMALL);
    CHECK(s.run() == Outcome::Done);
    CHECK(save_restore::look(s.c.save(), s.kept, s.c.target) == save_restore::Left::Restored);
    CHECK(save_restore::look(s.c.save(), s.t.path() + "/gone.zip", s.c.target) == save_restore::Left::NoCopy);
    fs::write(s.c.committed + "/slot/progress.bin", "played on");
    CHECK(save_restore::look(s.c.save(), s.kept, s.c.target) == save_restore::Left::Changed);
    s.c.cut = true;
    CHECK(save_restore::look(s.c.save(), s.kept, s.c.target) == save_restore::Left::Unreadable);
}

void test_journal_and_room()
{
    CHECK(save_restore::step_for(0) == save_restore::STEP);
    CHECK(save_restore::step_for(1024 * 1024) == 512 * 1024);
    CHECK(save_restore::step_for(4096) == 32 * 1024);
    Stage small(LARGE);   // a journal smaller than the default step
    small.c.journal = 256 * 1024;
    small.c.size = 64 * 1024 * 1024;
    CHECK(small.run() == Outcome::Done && small.is_new() && small.c.extended == 0);
    Stage wide(LARGE);    // a journal that takes it all: one commit, a cut leaves the old save
    wide.c.journal = 16 * 1024 * 1024;
    wide.c.size = 64 * 1024 * 1024;
    CHECK(wide.run() == Outcome::Done && wide.c.commits == 1);
    Stage grown(LARGE);
    grown.c.size = 1024 * 1024;
    CHECK(grown.run() == Outcome::Done && grown.c.extended >= LARGE && grown.c.extended % (1024 * 1024) == 0);
    Stage full(LARGE);
    full.c.size = 1024 * 1024;
    full.c.can_extend = false;
    CHECK(full.run() == Outcome::Untouched && full.is_old() && !full.c.noted && full.why == "no room");
    Stage tight(SMALL);   // the estimate alone asks for more: written all the same
    tight.c.size = 4096;
    tight.c.can_extend = false;
    CHECK(tight.run() == Outcome::Done);
}
}   // namespace

int main()
{
    test_done();
    test_nothing_without_a_copy();
    test_failure_in_the_middle();
    test_power_cut();
    test_note();
    test_cut_at_every_step();
    test_look();
    test_journal_and_room();
    return CHECK_DONE("save restore: done, copy first, failure and power cut in the middle passed");
}
