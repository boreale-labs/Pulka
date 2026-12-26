// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/wishes.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <optional>
#include <string_view>

#include <lantern/sync.hpp>

#include "lantern_app/answers.hpp"
#include "library/catalog.hpp"
#include "library/server_reason.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;
using wish_book::Change;
using wish_book::Remote;
using Got = WishLook::Got;

namespace
{
constexpr int              MAX_PAGES = 20;
constexpr size_t           MAX_NAME  = 160;
constexpr std::string_view PREFIX    = "switch/";

bool holds(const lantern::Vector<lantern::String>& scopes)
{
    const auto has = [&](std::string_view scope) {
        return std::ranges::any_of(scopes, [&](const lantern::String& s) { return std::string_view(s) == scope; });
    };
    return has("sync.read") && has("sync.write");
}

// The server has it for the account, not for the access this console was given.
bool may_gain(lantern::Client& client)
{
    const auto& mine = client.server()->account.scopes;
    if (holds(mine) || client.offers(lantern::Family::account) == 0) return false;
    const auto account = client.account();
    if (!account) klog::debug("wishes", "the account's rights not read: {}", plain(account.error()));
    const bool gains = account && *account && holds((**account).scopes);
    klog::debug("wishes", "no right to the account's list; signing in again would give it: {}", gains);
    return gains;
}

// The Switch game of an item; nothing for another platform's, an update or an add-on, left as they are there.
std::optional<Remote> remote_of(const lantern::SyncItem& item)
{
    const std::string_view key = item.key;
    if (!key.starts_with(PREFIX)) return std::nullopt;
    const std::string id(key.substr(PREFIX.size()));
    if (id.size() != 16 || id.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos) return std::nullopt;
    Remote r{ .id = std::strtoull(id.c_str(), nullptr, 16), .deleted = item.deleted.value_or(false), .name = "", .updated = 0 };
    if (!r.id || library::base_of(r.id) != r.id) return std::nullopt;
    r.updated = lantern::parse_sync_time(item.updated).value_or(0);
    if (r.deleted) return r;
    if (const auto wish = lantern::read_wish(item.value)) r.name = library::display_text(text(wish->name), MAX_NAME);
    return r;
}

// An answer that says that the data was deleted there: the client turned the sync off.
bool data_gone(const lantern::Client& client) { return !client.sync_consent().sync; }

bool read_list(lantern::Client& client, std::optional<uint64_t> since, WishLook* look)
{
    std::string cursor;
    look->said.clear();
    for (int page = 0; page < MAX_PAGES; page++) {
        lantern::PageQuery query;
        query.cursor      = cursor;
        const auto answer = client.sync_items(lantern::sync_wishes, since, query);
        // 410: too long ago for it; 400: never given by it, since it was put back as it was before (SPEC.md § 20.3)
        if (!answer && since && (answer.error().status() == 410 || answer.error().status() == 400)) {
            klog::debug("wishes", "the server does not know what changed since {} ({}): read whole", *since, answer.error().status());
            return read_list(client, std::nullopt, look);
        }
        if (!answer || !*answer) {
            look->gone = !answer && data_gone(client);
            look->why  = answer ? "the server gives it in a newer version than this one reads" : plain(answer.error());
            if (library::in_maintenance(look->why)) klog::info("wishes", "the account's list read later: the server is in maintenance");
            else klog::warn("wishes", "the account's list not read, page {}: {}", page, look->why);
            return false;
        }
        if (page == 0) look->rev = (*answer)->rev;   // of the first page: what changes meanwhile is read next time
        for (const lantern::SyncItem& item : (*answer)->items) {
            if (auto r = remote_of(item)) look->said.push_back(std::move(*r));
            else klog::verbose("wishes", "left as it is there: {}", text(item.key));
        }
        cursor = text((*answer)->next);
        if (cursor.empty()) {
            look->whole = !since;
            look->read  = true;
            look->generation = std::string(client.sync_generation());
            klog::debug("wishes", "{} item(s) read, {}, up to {}", look->said.size(), since ? "changes" : "the whole list", look->rev);
            return true;
        }
    }
    look->why = "the server's list has too many pages";
    klog::warn("wishes", "{}", look->why);
    return false;
}

bool tell(lantern::Client& client, const std::vector<Change>& changes, const std::map<uint64_t, std::string>& names, WishLook* look)
{
    std::vector<lantern::SyncItem> items;
    for (const Change& c : changes) {
        const std::string id = std::format("{:016X}", c.id);
        lantern::SyncItem item;
        item.key.assign(PREFIX);
        item.key.append(id);
        lantern::format_sync_time(c.at + client.clock_offset() * 1000, item.updated);
        if (c.wished) {
            lantern::Wish wish;
            wish.platform.assign("switch");
            wish.title_id.assign(id);
            if (const auto name = names.find(c.id); name != names.end()) wish.name.assign(name->second);
            lantern::write_wish(wish, item.value);
        } else {
            item.deleted = true;
        }
        klog::verbose("wishes", "to tell: {} {}", id, c.wished ? "wished for" : "taken off");
        items.push_back(std::move(item));
    }
    const auto answer = client.sync_write(lantern::sync_wishes, items);
    if (!answer || !*answer) {
        look->gone = !answer && data_gone(client);
        look->full = !answer && answer.error().status() == 413;
        look->why  = answer ? "the server answers in a newer version than this one reads" : plain(answer.error());
        if (library::in_maintenance(look->why)) klog::info("wishes", "{} change(s) told later: the server is in maintenance", changes.size());
        else klog::warn("wishes", "{} change(s) not told: {}", changes.size(), look->why);
        return false;
    }
    for (const lantern::SyncItem& item : (*answer)->items)
        if (auto r = remote_of(item)) look->kept.push_back(std::move(*r));
    klog::info("wishes", "{} change(s) told to the server", changes.size());
    return true;
}
}   // namespace

