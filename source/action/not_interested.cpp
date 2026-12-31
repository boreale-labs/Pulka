// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/not_interested.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include <aurore.hpp>

#include "library/catalog.hpp"
#include "library/seen.hpp"
#include "ui/ui.hpp"
#include "util/klog.hpp"
#include "util/listeners.hpp"
#include "util/paths.hpp"

namespace not_interested
{

namespace
{
std::vector<uint64_t>                s_games;   // the latest first
bool                                 s_newer = false;   // the file is a newer build's: never written over
bool                                 s_unread = false;   // the file is there and was not read
Listeners                            s_listeners;

std::string file()
{
    return paths::data_dir() + "/not_interested.txt";
}

void keep()
{
    s_listeners.notify();
    if (s_newer) {
        klog::warn("hidden", "not_interested not saved: the file is from a newer build");
        return;
    }
    klog::debug("hidden", "save: {} games queued", s_games.size());
    s_unread = false;   // from now on the file is what is here
    ui::save_later("not_interested", file(), library::ids_text(s_games));
}
}   // namespace

void start()
{
    std::string text;
    if (!paths::read_file(file(), text)) {
        s_unread = paths::exists_or_pending(file());
        klog::debug("hidden", "start: no file ({})", file());
        return;
    }
    s_newer = library::ids_newer(text);
    if (s_newer) aurore::Logger::warning("not_interested: {} is from a newer Pulka, left as it is", file());
    s_games = library::ids_of(text, MAX_GAMES);
    klog::info("hidden", "loaded {} not-interested games from {} bytes (newer build: {})", s_games.size(), text.size(),
               s_newer);
}

void add(uint64_t title_id, const std::string& name)
{
    const uint64_t base = library::base_of(title_id);
    if (!base || std::ranges::contains(s_games, base)) {
        klog::debug("hidden", "add {:016X}: ignored ({})", title_id, base ? "already listed" : "no base id");
        return;
    }
    s_games.insert(s_games.begin(), base);
    // The oldest go when it is full: what was put away long ago may please now.
    if (s_games.size() > MAX_GAMES) {
        klog::debug("hidden", "list full: the oldest dropped ({} -> {})", s_games.size(), MAX_GAMES);
        s_games.resize(MAX_GAMES);
    }
    klog::info("hidden", "added {:016X} ({} games)", base, s_games.size());
    ui::notify(aurore::getStr("pulka/not_interested/added", name), ui::Toast::Done);
    keep();
}

void clear()
{
    if (s_games.empty()) {
        klog::debug("hidden", "clear: already empty");
        return;
    }
    klog::info("hidden", "cleared {} games", s_games.size());
    s_games.clear();
    ui::notify(aurore::getStr("pulka/not_interested/cleared"), ui::Toast::Done);
    keep();
}

bool newer()
{
    return s_newer;
}

bool unread()
{
    return s_unread;
}

void replace(std::vector<uint64_t> games)
{
    if (games.size() > MAX_GAMES) games.resize(MAX_GAMES);
    if (s_newer || games == s_games) {
        klog::debug("hidden", "replace: nothing done (newer build's file: {})", s_newer);
        return;
    }
    klog::info("hidden", "replaced: {} games, {} before", games.size(), s_games.size());
    s_games = std::move(games);
    keep();
}

std::vector<uint64_t> games()
{
    return s_games;
}

int listen(std::function<void()> changed)
{
    return s_listeners.listen(std::move(changed));
}

void unlisten(int id)
{
    s_listeners.unlisten(id);
}

}   // namespace not_interested
