// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/boreale_folders.hpp"

#include <sys/stat.h>

#include "util/klog.hpp"
#include "util/paths.hpp"

namespace boreale_folders
{
namespace
{
bool exists(const std::string& path)
{
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

size_t rewrite(const std::string& file, const std::string& from, const std::string& to)
{
    std::string text, why;
    if (!paths::read_file(file, text)) return 0;
    // A path as a value: after a quote or an '=' of a theme file, with or without "sdmc:".
    bool changed = false;
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at)) {
        if (at == 0 || std::string_view("\"= :").find(text[at - 1]) == std::string_view::npos) {
            at += from.size();
            continue;
        }
        text.replace(at, from.size(), to);
        at += to.size();
        changed = true;
    }
    if (!changed) return 0;
    if (!paths::atomic_write(file, text, &why)) {
        klog::warn("folders", "{} keeps the earlier folder's paths ({})", file, why);
        return 0;
    }
    klog::debug("folders", "{}: paths of the earlier folder replaced", file);
    return 1;
}

size_t themes(const std::string& dir, const std::string& from, const std::string& to)
{
    size_t done = 0;
    for (const std::string& f : paths::list_files(dir, ".theme")) done += rewrite(dir + "/" + f, from, to);
    return done;
}
}   // namespace

size_t rewrite_paths(const std::string& data_dir, const std::string& from)
{
    const std::string before = from + "/", after = data_dir + "/";
    size_t            done = 0;
    for (const std::string& f : paths::list_files(data_dir, ".json")) done += rewrite(data_dir + "/" + f, before, after);
    const std::string dir = data_dir + "/themes";
    done += themes(dir, before, after);
    for (const std::string& d : paths::list_dirs(dir))
        if (d != "." && d != "..") done += themes(dir + "/" + d, before, after);
    return done;
}

bool agent_waits(const std::string& from, const std::string& to)
{
    for (const char* name : { "/sync.conf", "/nand", "/sync/profiles.txt" }) {
        const std::string before = from + name, after = to + name;
        if ((exists(before) || exists(before + ".tmp")) && !exists(after) && !exists(after + ".tmp")) return true;
    }
    return false;
}

}   // namespace boreale_folders
