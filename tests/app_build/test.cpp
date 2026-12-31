// Host tests for source/util/app_build.cpp: the full build the app tells the
// agent, in the agent's format ("1.4.0+<commit>" for a release,
// "<release it leads to>-dev[.<pull request>]+<commit>" otherwise), and what
// is left out, in order, when the field that carries it is too small.
#include "check.h"

#include "util/app_build.hpp"

using app_build::text;

static void test_release()
{
    CHECK(text(true, "1.4.0", "", 0, "abcdef0", 24) == "1.4.0+abcdef0");
    CHECK(text(true, "1.4.0", "1.5.0", 668, "abcdef0", 24) == "1.4.0+abcdef0");   // the pull request is not a release's
    CHECK(text(true, "1.4.0", "", 0, "", 24) == "1.4.0");
}

static void test_development()
{
    CHECK(text(false, "1.4.0", "1.5.0", 668, "abcdef0", 24) == "1.5.0-dev.668+abcdef0");
    CHECK(text(false, "1.4.0", "1.5.0", 0, "abcdef0", 24) == "1.5.0-dev+abcdef0");
    CHECK(text(false, "1.4.0", "", 668, "abcdef0", 24) == "1.4.0-dev.668+abcdef0");   // no next version: its own
    CHECK(text(false, "1.4.0", "1.5.0", 668, "", 24) == "1.5.0-dev.668");
    CHECK(text(false, "1.4.0", "1.5.0", 0, "", 24) == "1.5.0-dev");
}

static void test_room()
{
    // The agent's Hello has 24 bytes: 23 characters, a five-digit pull request
    // and a short commit still fit.
    CHECK(text(false, "1.4.0", "1.5.0", 12345, "abcdef0", 24) == "1.5.0-dev.12345+abcdef0");
    CHECK(text(false, "1.4.0", "1.5.0", 12345, "abcdef0", 24).size() == 23);
    // One character more: the pull request goes first, then the commit, then the "-dev".
    CHECK(text(false, "1.4.0", "1.10.0", 12345, "abcdef0", 24) == "1.10.0-dev+abcdef0");
    CHECK(text(false, "1.4.0", "1.10.0", 12345, "abcdef0", 18) == "1.10.0-dev");
    CHECK(text(false, "1.4.0", "1.10.0", 12345, "abcdef0", 10) == "1.4.0");
    CHECK(text(true, "1.4.0", "", 0, "abcdef0", 8) == "1.4.0");
    CHECK(text(true, "1.4.0", "", 0, "abcdef0", 5).empty());   // not even the version: nothing, never half of it
    // The registry's 33 bytes hold the longest build with room to spare.
    CHECK(text(false, "10.10.10", "10.10.10", 123456, "abcdef0", 33) == "10.10.10-dev.123456+abcdef0");
}

int main()
{
    test_release();
    test_development();
    test_room();
    return CHECK_DONE("app_build release, development and field-size assertions passed");
}
