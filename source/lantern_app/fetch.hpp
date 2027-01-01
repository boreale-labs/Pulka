// What Pulka reads of a Lantern server once connected to it (the kit's
// lantern_kit/session signs in and keeps the connection): the apps and their
// sections as a library::Catalog, the games' sheets, and
// whether signing in again would give this console more.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "lantern_app/catalog_map.hpp"
#include "lantern_kit/session.hpp"
#include "util/services.hpp"
#include "library/catalog.hpp"
#include "util/app_backup.hpp"

namespace lantern_app
{

struct Fetched
{
    lantern_kit::Status status = lantern_kit::Status::Failed;
    std::string     why;
    bool            closed = false;   // Failed: the server is in maintenance (action/maintenance_flow says until when)
    // Failed: what the server requires of this app is not agreed to (SPEC.md § 5.10). Nothing is wrong with it: `why`
    // is one of library::TERMS_REFUSED (not called any more) and library::TERMS_HELD (it answers nothing else).
    bool            terms = false;
    library::Catalog catalog;
    std::string     endpoint;   // the address used
    bool            on_lan = false;
    std::string     name;       // the server's own (handshake)
    std::string     uid;
    bool            cheats = false, saves = false, requests = false;   // what the server offers besides packages
    bool            account = false;         // the server has an account to show (§ 5.8)
    bool            account_again = false;   // signing in again would let this console read it (may_gain_account)
    bool            messages_again = false;  // the same for its messages (§ 5.9, may_gain_messages)
    app_backup::Offer app_backups = app_backup::Offer::NONE;   // Pulka's own backups there (§ 9.5)
    // The server ranks games for its accounts (§ 5.10): how many accounts a game needs to be in a list. Unset: it
    // does not, or its sections could not be read (whether it has lists yet is not known then).
    std::optional<uint64_t> rankings;
    std::vector<ServerTitle> titles;   // its sheets for the games of the catalogue (the first MAX_SHEETS)
    // What the server signs in advance for when it is away (SPEC.md § 27.6), the mirrors that take it with it; null: none
    // given, or taken back. When it could not be asked for again, the one had until then.
    std::shared_ptr<const lantern::KeptPermit> permit;
    bool            took_back = false;   // its answer has the permit kept here erased (lantern::offline_erases)
    // No game of it is shown: the server has no library (§ 6, lantern_kit::no_library), or the person turned its games off
    // (§ 5.12). Neither is an error, and nothing kept on the card is erased.
    bool            no_library = false;
    bool            games_off = false;
};

// "Not signed in for that yet": the server offers accounts, this console's
// token cannot read its own, and the console never asked (it paired with an
// earlier Pulka: a token never gains a scope). Not when it asked and was
// refused: asking again would give the same.
bool may_gain_account(const lantern_kit::Server& server, const lantern::Client& client);
// The same for its messages; and when the account was given that right after
// this console signed in, which takes a question to a server that lets it read
// the account. Blocks.
bool may_gain_messages(const lantern_kit::Server& server, lantern::Client& client);
// The access was asked for without the games (another Boréale app's earlier
// version shares it): signing in again gives them. Not when it did ask.
bool lacks_library(const lantern_kit::Server& server, const lantern::Client& client);
bool has_scope(std::span<const lantern::String> scopes, std::string_view scope);

// Takes out of `f` what the person turned off of this server (SPEC.md § 5.12): for what was read before it was turned
// off. Nothing on the card is touched.
void apply_switches(Fetched& f, services::Extras off);
// Whether this console may go on without the server of this uid, by its mirrors and the consoles nearby: neither its
// games, that nor those are turned off.
bool may_go_without(const std::string& uid);

// The apps and sections of a paired server. NotPaired when no token is kept
// for its uid (it was never paired, or the credentials were erased). `kept`:
// the permit had of it, asked for again once a day.
Fetched fetch(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store,
              const std::shared_ptr<const lantern::KeptPermit>& kept = nullptr);

// One game's title sheet, asked again (its popularity changes without the change
// feed saying so). Nothing when the server could not be asked. Blocks.
std::optional<library::Sheet> read_sheet(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store,
                                         uint64_t game);

}   // namespace lantern_app
