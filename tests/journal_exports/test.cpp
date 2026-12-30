// util/journal_exports: the journals exported to logs/exports/ moved to
// exports/, none over a file already there, the old folder removed once empty
// and kept with what the user put in it; nothing to do the second time.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <filesystem>
#include <string>

#include "check.h"
#include "util/journal_exports.hpp"
#include "util/paths.hpp"

namespace
{
namespace fs = std::filesystem;

const fs::path ROOT = fs::temp_directory_path() / "pulka_journal_exports";
const fs::path FROM = ROOT / "logs/exports";
const fs::path TO   = ROOT / "exports";

void put(const fs::path& p, const std::string& text)
{
    fs::create_directories(p.parent_path());
    CHECK(paths::atomic_write(p.string(), text));
}

std::string get(const fs::path& p)
{
    std::string text;
    paths::read_file(p.string(), text);
    return text;
}

size_t move() { return journal_exports::move(FROM.string(), TO.string()); }

void test_moved()
{
    fs::remove_all(ROOT);
    put(FROM / "journal-20261101-101500.txt", "one");
    put(FROM / "journal-20261102-101500.txt", "two");
    put(TO / "journal-20261102-101500.txt", "already there");
    CHECK(move() == 2);
    CHECK(get(TO / "journal-20261101-101500.txt") == "one");
    CHECK(get(TO / "journal-20261102-101500.txt") == "already there");
    CHECK(get(TO / "journal-20261102-101500.1.txt") == "two");
    CHECK(!fs::exists(FROM) && fs::exists(ROOT / "logs"));
    CHECK(move() == 0);   // again: nothing left to do
}

void test_kept()
{
    // What the export did not write stays, and its folder with it.
    fs::remove_all(ROOT);
    put(FROM / "journal-20261101-101500.txt", "one");
    put(FROM / "notes.txt", "mine");
    CHECK(move() == 1);
    CHECK(get(FROM / "notes.txt") == "mine" && get(TO / "journal-20261101-101500.txt") == "one");
}

void test_none()
{
    // No old folder: none made. An empty one goes.
    fs::remove_all(ROOT);
    CHECK(move() == 0 && !fs::exists(TO));
    fs::create_directories(FROM);
    CHECK(move() == 0 && !fs::exists(FROM) && !fs::exists(TO));
    fs::remove_all(ROOT);
}
}   // namespace

int main()
{
    test_moved();
    test_kept();
    test_none();
    return CHECK_DONE("journal_exports");
}
