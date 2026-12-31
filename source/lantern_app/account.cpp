// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/account.hpp"
#include "lantern_app/why.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <vector>

#include <lantern/activity.hpp>

#include "lantern_app/answers.hpp"
#include "lantern_app/fetch.hpp"
#include "library/catalog.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
using server_space::Got;

// The scopes whose absence hides something Pulka shows.
constexpr std::string_view SHOWN[] = { "library", "saves", "cheats", "requests", "account", "messages" };

int age_of(const std::optional<lantern::RatingCap>& cap) { return cap && cap->age ? (int)std::min<uint64_t>(*cap->age, 99) : 0; }

int count_of(const std::optional<uint64_t>& n, int unknown) { return n ? (int)std::min<uint64_t>(*n, 1'000'000) : unknown; }

std::optional<server_space::Activity::Kind> kind_of(std::string_view kind)
{
    using Kind = server_space::Activity::Kind;
    if (kind == "signed_in") return Kind::SIGNED_IN;
    if (kind == "signed_out") return Kind::SIGNED_OUT;
    if (kind == "download") return Kind::DOWNLOAD;
    if (kind == "save") return Kind::SAVE;
    if (kind == "request") return Kind::REQUEST;
    return std::nullopt;   // a later version's: skipped (L-5.8-10)
}

std::string subject_of(const lantern::ActivityItem& item, server_space::Activity::Kind kind)
{
    using Kind = server_space::Activity::Kind;
    if (kind == Kind::SIGNED_IN || kind == Kind::SIGNED_OUT) return text(item.device);
    if (!item.name.empty()) return text(item.name);
    return text(item.title_id.empty() ? item.homebrew : item.title_id);
}

// The two lists the scope `account` opens. One that fails is left out: the
// rest of the account is worth showing.
void read_lists(lantern::Client& client, server_space::Account* out)
{
    lantern::PageQuery page;
    page.page_size = (uint32_t)server_space::MAX_DEVICES;
    if (const auto devices = client.account_devices(page); devices && *devices) {
        auto& list = out->devices.emplace();
        for (const lantern::AccountDevice& d : (*devices)->items)
            list.push_back({ .name = text(d.device), .app = d.app ? text(d.app->name) : "",
                             .used = library::posix_time(text(d.last_used)), .current = d.current.value_or(false) });
    } else {
        klog::warn("lantern", "account: devices left out: {}", devices ? "a newer version" : plain(devices.error()));
    }

    const auto& limits = client.server()->limits;
    out->activity_days = limits ? count_of(limits->activity_days, 0) : 0;
    if (out->activity_days == 0) {
        klog::debug("lantern", "account: the server keeps no activity");
        return;
    }
    page.page_size = (uint32_t)server_space::MAX_ACTIVITY;
    if (const auto done = client.account_activity(page); done && *done) {
        auto& list = out->activity.emplace();
        for (const lantern::ActivityItem& item : (*done)->items)
            if (const auto kind = kind_of(std::string_view(item.kind)))
                list.push_back({ .kind = *kind, .subject = subject_of(item, *kind), .when = library::posix_time(text(item.time)) });
    } else {
        klog::warn("lantern", "account: activity left out: {}", done ? "a newer version" : plain(done.error()));
    }
}
}   // namespace

ServerReply read_server(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store)
{
    ServerReply r;
    Connected   c = connect(server, env, store);
    r.got        = got_of(c);
    r.detail     = c.why;
    r.suspension = c.suspension;
    if (r.got != Got::OK) return r;

    const lantern::Handshake& hs = *c.client->server();
    server_space::Server&     s = r.server;
    s.name    = c.name;
    s.address = library::short_address(c.endpoint);   // an http:// one keeps its scheme, to be seen
    if (hs.software) s.software = text(hs.software->name) + (hs.software->version.empty() ? "" : " " + text(hs.software->version));
    if (env.trust.seen()) {
        const auto key = lantern::short_form(*env.trust.seen());
        s.key.assign(key.data(), key.size());
        s.key_checked = env.trust.pinned() == env.trust.seen();
    }
    if (hs.about) {
        s.provider    = text(hs.about->provider);
        s.text        = text(hs.about->text);
        s.account_url = text(hs.about->account_url);
        if (hs.about->website) s.website = text(hs.about->website->url);
        if (const auto icon = c.client->server_icon()) {
            const auto* bytes = reinterpret_cast<const uint8_t*>(icon->data());
            s.logo.assign(bytes, bytes + icon->size());
        }
    }
    klog::debug("lantern", "server read: about {}, picture {} byte(s), key checked {}", hs.about.has_value(), s.logo.size(), s.key_checked);
    return r;
}

server_space::AccountReply read_account(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store)
{
    server_space::AccountReply r;
    Connected                  c = connect(server, env, store);
    r.got        = got_of(c);
    r.detail     = c.why;
    r.suspension = c.suspension;
    if (r.got != Got::OK) return r;
    server_space::Account& a = r.account;

    if (c.client->offers(lantern::Family::account) == 0) {
        const lantern::HandshakeAccount& mine = c.client->server()->account;
        klog::info("lantern", "account: this server has none to show");
        a.name    = text(mine.name);
        a.max_age = age_of(mine.rating_cap);
        return r;
    }
    const auto answer = c.client->account();
    if (!answer) {
        r.got    = got_of(answer.error());
        r.detail = plain(answer.error());
        klog::warn("lantern", "account: not read: {}", r.detail);
        return r;
    }
    if (!*answer) {
        r.got    = Got::FAILED;
        r.detail = "the account is in a newer version than this one reads";
        return r;
    }
    const lantern::AccountDetails& d = **answer;
    a.name     = text(d.name);
    a.since    = library::posix_time(text(d.created));
    a.max_age  = age_of(d.device.rating_cap);
    a.unread   = count_of(d.totals.unread, 0);
    a.saves    = count_of(d.totals.saves, -1);
    a.requests = count_of(d.totals.requests, -1);
    // What signing in again would add, which the screen names.
    if (has_scope(d.device.scopes, "account")) {
        for (const std::string_view s : SHOWN)
            if (has_scope(d.scopes, s) && !has_scope(d.device.scopes, s)) a.missing.emplace_back(s);
        read_lists(*c.client, &a);
    } else {
        if (may_gain_account(server, *c.client)) a.missing.emplace_back("account");
        if (may_gain_messages(server, *c.client)) a.missing.emplace_back("messages");
    }
    a.limited = !a.missing.empty();
    klog::info("lantern", "account read, signing in again would show more: {}", a.limited);
    return r;
}

bool clear_activity(const lantern_kit::Server& server, Env& env, lantern::CredentialStore& store, std::string* why)
{
    Connected c = connect(server, env, store);
    if (c.status != Status::Ok) {
        *why = c.why;
        return false;
    }
    if (const auto done = c.client->erase_activity(); !done) {
        *why = why_of(done.error());
        return false;
    }
    klog::info("lantern", "account: activity erased on the server");
    return true;
}

}   // namespace lantern_app
