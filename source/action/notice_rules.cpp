// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/notice_rules.hpp"

namespace notice_rules
{

notice_logic::Rules table()
{
    return notice_logic::Rules({
        // To do (activity/insight_notices).
        { .id = "updates", .tab = "library" },
        { .id = "dlcs", .tab = "library" },
        { .id = "wish.", .tab = "catalogue" },
        { .id = "downloads_failed", .tab = "downloads" },
        { .id = "sent.", .tab = "home" },
        { .id = "storage", .tab = "home", .ignorable = true },   // a card kept nearly full on purpose
        { .id = "server_backup", .tab = "connections", .ignorable = true },   // the kit's (action/app_backup_flow)
        // For information.
        { .id = "messages.", .tab = "catalogue" },
        { .id = "maintenance.", .tab = "catalogue" },   // the kit's (action/maintenance_flow)
        { .id = "companion.", .tab = "connections" },         // the kit's (action/companion_flow): another server to add
        { .id = "companion_moved.", .tab = "connections" },
        { .id = "new_games", .tab = "catalogue" },
        { .id = "out.", .tab = "catalogue" },
        { .id = "atlas_new.", .tab = "catalogue" },
        { .id = "trend.", .tab = "catalogue" },
        { .id = "atlas_data", .tab = "connections" },        // action/popular_flow: the data came in, or did not
        { .id = "sent_out.", .tab = "home" },
        { .id = "wishes.", .tab = "connections" },
        { .id = "missing_updates", .tab = "library" },
        { .id = "account.", .tab = "catalogue" },
        { .id = "downloads_done", .tab = "downloads" },
        { .id = "newer_files", .tab = "home" },
        // The kit's own: a build gone back from or installed, a newer
        // version, a component's, a report sent.
        { .id = "went_back", .tab = "about" },
        { .id = "component_", .tab = "connections" },
        { .id = "update", .tab = "about" },
        { .id = "installed", .tab = "about" },
        { .id = "upload", .tab = "about" },
    }, "home");
}

}   // namespace notice_rules
