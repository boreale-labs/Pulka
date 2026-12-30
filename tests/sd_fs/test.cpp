// source/lantern_app/sd_fs.cpp over a scripted card: exFAT takes the 4 GiB file, FAT32 refuses it, a
// card with no room to try is left unknown, the probe file never stays; and what the setting makes of it.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <set>
#include <string>

#include "check.h"
#include "lantern_app/sd_fs.hpp"

using namespace lantern_app;

namespace
{
struct Card
{
    uint64_t           free = 64ull << 30;
    bool               takes_big = true;
    std::set<std::string> files{ "/sd/config/pulka/fs-probe.tmp" };   // a probe an earlier run left
    uint64_t           grown = 0;

    SdProbe probe()
    {
        SdProbe p;
        p.free_bytes = [this](const std::string&) { return free; };
        p.grow = [this](const std::string& path, uint64_t size) {
            files.insert(path);
            grown = size;
            return takes_big || size < FAT32_FILE_LIMIT;
        };
        p.remove = [this](const std::string& path) { files.erase(path); };
        return p;
    }
};

void probing()
{
    Card exfat;
    CHECK(probe_sd_fs("/sd/config/pulka", exfat.probe()) == SdFs::Exfat);
    CHECK(exfat.grown == FAT32_FILE_LIMIT && exfat.files.empty());

    Card fat;
    fat.takes_big = false;
    CHECK(probe_sd_fs("/sd/config/pulka", fat.probe()) == SdFs::Fat32);
    CHECK(fat.files.empty());   // the file made before the refusal is removed too

    Card tight;
    tight.free = FAT32_FILE_LIMIT;   // not even the spare: a refusal would prove nothing
    tight.takes_big = false;
    CHECK(probe_sd_fs("/sd/config/pulka", tight.probe()) == SdFs::Unknown);
    CHECK(tight.grown == 0 && tight.files.empty());
}

void wanted()
{
    CHECK(nup_split_wanted("auto", SdFs::Fat32));
    CHECK(nup_split_wanted("auto", SdFs::Unknown));   // when in doubt, parts: they work on both
    CHECK(!nup_split_wanted("auto", SdFs::Exfat));
    CHECK(nup_split_wanted("always", SdFs::Exfat));
    CHECK(!nup_split_wanted("never", SdFs::Fat32));
    CHECK(nup_split_wanted("anything else", SdFs::Fat32) && !nup_split_wanted("anything else", SdFs::Exfat));
}
}   // namespace

int main()
{
    probing();
    wanted();
    return CHECK_DONE("sd_fs");
}
