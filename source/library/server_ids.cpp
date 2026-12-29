// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/server_ids.hpp"

#include <cstdio>

#include <aurore/extern/nlohmann/json.hpp>

#include "download/queue.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

namespace library
{
namespace
{
using json = nlohmann::ordered_json;

// The schemas of seen.json and config.json this build reads (library/seen, util/config).
constexpr int SEEN_SCHEMA   = 1;
constexpr int CONFIG_SCHEMA = 1;

// The id `value` has now; false when it did not change.
bool rename(json& value, const ServerIds& ids)
{
    if (!value.is_string()) return false;
    for (const auto& [from, to] : ids)
        if (value.get_ref<const std::string&>() == from) {
            value = to;
            return true;
        }
    return false;
}

// `edit` changes the file's object: written back when it says so. One of a
// schema above `schema`, or not an object, is left as it is.
template <typename Edit> void rewrite(const std::string& path, int schema, Edit edit)
{
    std::string text, why;
    if (!paths::read_file(path, text)) return;
    json root = json::parse(text, nullptr, false);
    if (!root.is_object()) return;
    if (const auto it = root.find("schema"); it != root.end() && (!it->is_number_integer() || it->template get<long long>() > schema)) return;
    if (!edit(root)) return;
    const std::string name = path.substr(path.rfind('/') + 1);
    if (paths::atomic_write(path, root.dump(2, ' ', false, json::error_handler_t::replace) + "\n", &why))
        klog::info("library", "{}: a server's new id written", name);
    else
        klog::warn("library", "{}: a server keeps its earlier id in it: {}", name, why);
}

bool queue(json& root, const ServerIds& ids)
{
    bool       changed = false;
    const auto jobs    = root.find("jobs");
    if (jobs == root.end() || !jobs->is_array()) return false;
    for (json& job : *jobs) {
        if (!job.is_object()) continue;
        if (const auto server = job.find("server"); server != job.end()) changed |= rename(*server, ids);
        if (const auto served = job.find("served"); served != job.end() && served->is_array())
            for (json& by : *served)
                if (by.is_object() && by.contains("server")) changed |= rename(by["server"], ids);
    }
    return changed;
}

bool seen(json& root, const ServerIds& ids)
{
    const auto servers = root.find("servers");
    if (servers == root.end() || !servers->is_object()) return false;
    json now     = json::object();
    bool changed = false;
    for (const auto& [id, book] : servers->items()) {
        json key = id;
        changed |= rename(key, ids);
        const std::string to = key.get<std::string>();
        if (!now.contains(to)) now[to] = book;
    }
    if (changed) *servers = std::move(now);
    return changed;
}

bool settings(json& root, const ServerIds& ids)
{
    bool changed = false;
    for (const char* key : { "catalogue_servers", "homebrew_from" })
        if (root.contains(key)) changed |= rename(root[key], ids);
    // "<source>/<word>": the source of a server's chart is its id.
    if (const auto chart = root.find("home_chart"); chart != root.end() && chart->is_string()) {
        const std::string text  = chart->get<std::string>();
        const size_t      slash = text.find('/');
        if (slash != std::string::npos) {
            json source = text.substr(0, slash);
            if (rename(source, ids)) {
                *chart  = source.get<std::string>() + text.substr(slash);
                changed = true;
            }
        }
    }
    return changed;
}

// A file named after a server, under its new name; dropped when that one is there.
void move_file(const std::string& from, const std::string& to)
{
    if (!paths::exists_or_pending(from)) return;
    std::string text, why;
    if (!paths::exists_or_pending(to) && (!paths::read_file(from, text) || !paths::atomic_write(to, text, &why))) {
        klog::warn("library", "a server's kept file could not take its new name: {}", why);
        return;
    }
    std::remove(from.c_str());
}
}   // namespace

void carry_server_ids(const std::string& data_dir, const std::string& cache_dir, const ServerIds& ids)
{
    if (ids.empty()) return;
    klog::info("library", "{} server(s) have another id now: what is kept by it follows", ids.size());
    rewrite(data_dir + "/queue.json", download::QUEUE_SCHEMA, [&](json& j) { return queue(j, ids); });
    rewrite(data_dir + "/seen.json", SEEN_SCHEMA, [&](json& j) { return seen(j, ids); });
    rewrite(data_dir + "/config.json", CONFIG_SCHEMA, [&](json& j) { return settings(j, ids); });
    for (const auto& [from, to] : ids) {
        move_file(cache_dir + "/catalogues/" + from + ".json", cache_dir + "/catalogues/" + to + ".json");
        move_file(data_dir + "/given/holder-" + from + ".txt", data_dir + "/given/holder-" + to + ".txt");
    }
}

}   // namespace library
