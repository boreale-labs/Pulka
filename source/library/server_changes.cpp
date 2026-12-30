// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/server_changes.hpp"

namespace library
{

ServerChanges server_changes(const std::vector<lantern_kit::Server>& before, const std::vector<lantern_kit::Server>& now)
{
    ServerChanges out;
    out.any = before.size() != now.size();
    for (size_t i = 0; i < before.size(); i++) {
        const lantern_kit::Server& was = before[i];
        const lantern_kit::Server* is = lantern_kit::find_server(now, was.id);
        if (!is) {
            out.left.push_back(was);
            out.stale.push_back(was.id);
            out.any = true;
            continue;
        }
        if (!was.uid.empty() && is->uid.empty()) out.left.push_back(was);
        const bool moved = was.lan_url != is->lan_url || was.wan_url != is->wan_url || was.connection != is->connection;
        if (moved) out.moved.push_back(was.id);
        if (moved || was.uid != is->uid || was.name != is->name) out.stale.push_back(was.id);
        if (moved || was.uid != is->uid || was.name != is->name || was.elsewhere != is->elsewhere || i >= now.size() || now[i].id != was.id)
            out.any = true;
    }
    return out;
}

}   // namespace library
