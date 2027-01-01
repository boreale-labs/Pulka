// boreale_folders: the paths kept under the earlier folder, and when the agent
// would wait for PlayGuard.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "check.h"
#include "fs.hpp"
#include "temp_dir.hpp"
#include "util/boreale_folders.hpp"

int main()
{
    TempDir           t("folders");
    const std::string before = t.path() + "/config/pulka", now = t.path() + "/config/boreale/pulka";
    fs::make_dirs(now + "/themes/mine");
    fs::write(now + "/config.json", "{\"theme_file\":\"" + before + "/themes/mine/theme.theme\",\"later\":\"" + before + "-backup/x\"}");
    fs::write(now + "/themes/mine/theme.theme", "background_image = sdmc:" + before + "/themes/mine/day.jpg\n");
    fs::write(now + "/queue.json", "{\"jobs\":[]}");

    CHECK(boreale_folders::rewrite_paths(now, before) == 2);
    CHECK(fs::read(now + "/config.json") == "{\"theme_file\":\"" + now + "/themes/mine/theme.theme\",\"later\":\"" + before + "-backup/x\"}");
    CHECK(fs::read(now + "/themes/mine/theme.theme") == "background_image = sdmc:" + now + "/themes/mine/day.jpg\n");
    CHECK(fs::read(now + "/queue.json") == "{\"jobs\":[]}");
    CHECK(boreale_folders::rewrite_paths(now, before) == 0);   // once

    const std::string pg = t.path() + "/config/playguard", pg_now = t.path() + "/config/boreale/playguard";
    CHECK(!boreale_folders::agent_waits(pg, pg_now));   // no PlayGuard
    fs::make_dirs(pg);
    CHECK(!boreale_folders::agent_waits(pg, pg_now));   // nothing the agent reads
    fs::write(pg + "/sync.conf.tmp", "schema=1\n");
    CHECK(boreale_folders::agent_waits(pg, pg_now));
    fs::make_dirs(pg_now);
    fs::write(pg_now + "/sync.conf", "schema=1\n");
    CHECK(!boreale_folders::agent_waits(pg, pg_now));   // moved
    fs::make_dirs(pg + "/nand");
    CHECK(boreale_folders::agent_waits(pg, pg_now));   // a move cut half-way
    return CHECK_DONE("boreale_folders");
}
