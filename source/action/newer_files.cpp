// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/newer_files.hpp"

#include <string>
#include <string_view>
#include <vector>

#include <aurore.hpp>

#include "action/notices.hpp"
#include "download/queue.hpp"
#include "library/facts.hpp"
#include "library/news.hpp"
#include "library/seen.hpp"
#include "library/wish_book.hpp"
#include "lantern_kit/servers.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace newer_files
{

namespace
{
struct Reader
{
    const char* name;
    bool (*newer)(const std::string& text);
};

// Every file of the data folder a reader leaves alone when it is of a newer
// schema (facts.json is in nlib/, the others in the folder itself); and
// servers.json, in the folder every Boréale app shares.
const Reader READERS[] = {
    { "servers.json", lantern_kit::servers_foreign },
    { "queue.json", download::queue_newer },
    { "seen.json", library::SeenBook::newer },
    { "news.json", library::TellBook::newer },
    { "rebuilt.txt", library::ids_newer },
    { "wishlist.txt", library::ids_newer },
    { "wish_sync.json", wish_book::Book::newer },
    { "not_interested.txt", library::ids_newer },
    { "nlib/facts.json", library::FactsBook::newer },
};
}   // namespace

std::vector<std::string> list()
{
    std::vector<std::string> out;
    for (const Reader& r : READERS) {
        std::string text;
        const bool  shared = std::string_view(r.name) == "servers.json";
        const bool  read = paths::read_file(shared ? lantern_kit::servers_file() : paths::data_dir() + "/" + r.name, text);
        const bool  newer = read && r.newer(text);
        klog::verbose("saves", "newer-file check {}: {}", r.name, !read ? "absent" : newer ? "newer schema" : "ok");
        if (newer) out.push_back(r.name);
    }
    klog::debug("saves", "newer-file check: {} of {} file(s) from a newer build", out.size(), std::size(READERS));
    return out;
}

void notify()
{
    const std::vector<std::string> names = list();
    if (names.empty()) {
        notices::clear("newer_files");
        return;
    }
    klog::warn("saves", "{} data file(s) are from a newer build and left as they are", names.size());
    std::string joined;
    for (const std::string& n : names) joined += (joined.empty() ? "" : ", ") + n;
    notices::set("newer_files", notices::Level::Info, aurore::getStr("pulka/notices/newer_files"),
                 aurore::getStr("pulka/notices/newer_files_detail", joined), "", nullptr, joined);
}

}   // namespace newer_files
