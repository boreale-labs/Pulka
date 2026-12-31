// saves/restore.cpp: a save replaced by an archive over a journalled stand-in
// (what is not committed is lost, a commit takes so much at most): a failure
// or a power cut in the middle of the writing, a copy that cannot be made.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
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
    Outcome run() { return save_restore::run(c.save(), zip, kept, "mount failed", &why); }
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
}   // namespace

int main()
{
    test_done();
    test_nothing_without_a_copy();
    test_failure_in_the_middle();
    test_power_cut();
    return CHECK_DONE("save restore: done, copy first, failure and power cut in the middle passed");
}
