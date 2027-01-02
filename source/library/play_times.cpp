// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/play_times.hpp"

#include <algorithm>

#include "util/klog.hpp"

namespace library
{

PlayTimes::PlayTimes() : room(BL_PLAYTIME_MAX)
{
    bl_playtime_init(&this->store, this->room.data(), this->room.size());
}

bool PlayTimes::refresh(const std::string& root, const BlPlayLog& log)
{
    if (!this->loaded) bl_playtime_load(&this->store, root.c_str());
    this->loaded = true;
    this->earlier.assign(this->room.begin(), this->room.begin() + (std::ptrdiff_t)this->store.count);
    const bool read = bl_playtime_refresh(&this->store, &log);
    // Nothing left of what was held: the log could not tell, and it may well be another console's system.
    if (!this->store.count) this->earlier.clear();
    if (read) klog::debug("library", "play times: {} held, {} still hold", std::max(this->earlier.size(), this->store.count), this->store.count);
    else klog::warn("library", "play log not readable: every game asked for");
    return read;
}

const BlPlayTime* PlayTimes::before(uint64_t id) const
{
    const auto it = std::ranges::find(this->earlier, id, &BlPlayTime::id);
    return it == this->earlier.end() ? nullptr : &*it;
}

}   // namespace library
