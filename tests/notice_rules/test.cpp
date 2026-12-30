// action/notice_rules: each entry of the bell to the tab where it is dealt
// with (a tab of the main screen, as the other homebrews open it), their
// order, and the only one the user may ignore.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>
#include <vector>

#include "action/notice_rules.hpp"
#include "check.h"

using notice_logic::Level;

int main()
{
    const notice_logic::Rules rules = notice_rules::table();
    CHECK(rules.tab_of("updates") == "library" && rules.tab_of("dlcs") == "library" && rules.tab_of("missing_updates") == "library");
    CHECK(rules.tab_of("new_games") == "catalogue" && rules.tab_of("wish.0100000000010000") == "catalogue");
    CHECK(rules.tab_of("out.0100000000010000.20261102") == "catalogue");
    CHECK(rules.tab_of("atlas_new.0100000000010000.20261102") == "catalogue");
    CHECK(rules.tab_of("trend.0100000000010000.20261102") == "catalogue");
    CHECK(rules.tab_of("account.0123456789abcdef") == "catalogue");
    CHECK(rules.tab_of("downloads_failed") == "downloads" && rules.tab_of("downloads_done") == "downloads");
    CHECK(rules.tab_of("update") == "about" && rules.tab_of("went_back") == "about" && rules.tab_of("component_agent") == "connections" && rules.tab_of("server_backup") == "connections");
    CHECK(rules.tab_of("storage") == "home" && rules.tab_of("newer_files") == "home" && rules.tab_of("unknown") == "home");
    CHECK(rules.ignorable("storage") && !rules.ignorable("updates") && !rules.ignorable("wish.0100000000010000"));

    // The order is the table's, whatever sets them first.
    std::vector<std::string> read, acked;
    notice_logic::Saved      saved{ read, acked, true, []() { return std::string("2026-11-02"); } };
    notice_logic::Store      store(rules);
    for (const char* id : { "downloads_done", "new_games" }) store.set(saved, id, Level::Info, id, "");
    for (const char* id : { "storage", "wish.0100000000010000", "updates" }) store.set(saved, id, Level::Action, id, "");
    std::string order;
    for (const auto& item : store.visible()) order += item.id + " ";
    CHECK(order == "updates wish.0100000000010000 storage new_games downloads_done ");
    CHECK(store.tab_count("library") == 1 && store.tab_count("catalogue") == 1 && store.tab_count("downloads") == 0);
    return CHECK_DONE("notice_rules");
}
