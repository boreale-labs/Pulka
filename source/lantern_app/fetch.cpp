// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/fetch.hpp"
#include "lantern_app/why.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <utility>

#include "lantern_app/catalog_map.hpp"
#include "lantern_kit/backup_offer.hpp"
#include "lantern_kit/maintenance.hpp"
#include "library/server_reason.hpp"
#include "util/klog.hpp"

// Defined by the kit (lantern_kit/server_probe.cpp) and named in its docs/using.md, but in none of its headers yet.
namespace lantern_kit
{
bool no_library(const lantern::Client& client);
}

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
constexpr uint32_t APPS_PER_PAGE = 200;
constexpr size_t    MAX_SHEETS = 300;   // games whose sheet is asked after the catalogue (BATCH at a time)
constexpr size_t    BATCH = 100;        // § 7.2: ids per request
constexpr int      MAX_PAGES = 1000;   // MAX_ITEMS at APPS_PER_PAGE, with room

long long ms_since(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
}
}   // namespace

bool has_scope(std::span<const lantern::String> scopes, std::string_view scope)
{
    return std::ranges::any_of(scopes, [&](const lantern::String& s) { return std::string_view(s) == scope; });
}

bool may_gain_account(const lantern_kit::Server& server, const lantern::Client& client)
{
    return client.offers(lantern::Family::account) > 0 && !has_scope(client.server()->account.scopes, "account")
           && std::ranges::find(server.asked, "account") == server.asked.end();
}

bool lacks_library(const lantern_kit::Server& server, const lantern::Client& client)
{
    const auto& mine = client.server()->account.scopes;
    return !mine.empty() && !has_scope(mine, "library") && std::ranges::find(server.asked, "library") == server.asked.end();
}

bool may_gain_messages(const lantern_kit::Server& server, lantern::Client& client)
{
    const auto& mine = client.server()->account.scopes;
    if (client.offers(lantern::Family::messages) == 0 || has_scope(mine, "messages")) return false;
    if (std::ranges::find(server.asked, "messages") == server.asked.end()) return true;
    // Asked for and refused, unless the account was given it since.
    if (client.offers(lantern::Family::account) == 0 || !has_scope(mine, "account")) return false;
    const auto account = client.account();
    if (!account) klog::debug("lantern", "messages: the account's rights not read: {}", plain(account.error()));
    return account && *account && has_scope((**account).scopes, "messages");
}

namespace
{
// A number not said is read as 1, never as a safer one (L-5.10-47).
std::optional<uint64_t> ranks_from(const lantern::Client& client)
{
    const auto& hello = *client.server();
    if (client.offers(lantern::Family::telemetry) == 0 || !hello.telemetry || !has_scope(hello.telemetry->uses, "rankings")) return {};
    const uint64_t accounts = hello.limits ? hello.limits->rankings_accounts.value_or(1) : 1;
    klog::debug("lantern", "fetch: the server ranks games, {} account(s) a game", accounts);
    return accounts;
}
}   // namespace

namespace
{
// The permit for when the server is away, the one `kept` while it is of the day. Asked with the catalogue, so that both
// are written together. An answer that takes it back erases it; no answer, or one that is not understood, does not.
void read_permit(Fetched& f, lantern::Client& client, const std::shared_ptr<const lantern::KeptPermit>& kept)
{
    if (client.offers(lantern::Family::offline) == 0 || !client.device_key()) {
        klog::debug("lantern", "permit: {}", client.device_key() ? "the server gives none" : "none for a token that has no key of this console");
        return;
    }
    auto got = client.permit(kept.get());
    if (!got) {
        f.took_back = lantern::offline_erases(got.error());
        if (!f.took_back) f.permit = kept;
        klog::warn("lantern", "permit: not had: {}{}", describe(got.error()), f.took_back ? ", the one kept is erased" : kept ? ", the one kept stays" : "");
        return;
    }
    if (!*got) {
        klog::info("lantern", "permit: the server gives none any more");
        return;
    }
    f.permit = std::make_shared<const lantern::KeptPermit>(std::move(**got));
    klog::info("lantern", "permit: {} file(s), {} mirror(s), {} h left", f.permit->files.size(), f.permit->mirrors.size(),
               (f.permit->claims.exp - client.server_time()) / 3600);
}
}   // namespace

