// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "saves/restore.hpp"

#include <cstdio>
#include <vector>

#include "saves/archive.hpp"
#include "util/klog.hpp"

namespace save_restore
{
namespace
{
bool same_as(const Save& save, const std::string& zip, const std::string& mount_failed, std::string* why)
{
    std::string root;
    if (!save.mount(false, &root)) {
        *why = mount_failed;
        return false;
    }
    const bool same = save_archive::matches(zip, root, why);
    save.unmount();
    return same;
}

// The save emptied and `zip` written in it. In steps, the journal is committed
// as it goes; otherwise once, at the end.
bool write(const Save& save, const std::string& zip, bool steps, const std::string& mount_failed, std::string* why)
{
    std::string root;
    if (!save.mount(true, &root)) {
        *why = mount_failed;
        return false;
    }
    const auto commit = [&save](const std::string&) { return save.commit(); };
    bool ok = save_archive::clear_dir(root, why) && (!steps || save.commit()) &&
              save_archive::unzip_to(zip, root, steps ? std::function<bool(const std::string&)>(commit) : nullptr, nullptr, why,
                                     nullptr, steps ? STEP : 0);
    if (ok && !save.commit()) ok = false;
    if (!ok && why->empty()) *why = "the save could not be committed";
    save.unmount();
    return ok && same_as(save, zip, mount_failed, why);
}

// In one commit when it is small enough, then in steps should that fail.
bool write_whole(const Save& save, const std::string& zip, const std::string& mount_failed, std::string* why)
{
    std::vector<save_archive::Entry> entries;
    if (!save_archive::read_entries(zip, &entries, why)) return false;
    unsigned long long total = 0;
    for (const save_archive::Entry& en : entries)
        total += en.size;
    if (total <= STEP && write(save, zip, false, mount_failed, why)) return true;
    why->clear();
    return write(save, zip, true, mount_failed, why);
}
}   // namespace

Outcome run(const Save& save, const std::string& zip, const std::string& kept, const std::string& mount_failed, std::string* why)
{
    why->clear();
    std::vector<save_archive::Entry> entries;
    if (!save_archive::read_entries(zip, &entries, why)) return Outcome::Untouched;
    std::string root;
    if (!save.mount(false, &root)) {
        *why = mount_failed;
        return Outcome::Untouched;
    }
    const bool kept_ok = save_archive::zip_dir(root, kept, nullptr, why) && save_archive::matches(kept, root, why);
    save.unmount();
    if (!kept_ok) {
        std::remove(kept.c_str());   // a copy that does not hold is no copy
        klog::warn("saves", "restore: current save not kept: {}", *why);
        return Outcome::Untouched;
    }
    if (write_whole(save, zip, mount_failed, why)) return Outcome::Done;
    klog::warn("saves", "restore: writing failed ({}), putting the kept save back", *why);
    std::string again;
    // Nothing committed: the save is still the old one, nothing to write.
    if (same_as(save, kept, mount_failed, &again)) return Outcome::Untouched;
    again.clear();
    const bool back = write_whole(save, kept, mount_failed, &again);
    klog::info("saves", "restore: kept save put back {}", back ? "ok" : "failed");
    return back ? Outcome::PutBack : Outcome::Broken;
}

}   // namespace save_restore