WishLook look_at_wishes(const Server& server, const wish_book::Of& mine, const std::map<uint64_t, std::string>& names, Env& env,
                        lantern::CredentialStore& store)
{
    WishLook  look;
    Connected c = connect(server, env, store);
    if (c.status != Status::Ok) {
        look.why = c.why;
        klog::debug("wishes", "not connected: {}", c.why);
        return look;
    }
    lantern::Client& client = *c.client;
    if (client.offers(lantern::Family::sync) == 0 || !holds(client.server()->account.scopes)) {
        look.got = may_gain(client) ? Got::Again : Got::No;
        return look;
    }
    look.got = Got::Yes;
    const bool agreed = mine.choice == wish_book::Choice::On;
    if (!agreed && !mine.erase) return look;   // nothing of it before the player agrees (L-20.1-1)
    // What is installed on the console is never part of it (L-20.1-2)
    if (auto ok = client.set_sync_consent({ .sync = true, .installed = false }, mine.generation); !ok) {
        klog::warn("wishes", "the generation kept is not one: {}", plain(ok.error()));
        (void)client.set_sync_consent({ .sync = true, .installed = false });
    }
    if (!agreed) {
        const auto done = client.sync_delete(lantern::sync_wishes);
        look.erased     = done.has_value();
        if (!done) look.why = plain(done.error());
        klog::info("wishes", "the server's list {}", done ? "deleted, as asked" : "not deleted: " + look.why);
        return look;
    }
    if (!read_list(client, mine.rev, &look)) return look;

    // What is still to tell, once what was just read is known
    wish_book::Of         now = mine;
    std::vector<uint64_t> aside;
    now.take(look.whole, look.said, &aside, SIZE_MAX);
    const std::vector<Change> changes = now.to_tell();
    if (changes.empty() || tell(client, changes, names, &look)) look.done = mine.changes;
    return look;
}

}   // namespace lantern_app
