// download/advice: one step at most, true of this console, and none when there
// is nothing to do; and download/time_spent's causes, the same as the Lantern
// SDK's for the same download.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <initializer_list>

#include <lantern/transfers.hpp>

#include "check.h"
#include "download/advice.hpp"

using namespace download;

namespace
{
LinkSeen seen(Link link, int bars = 3)
{
    LinkSeen l;
    l.saw(link, bars);
    return l;
}

// A download at `mbs` megabytes a second.
TimeSpent at(double mbs)
{
    TimeSpent s;
    s.arriving = 100;
    s.bytes = (uint64_t)(mbs * 1e8);
    return s;
}

const LinkSeen WIFI = seen(Link::Wifi), CABLE = seen(Link::Wired), NONE;

void test_network()
{
    const Around one, two{ .switch2 = true }, album{ .album = true };
    const auto   say = [](double mbs, const LinkSeen& link, const Around& around) { return advice_for(Slow::Network, at(mbs), link, around); };
    CHECK(say(3, WIFI, one) == Advice::Band);
    CHECK(say(9, WIFI, one) == Advice::Cable);
    CHECK(say(9, WIFI, two) == Advice::Band);      // little for that console
    CHECK(say(30, WIFI, two) == Advice::None);     // a cable would hardly help
    CHECK(say(3, WIFI, album) == Advice::Album);   // what costs nothing first
    CHECK(say(9, WIFI, album) == Advice::Cable);   // it is not the connections then
    CHECK(say(11.2, CABLE, one) == Advice::Hundred && say(11.2, CABLE, two) == Advice::Hundred);
    CHECK(say(5, CABLE, one) == Advice::None && say(25, CABLE, one) == Advice::None);   // the line or the server: nothing to do here
    CHECK(say(3, NONE, one) == Advice::None);      // not known how it is connected: nothing said of the Wi-Fi
}

void test_others()
{
    const auto say = [](Slow slow, const Around& around = {}) { return advice_for(slow, at(5), WIFI, around); };
    CHECK(say(Slow::Early) == Advice::None && say(Slow::Nothing) == Advice::None && say(Slow::Server) == Advice::None);
    CHECK(say(Slow::Signal) == Advice::Closer);
    CHECK(say(Slow::Limited) == Advice::None && say(Slow::Limited, { .limit_ends = true }) == Advice::Until);
    CHECK(say(Slow::Busy) == Advice::Quieter && say(Slow::Cold) == Advice::Next);
    CHECK(say(Slow::Processing) == Advice::None && say(Slow::Processing, { .boost = false }) == Advice::Boost);
    CHECK(say(Slow::Storage) == Advice::Card);
    CHECK(say(Slow::Storage, { .internal = true }) == Advice::None && say(Slow::Storage, { .switch2 = true }) == Advice::None);
}

// The SDK's cause for what `s` measured.
std::optional<lantern::SlowCause> sdk(const TimeSpent& s)
{
    using lantern::SlowCause;
    const auto ms = [](double seconds) { return std::chrono::milliseconds((long long)(seconds * 1000)); };
    lantern::MeasuredDownload d;
    d.bytes = s.bytes;
    d.lasted = ms(s.total());
    d.spent_on(SlowCause::network) = ms(s.network() - s.limited - s.busy - s.cold);
    d.spent_on(SlowCause::limited) = ms(s.limited);
    d.spent_on(SlowCause::busy) = ms(s.busy);
    d.spent_on(SlowCause::cold) = ms(s.cold);
    d.spent_on(SlowCause::processing) = ms(s.processing);
    d.spent_on(SlowCause::storage) = ms(s.writing);
    return lantern::counts(d) ? lantern::slowed_by(d) : std::nullopt;
}

void test_as_the_sdk()
{
    CHECK(ENOUGH_BYTES == lantern::counted_bytes && ENOUGH_SECONDS == lantern::counted_time.count());
    const auto same = [](Slow slow) -> std::optional<lantern::SlowCause> {
        switch (slow) {
            case Slow::Early:
            case Slow::Nothing: return std::nullopt;
            case Slow::Limited: return lantern::SlowCause::limited;
            case Slow::Busy: return lantern::SlowCause::busy;
            case Slow::Cold: return lantern::SlowCause::cold;
            case Slow::Processing: return lantern::SlowCause::processing;
            case Slow::Storage: return lantern::SlowCause::storage;
            default: return lantern::SlowCause::network;
        }
    };
    int named = 0;
    for (const uint64_t bytes : { 199'999'999ull, 200'000'000ull })
        for (const double network : { 0., 40., 70., 300. })
            for (const double limited : { 0., 0.5, 1. })
                for (const double busy : { 0., 0.5 })
                    for (const double processing : { 0., 30., 200. })
                        for (const double writing : { 0., 30., 900. }) {
                            TimeSpent s;
                            s.bytes = bytes;
                            s.arriving = network;
                            s.limited = network * limited;
                            s.busy = limited < 1 ? network * busy : 0;
                            s.processing = processing;
                            s.writing = writing;
                            const Slow slow = slowed_by(s, WIFI);
                            CHECK(same(slow) == sdk(s));
                            named += same(slow).has_value();
                        }
    CHECK(named > 20);
}
}   // namespace

int main()
{
    test_network();
    test_others();
    test_as_the_sdk();
    return CHECK_DONE("download advice: the step for each cause, the causes as the Lantern SDK counts them, passed");
}