void apply_switches(Fetched& f, services::Extras off)
{
    using services::Extra;
    f.games_off = off.has(Extra::GAMES);
    if (f.games_off) {
        f.catalog.items.clear();
        f.catalog.skipped = 0;
        f.catalog.truncated = false;
    }
    if (f.games_off || off.has(Extra::TITLES)) {
        f.catalog.sheets.clear();
        f.titles.clear();
    }
    if (f.games_off || off.has(Extra::RANKINGS)) {
        f.catalog.sections.clear();
        f.rankings.reset();
    }
    if (off.has(Extra::CHEATS)) f.cheats = false;
    if (off.has(Extra::REQUESTS)) f.requests = false;
}

bool may_go_without(const std::string& uid)
{
    using services::Extra;
    const services::Extras off = services::load(uid).off;
    return !off.has(Extra::GAMES) && !off.has(Extra::OFFLINE) && !off.has(Extra::MIRRORS);
}

Fetched fetch(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store, const std::shared_ptr<const lantern::KeptPermit>& kept)
{
    Fetched f;
    const auto t0 = std::chrono::steady_clock::now();
    klog::debug("lantern", "fetch: catalogue start");
    Connected c = connect(server, env, store);
    f.status   = c.status;
    f.why      = c.why;
    f.closed   = c.closed;
    f.endpoint = c.endpoint;
    f.on_lan   = c.on_lan;
    f.name     = c.name;
    f.uid      = c.uid;
    if (c.away) {
        f.terms = true;
        f.why   = library::TERMS_REFUSED;
        klog::info("lantern", "fetch: the server is not called, what it requires was refused");
        return f;
    }
    if (c.status != Status::Ok) {
        // Suspended: the kit says it in words alone (lantern_kit/session, sign_in)
        f.took_back = c.why == library::SUSPENDED;
        klog::debug("lantern", "fetch: stopped, not connected");
        return f;
    }
    lantern::Client& client = *c.client;
    // The access every Boréale app shares, asked by one whose version did not
    // ask for the games: a token never gains a right, so it signs in again.
    if (lacks_library(server, client)) {
        f.status = Status::NotPaired;
        f.why    = "the access on this console does not cover the games";
        klog::info("lantern", "fetch: the access does not cover the library, to sign in again");
        return f;
    }
    const services::Extras off = services::load(c.uid).off;
    f.no_library = lantern_kit::no_library(client);
    f.games_off  = off.has(services::Extra::GAMES);
    const bool games = !f.no_library && !f.games_off;
    if (!games) klog::info("lantern", "fetch: no game is read: {}", f.no_library ? "the server has no library" : "its games are turned off");
    f.status = Status::Failed;
    f.catalog.motd = library::display_text(std::string(client.server()->motd), 512);
    f.cheats   = client.offers(lantern::Family::cheats) > 0 && !off.has(services::Extra::CHEATS);
    f.saves    = client.offers(lantern::Family::saves) > 0;
    f.requests = client.offers(lantern::Family::requests) > 0 && !off.has(services::Extra::REQUESTS);
    f.account  = client.offers(lantern::Family::account) > 0;
    f.account_again = may_gain_account(server, client);
    f.app_backups   = offer_of(client);
    klog::debug("lantern", "fetch: offers cheats={} saves={} requests={} account={} (to sign in again for: {}) app backups={}", f.cheats,
                f.saves, f.requests, f.account, f.account_again, (int)f.app_backups);

    AppIndex index;
    lantern::AppsQuery query;
    query.page_size = APPS_PER_PAGE;
    std::string cursor;
    bool        again = false;
    for (int page = 0; games && page < MAX_PAGES; page++) {
        query.cursor = cursor;
        const auto p0   = std::chrono::steady_clock::now();
        const auto apps = client.apps(query);
        if (!apps) {
            // It does not know its own cursor any more (it expired, or the server started again): from the start, once.
            if (const auto status = apps.error().status(); !cursor.empty() && !again && (status == 400 || status == 410)) {
                klog::info("lantern", "fetch: apps page {} refused ({}), the list is read again from its start", page, status);
                again = true;
                index = {};
                f.catalog.items.clear();
                f.catalog.skipped = 0;
                cursor.clear();
                page = -1;
                continue;
            }
            if (lantern_kit::agreement_required(apps.error())) {
                f.terms = true;
                f.why   = library::TERMS_HELD;
                klog::info("lantern", "fetch: the server holds this app until what it requires is agreed to");
                return f;
            }
            f.why = why_of(apps.error());
            if (session_closed(apps.error())) f.status = Status::Closed;
            f.took_back = lantern::offline_erases(apps.error());
            f.closed = lantern_kit::maintenance::in_maintenance(apps.error());
            if (f.closed) {
                klog::info("lantern", "fetch: the server is in maintenance, its apps are read once it is over");
                return f;
            }
            klog::warn("lantern", "fetch: apps page {} failed: {}", page, f.why);
            return f;
        }
        if (!*apps) {
            f.why = "the server lists its apps in a newer version than this one reads";
            klog::warn("lantern", "fetch: {}", f.why);
            return f;
        }
        add_apps(f.catalog, index, (*apps)->items, f.endpoint);
        klog::verbose("lantern", "fetch: apps page {} -> {} items in {} ms (total {})", page, (*apps)->items.size(),
                      ms_since(p0), f.catalog.items.size());
        cursor.assign((*apps)->next);
        if (cursor.empty() || f.catalog.truncated) break;
    }
    if (!cursor.empty()) f.catalog.truncated = true;
    klog::debug("lantern", "fetch: {} items, truncated={}, {} ms", f.catalog.items.size(), f.catalog.truncated,
                ms_since(t0));

    const bool ranks = games && !off.has(services::Extra::RANKINGS);
    if (ranks) f.rankings = ranks_from(client);
    if (ranks && client.offers(lantern::Family::sections) > 0) {
        const auto sections = client.sections();
        if (sections && *sections) {
            add_sections(f.catalog, index, (*sections)->sections);
            klog::debug("lantern", "fetch: {} sections", (*sections)->sections.size());
        } else {
            f.rankings.reset();
            klog::warn("lantern", "fetch: sections unavailable, left out");
        }
    }
    // The sheets of the first games (name, publisher, date, genres, icon): a
    // failure only leaves them out, the catalogue is read.
    if (games && !off.has(services::Extra::TITLES) && client.offers(lantern::Family::titles) > 0) {
        std::vector<std::string> ids;
        for (const library::Item& item : f.catalog.items) {
            if (ids.size() >= MAX_SHEETS) break;
            char hex[17];
            std::snprintf(hex, sizeof hex, "%016llx", (unsigned long long)library::base_of(item.title_id));
            if (std::ranges::find(ids, hex) == ids.end()) ids.emplace_back(hex);
        }
        for (size_t at = 0; at < ids.size(); at += BATCH) {
            std::vector<std::string_view> batch;
            for (size_t i = at; i < ids.size() && i < at + BATCH; i++) batch.emplace_back(ids[i]);
            const auto sheets = client.titles(batch);
            if (!sheets || !*sheets) {
                klog::warn("lantern", "fetch: sheets batch at {} unavailable, the rest left out", at);
                break;
            }
            add_titles(f.catalog, f.titles, (*sheets)->titles, f.endpoint);
            klog::verbose("lantern", "fetch: sheets batch at {}: {} of {} asked", at, (*sheets)->titles.size(),
                          batch.size());
        }
        klog::debug("lantern", "fetch: sheets asked for {} games", ids.size());
    }
    // Not asked for what is not used: the one kept stays as it is.
    if (games && may_go_without(c.uid)) read_permit(f, client, kept);
    else f.permit = kept;
    f.messages_again = may_gain_messages(server, client);
    klog::debug("lantern", "fetch: messages, to sign in again for: {}", f.messages_again);
    f.status = Status::Ok;
    klog::info("lantern", "catalogue fetched: {} items, {} ms", f.catalog.items.size(), ms_since(t0));
    return f;
}

std::optional<library::Sheet> read_sheet(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store,
                                         uint64_t game)
{
    if (!services::on(server.uid, services::Extra::TITLES) || !services::on(server.uid, services::Extra::GAMES)) return std::nullopt;
    lantern_kit::Connected c = lantern_kit::connect(server, env, store);
    if (c.status != lantern_kit::Status::Ok || !c.client || c.client->offers(lantern::Family::titles) == 0) {
        klog::debug("lantern", "sheet of {:016X}: not asked ({})", game, c.why);
        return std::nullopt;
    }
    char hex[17];
    std::snprintf(hex, sizeof hex, "%016llx", (unsigned long long)game);
    const std::string_view ids[] = { hex };
    const auto             answer = c.client->titles(ids);
    if (!answer || !*answer) {
        klog::warn("lantern", "sheet of {:016X}: not read", game);
        return std::nullopt;
    }
    library::Sheet out;
    for (const lantern::Title& t : (*answer)->titles)
        if (std::string_view(t.title_id) == std::string_view(hex) || (*answer)->titles.size() == 1) out = sheet_of(t, c.endpoint);
    klog::debug("lantern", "sheet of {:016X}: read, empty {}", game, out.empty());
    return out;
}

}   // namespace lantern_app
