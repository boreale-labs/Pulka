// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/without_server.hpp"

#include <map>
#include <mutex>

#include "util/klog.hpp"

namespace lantern_app
{
namespace
{
using Clock = std::chrono::steady_clock;

std::mutex                               s_lock;
std::map<std::string, Clock::time_point> s_away;   // by the server's uid: when it last did not answer
bool                                     s_nearby = false;
Nearby                                   s_find;
Nearby                                   s_link;   // set while two consoles are linked
}   // namespace

void let_nearby(bool on, Nearby find)
{
    const std::lock_guard g(s_lock);
    s_nearby = on;
    if (find) s_find = std::move(find);
    klog::debug("download", "without the server: consoles nearby {}", on ? "may be asked" : "are not asked");
}

bool nearby_let()
{
    const std::lock_guard g(s_lock);
    return s_nearby;
}

void set_link(Nearby find)
{
    const std::lock_guard g(s_lock);
    klog::debug("download", "without the server: direct link {}", find ? "up, its console is asked" : "down");
    s_link = std::move(find);
}

bool linked()
{
    const std::lock_guard g(s_lock);
    return (bool)s_link;
}

bool without_wanted(bool setting)
{
    return setting || linked();
}

std::vector<PeerAddress> nearby_for(const Permit& permit)
{
    Nearby find;
    {
        const std::lock_guard g(s_lock);
        if ((!s_nearby && !s_link) || !permit || !permit->peers) return {};
        find = s_link ? s_link : s_find;
    }
    auto found = find ? find(std::string(permit->uid)) : std::vector<PeerAddress>{};
    klog::info("download", "without the server: {} console(s) nearby share for it", found.size());
    return found;
}

const char* const SERVER_BACK = "the server answers again";
const char* const NOBODY = "away: the server does not answer, and nobody else gives this file";

bool opens_some(const Permit& permit, std::int64_t now)
{
    return permit && permit->good(now) && (!permit->mirrors.empty() || (permit->peers && (nearby_let() || linked())));
}

bool opens(const Permit& permit, const std::string& sha256, std::int64_t now)
{
    const auto digest = lantern::digest_from_hex(sha256);
    const bool may = digest && opens_some(permit, now) && permit->lists(*digest);
    klog::verbose("download", "without the server: {}", may ? "its permit opens the file" : !permit ? "no permit kept" : !permit->good(now) ? "the permit is over"
                                                        : !opens_some(permit, now) ? "no mirror takes the permit, and no console nearby is asked" : "the permit has not this file");
    return may;
}

void note_away(const std::string& uid, bool away)
{
    const std::lock_guard g(s_lock);
    if (away) s_away[uid] = Clock::now();
    else s_away.erase(uid);
}

bool lately_away(const std::string& uid)
{
    const std::lock_guard g(s_lock);
    const auto            it = s_away.find(uid);
    return it != s_away.end() && Clock::now() - it->second < AWAY_FOR;
}

}   // namespace lantern_app
