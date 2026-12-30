// download/time_spent: the shares, the link seen, and what is named as holding a download back: nothing without
// enough to go by, a deduction told from a measure.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "download/time_spent.hpp"

using namespace download;

namespace
{
TimeSpent of(double answer, double arriving, double processing, double writing, double other = 0, uint64_t bytes = 1'000'000'000)
{
    TimeSpent s;
    s.bytes = bytes;
    s.answer = answer;
    s.arriving = arriving;
    s.processing = processing;
    s.writing = writing;
    s.other = other;
    return s;
}

LinkSeen wifi(int bars)
{
    LinkSeen l;
    l.saw(Link::Wifi, bars);
    return l;
}

void test_named()
{
    const LinkSeen good = wifi(3), none;
    CHECK(slowed_by(of(5, 80, 10, 5), good) == Slow::Network);
    CHECK(slowed_by(of(5, 80, 10, 5), none) == Slow::Network);       // the link not known
    CHECK(slowed_by(of(60, 25, 10, 5), good) == Slow::Server);       // mostly its answers
    CHECK(slowed_by(of(60, 25, 10, 5), wifi(1)) == Slow::Signal);    // a weak signal delays them too
    CHECK(slowed_by(of(5, 80, 10, 5), wifi(0)) == Slow::Signal);
    CHECK(slowed_by(of(5, 80, 10, 5), wifi(2)) == Slow::Network);
    CHECK(slowed_by(of(1, 9, 80, 10), wifi(0)) == Slow::Processing);   // the signal is weak, and not what is waited for
    CHECK(slowed_by(of(1, 9, 10, 80), good) == Slow::Storage);
    CHECK(slowed_by(of(5, 35, 30, 30), good) == Slow::Nothing);
}

// The server's own word goes before what would be deduced, and counts for the time it was true.
void test_said()
{
    const auto said = [](double limited, double busy, double cold) {
        TimeSpent s = of(60, 25, 10, 5);
        s.limited = limited;
        s.busy = busy;
        s.cold = cold;
        return s;
    };
    CHECK(slowed_by(said(85, 0, 0), wifi(1)) == Slow::Limited);   // whatever the signal
    CHECK(slowed_by(said(0, 85, 0), wifi(3)) == Slow::Busy);
    CHECK(slowed_by(said(0, 0, 70), wifi(3)) == Slow::Cold);
    CHECK(slowed_by(said(40, 0, 0), wifi(1)) == Slow::Nothing);   // half of it, no cause takes 70 %
    CHECK(slowed_by(said(10, 0, 0), wifi(1)) == Slow::Signal);
    CHECK(shares_text(said(40, 20, 0)) == "network 85 % (answers 60 %, limited 40 %, busy 20 %, cold 0 %), processing 10 %, writing 5 %, other 0 %");
}

void test_enough()
{
    const LinkSeen good = wifi(3);
    CHECK(slowed_by(TimeSpent{}, LinkSeen{}) == Slow::Early);
    CHECK(slowed_by(of(0, 59, 0, 0), good) == Slow::Early);                        // not a minute
    CHECK(slowed_by(of(0, 100, 0, 0, 0, 199'999'999), good) == Slow::Early);       // not 200 MB
    CHECK(slowed_by(of(0, 60, 0, 0, 0, 200'000'000), good) == Slow::Network);
    // 70 % of all the time, what is none of the three counted.
    CHECK(slowed_by(of(0, 70, 20, 10), good) == Slow::Network);
    CHECK(slowed_by(of(0, 69, 20, 11), good) == Slow::Nothing);
    CHECK(slowed_by(of(0, 80, 5, 5, 40), good) == Slow::Nothing);
}

void test_link()
{
    LinkSeen l;
    CHECK(l.link() == Link::Unknown && !l.bars());
    l.saw(Link::Unknown, 3);
    CHECK(l.link() == Link::Unknown);
    l.saw(Link::Wifi, 3);
    l.saw(Link::Wifi, 1);
    CHECK(l.link() == Link::Wifi && l.bars() == 1);   // the lower of the two in the middle
    l.saw(Link::Wifi, 3);
    CHECK(l.bars() == 3);
    l.saw(Link::Wifi, 9);                             // out of what the console gives
    CHECK(l.bars() == 3);
    LinkSeen cable;
    cable.saw(Link::Wired, 0);
    CHECK(cable.link() == Link::Wired && !cable.bars());
    // It changed on the way: not known.
    l += cable;
    CHECK(l.link() == Link::Unknown && !l.bars());
}

void test_sums()
{
    TimeSpent s = of(1, 2, 3, 4, 10, 100);
    s += of(1, 2, 3, 4, 10, 100);
    CHECK(s.bytes == 200 && s.network() == 6 && s.processing == 6 && s.writing == 8 && s.total() == 40 && s.rate() == 5);
    CHECK(TimeSpent{}.rate() == 0);
    CHECK(shares_text(of(10, 40, 30, 15, 5)) == "network 50 % (answers 10 %), processing 30 %, writing 15 %, other 5 %");
    CHECK(shares_text(TimeSpent{}) == "network 0 % (answers 0 %), processing 0 %, writing 0 %, other 0 %");
}
}   // namespace

int main()
{
    test_named();
    test_said();
    test_enough();
    test_link();
    test_sums();
    return CHECK_DONE("time spent: shares, link, what holds a download back passed");
}
