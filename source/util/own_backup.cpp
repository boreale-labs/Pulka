// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/own_backup.hpp"

#include <format>
#include <map>
#include <utility>

#include <aurore/cadran/ui/prefs.hpp>
#include <aurore/extern/nlohmann/json.hpp>

#include "library/seen.hpp"
#include "util/config.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"
#include "util/sha256.hpp"

namespace own_backup
{

namespace
{
// The keys of config.json a backup carries: how Pulka looks and works. Left
// out: the addresses the user typed (title_sources, ntp_server,
// custom_servers: a server's own may hold an access), what is served to the
// network (share_files, give_games, take_nearby, direct_link: a yes given for one console), the developer's keys,
// and what was seen or read on this console.
constexpr const char* SETTING_KEYS[] = {
    "language", "theme", "theme_file", "text_size", "effects", "density", "rail", "cadran_glow", "intro", "start_tab",
    "hidden_tabs", "home_chart", "library_view", "library_order", "home_kinds", "export_format", "look_shared", "link_publish", "keep_awake_always",
    "controller_led", "haptics", "notices_others", "notices_ack_remind", "support_reminder", "update_via", "update_daily",
    "saves_before_update", "sd_launcher", "deposit_dir", "nup_split_mode", "compression", "connections", "prefetch", "without_server",
    "download_tips", "screen_off_minutes", "nlib_api", "info_order", "info_console", "info_server", "info_atlas", "popular_online", "atlas_pictures", "logs_keep", "logs_keep_days", "logs_keep_mb",
    "log_level", "log_max_kb", "log_keep_files",
};
constexpr const char* LOOK_EXTRA = "look_extra";   // {"schema", "values"}: merged value by value

std::string dump(const nlohmann::json& j)
{
    return j.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n";
}

// `text` as a JSON object of `schema` at most.
bool object_of(const std::string& text, int schema, nlohmann::json* out)
{
    return json_util::parse(text, out) && out->is_object() && !json_util::newer_schema(*out, schema);
}

std::string print_of(const std::map<std::string, std::string>& files)
{
    Sha256 sum;
    const auto add = [&sum](const std::string& part) { sum.update(std::to_string(part.size()) + ":" + part); };
    for (const auto& [name, content] : files) {
        add(name);
        add(content);
    }
    return sum.hex();
}
}   // namespace

std::string make(const std::tm& now, const std::string& version, const Held& held, std::string* print)
{
    backup_pack::Pack pack;
    pack.app     = APP;
    pack.version = version;
    pack.created = std::format("{:04}-{:02}-{:02} {:02}:{:02}", now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min);
    const std::string settings = settings_from(held.shared);
    if (settings.empty()) {
        klog::warn("backup", "own backup not made: config.json is not read");
        return "";
    }
    pack.files[SETTINGS] = settings;
    pack.files[WISHLIST] = library::ids_text(held.wishlist);
    pack.files[PUT_AWAY] = library::ids_text(held.put_away);
    if (print) *print = print_of(pack.files);
    const std::string bytes = backup_pack::write(now, pack);
    klog::debug("backup", "own backup made: {} game(s) wished for, {} put away, {} byte(s)", held.wishlist.size(), held.put_away.size(),
                bytes.size());
    return bytes;
}

backup_pack::Status read(const std::string& bytes, Contents* out)
{
    using backup_pack::Status;
    backup_pack::Pack pack;
    if (const Status st = backup_pack::read(bytes, APP, &pack); st != Status::Ok) {
        klog::debug("backup", "own backup not read: status {}", (int)st);
        return st;
    }
    const auto settings = pack.files.find(SETTINGS), wishlist = pack.files.find(WISHLIST), put_away = pack.files.find(PUT_AWAY);
    if (settings == pack.files.end() || wishlist == pack.files.end() || put_away == pack.files.end()) return Status::Damaged;
    nlohmann::json j;
    if (!json_util::parse(settings->second, &j) || !j.is_object()) return Status::Damaged;
    if (json_util::newer_schema(j, SCHEMA) || library::ids_newer(wishlist->second) || library::ids_newer(put_away->second))
        return Status::Newer;
    Contents c;
    c.created  = pack.created;
    c.version  = pack.version;
    c.settings = settings->second;
    c.wishlist = library::ids_of(wishlist->second, MAX_GAMES);
    c.put_away = library::ids_of(put_away->second, MAX_GAMES);
    klog::debug("backup", "own backup read: made {} by {}, {} game(s) wished for, {} put away", c.created, c.version, c.wishlist.size(),
                c.put_away.size());
    *out = std::move(c);
    return Status::Ok;
}

std::vector<Part> parts(const std::string& bytes)
{
    Contents c;
    if (read(bytes, &c) != backup_pack::Status::Ok) return {};
    backup_pack::Pack pack;
    if (backup_pack::read(bytes, APP, &pack) != backup_pack::Status::Ok) return {};
    return { { SETTINGS, pack.files[SETTINGS].size(), 0 },
             { WISHLIST, pack.files[WISHLIST].size(), c.wishlist.size() },
             { PUT_AWAY, pack.files[PUT_AWAY].size(), c.put_away.size() } };
}

std::string settings_from(const std::string& shared)
{
    nlohmann::json j;
    if (!object_of(shared, config::SCHEMA, &j)) return "";
    nlohmann::json out = { { "schema", SCHEMA } };
    for (const char* key : SETTING_KEYS)
        if (const auto it = j.find(key); it != j.end()) out[key] = *it;
    if (const nlohmann::json* extra = json_util::object_at(j, LOOK_EXTRA)) out[LOOK_EXTRA] = *extra;
    return dump(out);
}

std::string settings_into(const std::string& current, const std::string& kept, size_t* changes)
{
    nlohmann::json j, k;
    if (!object_of(current, config::SCHEMA, &j) || !object_of(kept, SCHEMA, &k)) return "";
    size_t n = 0;
    for (const char* key : SETTING_KEYS)
        if (const auto it = k.find(key); it != k.end() && (!j.contains(key) || j[key] != *it)) {
            klog::verbose("backup", "setting {} differs", key);
            j[key] = *it;
            n++;
        }
    const nlohmann::json* extra = json_util::object_at(k, LOOK_EXTRA);
    const nlohmann::json* mine  = json_util::object_at(j, LOOK_EXTRA);
    if (extra && !json_util::newer_schema(*extra, ui::EXTRA_SCHEMA) && !(mine && json_util::newer_schema(*mine, ui::EXTRA_SCHEMA)))
        if (const nlohmann::json* values = json_util::object_at(*extra, "values")) {
            nlohmann::json section = mine ? *mine : nlohmann::json{ { "schema", ui::EXTRA_SCHEMA } };
            if (!json_util::object_at(section, "values")) section["values"] = nlohmann::json::object();
            for (const auto& item : values->items()) {
                nlohmann::json& to = section["values"][item.key()];
                if (to == item.value()) continue;
                to = item.value();
                n++;
            }
            j[LOOK_EXTRA] = section;
        }
    if (changes) *changes = n;
    return dump(j);
}

}   // namespace own_backup
