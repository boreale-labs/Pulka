// source/core/parental.c over a fake pctl, and source/util/free_comm.cpp: what
// the console's "communicating with others" restriction lets Pulka do.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <switch.h>

#include "check.h"
#include "util/free_comm.hpp"

using free_comm::State;

namespace
{
struct Console
{
    Result session = 0, setting_rc = 0, lifted_rc = 0;
    bool   restricted = false, lifted = false;
    int    opened = 0, closed = 0;
} console;

State with(Console c)
{
    console = c;
    const State state = free_comm::now();
    CHECK(console.opened == 1);
    CHECK(console.closed == (console.session ? 0 : 1));   // never left open: pctl:a takes a single session
    return state;
}
}   // namespace

extern "C" {
Result pctlInitialize(void)
{
    console.opened++;
    return console.session;
}
void   pctlExit(void) { console.closed++; }
Result pctlGetCurrentSettings(PctlRestrictionSettings* settings)
{
    // The two others restricted: neither is the one that counts here.
    if (!console.setting_rc) *settings = { 7, true, console.restricted };
    return console.setting_rc;
}
Result pctlIsRestrictionTemporaryUnlocked(bool* flag)
{
    if (!console.lifted_rc) *flag = console.lifted;
    return console.lifted_rc;
}
}

int main()
{
    CHECK(with({}) == State::open);
    CHECK(with({ .restricted = true }) == State::restricted);
    CHECK(with({ .restricted = true, .lifted = true }) == State::lifted);
    CHECK(with({ .lifted = true }) == State::open);

    // What cannot be read refuses, unless what could be read is enough.
    CHECK(with({ .session = 0xF601 }) == State::unreadable);
    CHECK(with({ .setting_rc = 0xF601, .lifted_rc = 0xF601 }) == State::unreadable);
    CHECK(with({ .setting_rc = 0xF601 }) == State::unreadable);
    CHECK(with({ .setting_rc = 0xF601, .lifted = true }) == State::lifted);
    CHECK(with({ .lifted_rc = 0xF601, .restricted = true }) == State::restricted);
    CHECK(with({ .lifted_rc = 0xF601 }) == State::open);

    CHECK(free_comm::allows(State::open) && free_comm::allows(State::lifted));
    CHECK(!free_comm::allows(State::restricted) && !free_comm::allows(State::unreadable));

    // allowed() keeps an answer a few seconds; now() always asks the console.
    CHECK(with({ .restricted = true }) == State::restricted);
    console = {};
    CHECK(!free_comm::allowed() && console.opened == 0);
    CHECK(free_comm::now() == State::open && console.opened == 1);
    CHECK(free_comm::allowed() && console.opened == 1);
    return CHECK_DONE("free_comm");
}
