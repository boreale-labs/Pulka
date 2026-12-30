// homebrew/console_check.cpp: libounce's record found where its toolkit puts
// it, a libnx program without one unmarked, anything cut, foreign or newer
// unknown (never guessed), and what each may do on each console.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>
#include <vector>

#include "check.h"
#include "homebrew/console_check.hpp"
#include "program_head.hpp"

using namespace homebrew;

namespace
{
Built of(const std::string& s) { return built_for({ reinterpret_cast<const uint8_t*>(s.data()), s.size() }); }

void test_built_for()
{
    CHECK(of(program_head(2)) == Built::Switch2);
    CHECK(of(program_head(1)) == Built::Switch1);
    CHECK(of(program_head()) == Built::Unmarked);
    CHECK(of(program_head(3)) == Built::Unknown);   // a platform to come
    // "OUN0" elsewhere in the file is not the record.
    std::string stray = program_head();
    stray.replace(0x800, 4, "OUN0");
    CHECK(of(stray) == Built::Unmarked);
    // A libnx record to come is stepped over.
    std::string later = program_head(2);
    later.replace(0x180 + 0x40, 4, "LNY3");
    later.replace(0x180 + 0x4c, 5, std::string("OUN0\x02", 5));
    later.replace(0x180 + 0x51, 3, std::string(3, '\0'));
    CHECK(of(later) == Built::Switch2);
}

void test_not_told()
{
    CHECK(of("") == Built::Unknown);
    CHECK(of("NRO0demo-bytes") == Built::Unknown);
    CHECK(of(std::string(0x1000, '\0')) == Built::Unknown);
    std::string no_mod0 = program_head(2);
    no_mod0.replace(0x180, 4, "XXXX");
    CHECK(of(no_mod0) == Built::Unknown);
    // MOD0 out of the bytes read, at their very end, or an offset that wraps.
    std::string far = program_head(2);
    far.replace(4, 4, std::string("\x00\x20\x00\x00", 4));
    CHECK(of(far) == Built::Unknown);
    far.replace(4, 4, std::string("\x00\x10\x00\x00", 4));
    CHECK(of(far) == Built::Unknown);
    far.replace(4, 4, "\xff\xff\xff\xff");
    CHECK(of(far) == Built::Unknown);
    // Cut anywhere before the end of the record: unknown, not "unmarked".
    const std::string whole = program_head(2);
    for (size_t n = 0; n < 0x180 + 0x4c; n++)
        if (!CHECK(of(whole.substr(0, n)) == Built::Unknown)) break;
    CHECK(of(whole.substr(0, 0x180 + 0x4c)) == Built::Switch2);
}

void test_fit()
{
    CHECK(fit(Built::Switch2, Console::Switch1) == Fit::Refuse);
    CHECK(fit(Built::Switch2, Console::Switch2) == Fit::Ok);
    CHECK(fit(Built::Switch2, Console::Unknown) == Fit::Warn);
    for (const Built b : { Built::Switch1, Built::Unmarked }) {
        CHECK(fit(b, Console::Switch1) == Fit::Ok);
        CHECK(fit(b, Console::Switch2) == Fit::Warn);
        CHECK(fit(b, Console::Unknown) == Fit::Ok);
    }
    CHECK(fit(Built::Unknown, Console::Switch1) == Fit::Unsaid);
    CHECK(fit(Built::Unknown, Console::Switch2) == Fit::Warn);
}

void test_package()
{
    const std::vector<Built> both = { Built::Switch2, Built::Unmarked }, one = { Built::Switch2 }, none;
    CHECK(fit(both, Console::Switch1) == Fit::Ok && best_of(both, Console::Switch1) == Built::Unmarked);
    CHECK(fit(both, Console::Switch2) == Fit::Ok && best_of(both, Console::Switch2) == Built::Switch2);
    CHECK(fit(one, Console::Switch1) == Fit::Refuse);
    CHECK(fit(none, Console::Switch1) == Fit::Unsaid && best_of(none, Console::Switch1) == Built::Unknown);
    CHECK(is_program("/switch/x/x.nro") && is_program("/switch/.overlays/X.OVL"));
    CHECK(!is_program("/switch/x/x.txt") && !is_program("nro") && !is_program(""));
}
}   // namespace

int main()
{
    test_built_for();
    test_not_told();
    test_fit();
    test_package();
    return CHECK_DONE("homebrew console: the toolkit's record read, nothing guessed, what each console takes");
}
