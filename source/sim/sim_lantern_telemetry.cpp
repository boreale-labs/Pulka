// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "sim/sim_lantern_telemetry.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <initializer_list>
#include <mutex>

#include <aurore/extern/nlohmann/json.hpp>

#include <lantern/telemetry.hpp>

#include "core/local_time.h"
#include "core/sim_env.h"
#include "util/json_util.hpp"
#include "util/paths.hpp"

namespace sim_lantern::telemetry
{

namespace
{
using nlohmann::json;

std::mutex s_lock;

std::string dir() { return paths::data_dir() + "/sim_lantern"; }

json state()
{
    std::string text;
    json        out;
    if (!paths::read_file(dir() + "/telemetry.json", text) || !json_util::parse(text, &out) || !out.is_object()) return json::object();
    return out;
}
void keep(const json& state)
{
    if (paths::ensure_dir(dir())) (void)paths::atomic_write(dir() + "/telemetry.json", state.dump());
}

json entry(const json& kept)
{
    const std::string at = json_util::string_at(kept, "at");
    const json&       document = kept.at("document");
    json              sections = json::array();
    for (const char* s : { "system", "apps", "homebrew", "play", "transfers" })
        if (document.contains(s)) sections.push_back(s);
    return { { "schema", 1 }, { "platform", "switch" }, { "console", at.substr(0, at.find('/')) }, { "homebrew", at.substr(at.find('/') + 1) },
             { "received", "2026-12-22T19:30:00Z" }, { "size", document.dump().size() }, { "device", "Living room Switch" }, { "device_id", "d_1" },
             { "uses", document.value("uses", json::array()) }, { "sections", sections }, { "refused", document.value("refused", json::array()) },
             { "stopped", kept.value("stopped", json::array()) } };
}

json problem(int status, const char* code)
{
    return { { "schema", 1 }, { "type", "about:blank" }, { "title", "Refused" }, { "status", status }, { "code", code } };
}
}   // namespace

namespace
{
std::string_view mode()
{
    const char* m = sim_env("PULKA_SIM_SHARING");
    return m ? m : "";
}
json required_and_proposed()
{
    json t{ { "sections", { "system", "apps", "homebrew", "play", "transfers" } },
            { "uses", { "view", "statistics", "messages", "rankings", "downloads", "history" } },
            { "required", { "system", "view" } }, { "proposed", { "apps", "statistics" } },
            { "history_days", 365 }, { "rankings_accounts", 5 } };
    if (mode() == "requires-soon") {
        const auto day = std::chrono::floor<std::chrono::days>(std::chrono::system_clock::now()) + std::chrono::days(14);
        t["held_from"] = std::format("{:%F}T00:00:00Z", day);
    }
    return t;
}
}   // namespace

bool offered() { return mode() == "on" || requires_some(); }

bool requires_some() { return mode() == "requires" || mode() == "requires-soon"; }

std::string asks() { return json{ { "telemetry", required_and_proposed() } }.dump(); }

bool holds()
{
    if (mode() != "requires") return false;   // not yet, from a day to come
    const std::lock_guard hold(s_lock);
    const json            kept = state().value("telemetry", json::object());
    if (!kept.contains("document")) return true;
    const json& document = kept["document"];
    const json  uses     = document.value("uses", json::array());
    return !document.contains("system") || !std::ranges::contains(uses, json("view"));
}

std::string pairing_said()
{
    std::string what;
    if (!paths::read_file(dir() + "/pairing", what)) return "";
    while (!what.empty() && (what.back() == '\n' || what.back() == ' ')) what.pop_back();
    return what;
}

bool down() { return paths::file_exists(dir() + "/down"); }

std::string handshake(const std::string& text)
{
    json doc;
    if (!json_util::parse(text, &doc) || !doc.is_object()) return text;
    doc["features"]["telemetry"] = 1;
    doc["telemetry"] = { { "sections", { "system", "apps", "homebrew", "play", "transfers" } },
                         { "uses", { "view", "statistics", "messages", "rankings", "downloads", "history" } } };
    doc["limits"].update({ { "telemetry_size", 1048576 }, { "telemetry_days", 180 }, { "telemetry_history_days", 365 }, { "rankings_accounts", 5 } });
    if (requires_some()) doc["asks"] = json::parse(asks());
    return doc.dump();
}

bool ranks() { return sim_env_flag("PULKA_SIM_RANKINGS"); }

std::string ranking_handshake(const std::string& text)
{
    json doc;
    if (!json_util::parse(text, &doc) || !doc.is_object()) return text;
    doc["features"]["sections"] = 1;
    return doc.dump();
}

std::string sections()
{
    using namespace std::chrono;
    // Counted on the console's Monday, over the 4 weeks before it.
    u64 clock = 0;
    time_local_now(&clock, nullptr);
    const sys_days today  = floor<days>(sys_seconds(seconds(clock)));
    const sys_days monday = today - (weekday(today) - Monday);
    const auto     week   = [](sys_days day) { return std::string(std::string_view(lantern::iso_week(day))); };
    const auto     games  = [](std::initializer_list<int> numbers) {
        json out = json::array();
        for (const int n : numbers) out.push_back(std::format("0100DE0000{:02X}0000-0", n));   // tools/web_demo.cpp
        return out;
    };
    const json period = { { "first_week", week(monday - days(28)) }, { "last_week", week(monday - days(7)) } };
    json       list = json::array();
    const auto add = [&](const char* kind, const char* title, const json& apps) {
        json s = { { "id", kind }, { "title", title }, { "kind", kind }, { "calculated", std::format("{:%F}", monday) }, { "apps", apps } };
        if (std::string_view(kind) != "most-installed") s["period"] = period;
        list.push_back(std::move(s));
    };
    list.push_back({ { "id", "together" }, { "title", "For an evening together" }, { "apps", games({ 16, 6, 2, 15 }) } });
    add("most-played", "Most played", games({ 15, 1, 13, 7, 4, 9, 2 }));
    add("rising", "Rising", games({ 8, 11, 3 }));
    add("most-installed", "Most installed", games({ 1, 15, 4, 13, 5 }));
    add("most-downloaded", "Most downloaded", games({ 13, 8, 1, 10, 15, 3 }));
    return json{ { "schema", 1 }, { "sections", list } }.dump();
}

Answer handle(std::string_view method, const std::string& rest, const std::string& body)
{
    const std::lock_guard hold(s_lock);
    json                  all = state();
    json                  kept = all.value("telemetry", json::object());
    const auto            store = [&]() {
        all["telemetry"] = kept;
        keep(all);
    };
    const std::string path = rest.empty() ? "" : rest.substr(1);
    if (method == "PUT") {
        json document;
        if (!json_util::parse(body, &document) || !document.is_object()) return { 400, problem(400, "bad_request").dump() };
        const std::string consent = json_util::string_at(document, "consent");
        // All of it was stopped under this agreement.
        if (json_util::string_at(kept, "gone") == consent) return { 410, problem(410, "gone").dump() };
        const bool first = !kept.contains("document");
        if (first || json_util::string_at(kept["document"], "consent") != consent) kept.erase("stopped");
        kept["document"] = document;
        kept["at"]       = path;
        kept["sent"]     = json_util::integer_or(kept, "sent") + 1;
        store();
        return { first ? 201 : 200, entry(kept).dump() };
    }
    const std::string at = json_util::string_at(kept, "at");
    const bool        mine = kept.contains("document") && (path.empty() || path.starts_with(at));
    if (method == "GET") {
        if (path.empty()) {
            json items = json::array();
            if (mine) items.push_back(entry(kept));
            return { 200, json{ { "schema", 1 }, { "items", items }, { "total", items.size() }, { "next", nullptr } }.dump() };
        }
        return mine ? Answer{ 200, entry(kept).dump() } : Answer{ 404, problem(404, "not_found").dump() };
    }
    const std::string choice = std::ranges::count(path, '/') == 2 ? path.substr(path.rfind('/') + 1) : "";
    if (choice.empty()) {
        if (mine) {
            kept["gone"] = kept["document"]["consent"];
            kept.erase("document");
            kept.erase("stopped");
            store();
        }
        return { 204 };
    }
    if (!mine) return { 404, problem(404, "not_found").dump() };
    kept["document"].erase(choice);
    if (!std::ranges::contains(kept["stopped"], json(choice))) kept["stopped"].push_back(choice);
    store();
    return { 204 };
}

void withdraw()
{
    const std::lock_guard hold(s_lock);
    json all = state();
    all.erase("telemetry");
    all["withdrawn"] = json_util::integer_or(all, "withdrawn") + 1;
    keep(all);
}

}   // namespace sim_lantern::telemetry
