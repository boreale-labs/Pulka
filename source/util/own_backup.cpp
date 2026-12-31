// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "util/own_backup.hpp"

#include <algorithm>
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
    "saves_before_update", "saves_at_start", "show_switch1_homebrew", "deposit_dir", "nup_split_mode", "parts_for", "compression", "connections", "prefetch", "without_server",
    "download_tips", "screen_off_minutes", "nlib_api", "info_order", "info_console", "info_server", "info_atlas", "popular_online", "atlas_pictures", "logs_keep", "logs_keep_days", "logs_keep_mb",
    "log_level", "log_max_kb", "log_keep_files",
};
// Of those, the ones that mean something on one model alone (action/settings_rules).
constexpr const char* SWITCH1_KEYS[] = { "compression", "prefetch", "controller_led" };
constexpr const char* SWITCH2_KEYS[] = { "deposit_dir", "nup_split_mode", "parts_for", "show_switch1_homebrew" };
constexpr const char* CONSOLE    = "console";      // in settings.json: the model it was made on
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

const char* model(bool switch2)
{
    return switch2 ? "switch2" : "switch1";
}

bool only_on(const char* key, bool switch2)
{
    const auto is = [key](const char* one) { return std::string_view(one) == key; };
    return switch2 ? std::ranges::any_of(SWITCH2_KEYS, is) : std::ranges::any_of(SWITCH1_KEYS, is);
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

std::string make(const std::tm& now, const std::string& version, const Held& held, std::string* print, std::vector<std::string>* parts)
{
    backup_pack::Pack pack;
    pack.app     = APP;
    pack.version = version;
    pack.created = std::format("{:04}-{:02}-{:02} {:02}:{:02}", now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min);
    const auto wanted = [parts](const char* id) { return !parts || std::ranges::contains(*parts, id); };
    // What goes in, by id.
    std::vector<std::string> in;
    if (wanted(PART_SETTINGS)) {
        const std::string settings = settings_from(held.shared, held.switch2);
        if (settings.empty()) {
            klog::warn("backup", "own backup not made: config.json is not read");
            return "";
        }
        pack.files[SETTINGS] = settings;
        in.emplace_back(PART_SETTINGS);
    }
    const bool wishlist = wanted(PART_WISHLIST), put_away = wanted(PART_PUT_AWAY);
    // An empty list says nothing, unless the backup would hold nothing at all.
    const bool something = !in.empty() || (wishlist && !held.wishlist.empty()) || (put_away && !held.put_away.empty());
    const auto list      = [&](bool asked, const char* id, const char* entry, const std::vector<uint64_t>& games) {
        if (!asked || (games.empty() && something)) return;
        pack.files[entry] = library::ids_text(games);
        in.emplace_back(id);
    };
    list(wishlist, PART_WISHLIST, WISHLIST, held.wishlist);
    list(put_away, PART_PUT_AWAY, PUT_AWAY, held.put_away);
    if (in.empty()) {
        klog::warn("backup", "own backup not made: no part asked for is one of Pulka's");
        return "";
    }
    if (parts) *parts = std::move(in);
    if (print) *print = print_of(pack.files);
    const std::string bytes = backup_pack::write(now, pack);
    klog::debug("backup", "own backup made: {} of its parts, {} byte(s)", pack.files.size(), bytes.size());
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
    const auto part = [&pack](const char* name) -> const std::string* {
        const auto it = pack.files.find(name);
        return it == pack.files.end() ? nullptr : &it->second;
    };
    const std::string *settings = part(SETTINGS), *wishlist = part(WISHLIST), *put_away = part(PUT_AWAY);
    if (!settings && !wishlist && !put_away) return Status::Damaged;
    nlohmann::json j;
    if (settings && (!json_util::parse(*settings, &j) || !j.is_object())) return Status::Damaged;
    if ((settings && json_util::newer_schema(j, SCHEMA)) || (wishlist && library::ids_newer(*wishlist)) ||
        (put_away && library::ids_newer(*put_away)))
        return Status::Newer;
    Contents c;
    c.created = pack.created;
    c.version = pack.version;
    if (settings) c.settings = *settings;
    if (wishlist) c.wishlist = library::ids_of(*wishlist, MAX_GAMES);
    if (put_away) c.put_away = library::ids_of(*put_away, MAX_GAMES);
    klog::debug("backup", "own backup read: made {} by {}, settings: {}, wished for: {}, put away: {}", c.created, c.version,
                settings ? "yes" : "absent", c.wishlist ? std::to_string(c.wishlist->size()) : "absent",
                c.put_away ? std::to_string(c.put_away->size()) : "absent");
    *out = std::move(c);
    return Status::Ok;
}

std::vector<std::string> parts_of(const std::string& entry)
{
    if (entry == SETTINGS) return { PART_SETTINGS };
    if (entry == WISHLIST) return { PART_WISHLIST };
    if (entry == PUT_AWAY) return { PART_PUT_AWAY };
    return {};
}

std::vector<Part> parts(const std::string& bytes)
{
    Contents c;
    if (read(bytes, &c) != backup_pack::Status::Ok) return {};
    backup_pack::Pack pack;
    if (backup_pack::read(bytes, APP, &pack) != backup_pack::Status::Ok) return {};
    std::vector<Part> out;
    const auto add = [&](const char* name, size_t games) {
        if (const auto it = pack.files.find(name); it != pack.files.end()) out.push_back({ name, it->second.size(), games });
    };
    add(SETTINGS, 0);
    add(WISHLIST, c.wishlist ? c.wishlist->size() : 0);
    add(PUT_AWAY, c.put_away ? c.put_away->size() : 0);
    return out;
}

std::string settings_from(const std::string& shared, bool switch2)
{
    nlohmann::json j;
    if (!object_of(shared, config::SCHEMA, &j)) return "";
    nlohmann::json out = { { "schema", SCHEMA }, { CONSOLE, model(switch2) } };
    for (const char* key : SETTING_KEYS)
        if (const auto it = j.find(key); it != j.end() && !only_on(key, !switch2)) out[key] = *it;
    if (const nlohmann::json* extra = json_util::object_at(j, LOOK_EXTRA)) out[LOOK_EXTRA] = *extra;
    return dump(out);
}

std::string settings_into(const std::string& current, const std::string& kept, bool switch2, size_t* changes, size_t* left_out)
{
    nlohmann::json j, k;
    if (!object_of(current, config::SCHEMA, &j) || !object_of(kept, SCHEMA, &k)) return "";
    size_t     n = 0, left = 0;
    const auto made_on    = k.find(CONSOLE);
    const bool same_model = made_on != k.end() && made_on->is_string() && made_on->get<std::string>() == model(switch2);
    for (const char* key : SETTING_KEYS)
        if (const auto it = k.find(key); it != k.end() && (!j.contains(key) || j[key] != *it)) {
            if (only_on(key, !switch2) || (only_on(key, switch2) && !same_model)) {
                klog::debug("backup", "setting {} left as it is: of one console model, the backup {}", key,
                            made_on == k.end() ? "does not say which" : "is from the other");
                left++;
                continue;
            }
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
    if (left_out) *left_out = left;
    return dump(j);
}

}   // namespace own_backup
