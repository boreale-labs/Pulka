// lantern_app/measured: a download as Pulka measured it, given to the SDK: the wait split by what the server said, the
// link and its strength, the storage, and the same cause named on both sides.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "lantern_app/measured.hpp"

using namespace std::chrono_literals;
using download::LinkSeen;
using download::TimeSpent;
using lantern::SlowCause;
using lantern_app::measured_of;

namespace
{
TimeSpent slow_network()
{
    TimeSpent s;
    s.bytes = 1'800'000'000;
    s.answer = 9;
    s.arriving = 150;
    s.processing = 14;
    s.writing = 12;
    s.other = 5;
    return s;
}

LinkSeen seen(download::Link link, int bars)
{
    LinkSeen l;
    l.saw(link, bars);
    return l;
}

void test_times()
{
    const auto m = measured_of(slow_network(), seen(download::Link::Wifi, 2), false);
    CHECK(m.bytes == 1'800'000'000);
    CHECK(m.lasted == 190s);
    CHECK(m.spent[(size_t)SlowCause::network] == 159s);
    CHECK(m.spent[(size_t)SlowCause::processing] == 14s);
    CHECK(m.spent[(size_t)SlowCause::storage] == 12s);
    CHECK(m.spent[(size_t)SlowCause::limited] == 0s);
    CHECK(lantern::counts(m));
    CHECK(lantern::slowed_by(m) == SlowCause::network);
}

void test_said_by_the_server()
{
    TimeSpent s = slow_network();
    s.limited = 140;
    s.busy = 4;
    s.cold = 3;
    const auto m = measured_of(s, {}, false);
    CHECK(m.lasted == 190s);
    CHECK(m.spent[(size_t)SlowCause::network] == 12s);
    CHECK(m.spent[(size_t)SlowCause::limited] == 140s);
    CHECK(m.spent[(size_t)SlowCause::busy] == 4s);
    CHECK(m.spent[(size_t)SlowCause::cold] == 3s);
    CHECK(lantern::slowed_by(m) == SlowCause::limited);
    // The clocks' rounding never makes a time negative.
    s.limited = 159.0001;
    s.busy = s.cold = 0;
    CHECK(measured_of(s, {}, false).spent[(size_t)SlowCause::network] == 0s);
}

void test_where()
{
    auto m = measured_of(slow_network(), seen(download::Link::Wifi, 1), false);
    CHECK(m.link == lantern::TransferLink::wifi && m.bars == 1);
    CHECK(m.storage == lantern::TransferStorage::card);
    m = measured_of(slow_network(), seen(download::Link::Wired, 0), true);
    CHECK(m.link == lantern::TransferLink::wired && !m.bars);
    CHECK(m.storage == lantern::TransferStorage::internal);
    m = measured_of(slow_network(), {}, true);   // the console did not say
    CHECK(m.link == lantern::TransferLink::unknown && !m.bars);
    LinkSeen both = seen(download::Link::Wifi, 3);
    both += seen(download::Link::Wired, 0);       // docked on the way
    m = measured_of(slow_network(), both, true);
    CHECK(m.link == lantern::TransferLink::unknown && !m.bars);
}

void test_nothing_measured()
{
    const auto m = measured_of({}, {}, false);   // all of it fetched ahead
    CHECK(m.bytes == 0 && m.lasted == 0s);
    CHECK(!lantern::counts(m));
}
}   // namespace

int main()
{
    test_times();
    test_said_by_the_server();
    test_where();
    test_nothing_measured();
    return CHECK_DONE("lantern measured: times, what the server said, link and storage passed");
}
