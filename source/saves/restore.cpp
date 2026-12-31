// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "saves/restore.hpp"

#include <algorithm>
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

// The save emptied and `zip` written in it. In steps of `step` bytes, the
// journal is committed as it goes; with 0 once, at the end.
bool write(const Save& save, const std::string& zip, size_t step, const std::string& mount_failed, std::string* why)
{
    std::string root;
    if (!save.mount(true, &root)) {
        *why = mount_failed;
        return false;
    }
    const auto commit = [&save](const std::string&) { return save.commit(); };
    bool ok = save_archive::clear_dir(root, why) && (!step || save.commit()) &&
              save_archive::unzip_to(zip, root, step ? std::function<bool(const std::string&)>(commit) : nullptr, nullptr, why,
                                     nullptr, step);
    if (ok && !save.commit()) ok = false;
    if (!ok && why->empty()) *why = "the save could not be committed";
    save.unmount();
    return ok && same_as(save, zip, mount_failed, why);
}

// In one commit when it is small enough, then in steps should that fail.
bool write_whole(const Save& save, const std::string& zip, size_t step, const std::string& mount_failed, std::string* why)
{
    std::vector<save_archive::Entry> entries;
    if (!save_archive::read_entries(zip, &entries, why)) return false;
    unsigned long long total = 0;
    for (const save_archive::Entry& en : entries)
        total += en.size;
    if (total <= step && write(save, zip, 0, mount_failed, why)) return true;
    why->clear();
    return write(save, zip, step, mount_failed, why);
}

// The save made large enough for `entries` before anything is erased. False
// only when they cannot fit: an estimate that asks for more than the files
// hold never refuses on its own.
bool make_room(const Save& save, const std::vector<save_archive::Entry>& entries, uint64_t size)
{
    constexpr uint64_t BLOCK = 0x4000, MIB = 1024 * 1024;
    uint64_t           bytes = 0, need = 0;
    for (const save_archive::Entry& en : entries) {
        bytes += en.size;
        need += (en.size + BLOCK - 1) / BLOCK * BLOCK + (en.folder ? BLOCK : 0);
    }
    if (need <= size) return true;
    if (save.extend && save.extend((need + MIB - 1) / MIB * MIB)) return true;
    klog::warn("saves", "restore: the save could not be made larger ({} bytes, {} to write)", size, bytes);
    return bytes <= size;
}

Outcome write_or_put_back(const Save& save, const std::string& zip, const std::string& kept, size_t step,
                          const std::string& mount_failed, std::string* why)
{
    if (write_whole(save, zip, step, mount_failed, why)) return Outcome::Done;
    klog::warn("saves", "restore: writing failed ({}), putting the kept save back", *why);
    std::string again;
    // Nothing committed: the save is still the old one, nothing to write.
    if (same_as(save, kept, mount_failed, &again)) return Outcome::Untouched;
    again.clear();
    const bool back = write_whole(save, kept, step, mount_failed, &again);
    klog::info("saves", "restore: kept save put back {}", back ? "ok" : "failed");
    return back ? Outcome::PutBack : Outcome::Broken;
}
}   // namespace

size_t step_for(uint64_t journal)
{
    if (!journal) return STEP;
    return (size_t)std::clamp<uint64_t>(journal / 2, 32 * 1024, 32 * 1024 * 1024);
}

Left look(const Save& save, const std::string& kept, const std::string& target_sha)
{
    save_archive::Content before, live;
    std::string           why;
    if (!save_archive::content_of_zip(kept, &before, &why)) return Left::NoCopy;
    std::string root;
    if (!save.mount(false, &root)) return Left::Unreadable;
    const bool read = save_archive::content_of_dir(root, &live, &why);
    save.unmount();
    if (!read) return Left::Unreadable;
    if (live.sha256 == target_sha) return Left::Restored;
    return live.sha256 == before.sha256 ? Left::AsBefore : Left::Changed;
}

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

    uint64_t size = 0, journal = 0;
    if (save.space && save.space(&size, &journal) && !make_room(save, entries, size)) {
        *why = save.no_room;
        return Outcome::Untouched;
    }
    // Noted on the card before anything is erased: a cut is seen at the next start.
    Mark mark = Mark::Made;
    if (save.mark) {
        save_archive::Content target;
        if (!save_archive::content_of_zip(zip, &target, why)) return Outcome::Untouched;
        mark = save.mark(target.sha256);
        if (mark == Mark::Failed) {
            *why = save.mark_failed;
            return Outcome::Untouched;
        }
    }
    const Outcome out = write_or_put_back(save, zip, kept, step_for(journal), mount_failed, why);
    // Whole again: the note goes. One an earlier cut left only goes once a restore succeeds.
    if (save.unmark && (out == Outcome::Done || (mark == Mark::Made && out != Outcome::Broken))) save.unmark();
    return out;
}

}   // namespace save_restore
