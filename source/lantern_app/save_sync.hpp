// save_sync — the console's copies of its games' saves sent to a Lantern
// server, encrypted here with the person's save key (lantern SPEC.md §§ 9.3,
// 9.4 and 9.6): each names the backup it follows and says, sealed, whose it is
// and what it holds, so that another console can tell which is newer and the
// person can choose when two went their own ways. What to send and what was
// sent is saves/sync_book's; here is only how it reaches a server. A cut
// upload resumes with the same bytes. Nothing is written into a save, and
// nothing is erased on the server: a full account stops the run and says so.
//
// Every call blocks and connects for itself: off the UI thread. Host-tested
// over a scripted server (tests/lantern_save_sync).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <lantern/encrypted_save.hpp>

#include "lantern_kit/servers.hpp"
#include "lantern_kit/session.hpp"

namespace lantern_app
{

enum class SyncGot
{
    DONE,          // all that was due went, but those counted in too_big and refused
    STOPPED,       // cut by the caller: what is under way resumes
    FAILED,        // no answer, or one that says nothing: see why
    NOT_OFFERED,   // the server cannot keep a line of saves it cannot read
    NO_RIGHT,      // this access has no right to saves
    FULL,          // the account's room for saves is full
    CLOSED,        // the server takes no new saves
};

struct SyncLook
{
    SyncGot                  got = SyncGot::FAILED;   // DONE: saves may be sent
    std::string              why;
    std::vector<std::string> key_ids;   // of the encrypted saves the account has there
};
// Whether the server takes encrypted saves from this access, and under which keys it has some.
SyncLook look_at_saves(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store);

struct SyncReport
{
    SyncGot     got = SyncGot::FAILED;
    std::string why;              // of the first failure
    size_t      sent = 0;
    size_t      too_big = 0;      // saves larger than the server takes
    size_t      refused = 0;      // saves it would not take
};

struct SyncHooks
{
    // Asked before every save sent (SPEC.md § 5.12, L-5.12-3): the person's yes,
    // and a server that takes new ones. Unset: yes.
    std::function<bool(const lantern::Client&, const std::string& uid)> may_send;
    // Stop as soon as possible. Asked between the pieces of an upload.
    std::function<bool()> stop{};
    // Before each save: its place from 0, how many there are, and the game.
    std::function<void(size_t at, size_t of, const std::string& game)> progress{};
};

// Every copy due (sync_book::due) sent to `server`, the upload left under way first.
SyncReport send_saves(const lantern_kit::Server& server, lantern_kit::Env& env, lantern::CredentialStore& store,
                      const lantern::SaveKey& key, const std::string& data_dir, const SyncHooks& hooks = {});

}   // namespace lantern_app
