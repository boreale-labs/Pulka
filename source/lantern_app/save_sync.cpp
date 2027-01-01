// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/save_sync.hpp"

#include <algorithm>
#include <cstdio>
#include <format>
#include <optional>
#include <string_view>
#include <sys/stat.h>

#include <lantern/lantern.hpp>
#include <lantern/save_lineage.hpp>

#include "lantern_app/why.hpp"
#include "saves/local_backups.hpp"
#include "saves/sync_book.hpp"
#include "util/klog.hpp"

namespace lantern_app
{
using namespace lantern_kit;

namespace
{
constexpr std::string_view PLATFORM = "switch";

std::string title_text(uint64_t id) { return std::format("{:016X}", id); }

std::string hex_of(const uint8_t* bytes, size_t size)
{
    std::string out;
    for (size_t i = 0; i < size; i++) out += std::format("{:02x}", bytes[i]);
    return out;
}

std::string hex_of(const lantern::Digest& d)
{
    const auto h = lantern::to_hex(d);
    return std::string(h.data(), h.size());
}

bool header_from(const std::string& hex, lantern::SaveHeader* out)
{
    if (hex.size() != out->size() * 2) return false;
    for (size_t i = 0; i < out->size(); i++) {
        unsigned byte = 0;
        if (std::sscanf(hex.c_str() + i * 2, "%2x", &byte) != 1) return false;
        (*out)[i] = (uint8_t)byte;
    }
    return true;
}

bool may_save(const lantern::Client& client)
{
    return std::ranges::any_of(client.server()->account.scopes, [](const lantern::String& s) { return std::string_view(s) == "saves"; });
}

// Why saves cannot be sent with this client; DONE when they can.
SyncGot allowed(const lantern::Client& client)
{
    if (!may_save(client)) return SyncGot::NO_RIGHT;
    const bool lineage = client.server()->limits && client.server()->limits->save_lineage.value_or(false);
    if (client.offers(lantern::Family::saves) == 0 || client.offers(lantern::Family::encrypted_saves) == 0 || !lineage)
        return SyncGot::NOT_OFFERED;
    return SyncGot::DONE;
}

// A copy's file, read for the upload. A read asked after `stop` fails, which
// ends the upload where it is.
struct FileSource final : lantern::UploadSource
{
    ~FileSource() override
    {
        if (file) std::fclose(file);
    }
    bool open(const std::string& path)
    {
        struct stat st;
        if (::stat(path.c_str(), &st) != 0 || st.st_size <= 0) return false;
        size = (uint64_t)st.st_size;
        file = std::fopen(path.c_str(), "rb");
        return file != nullptr;
    }
    lantern::Result<void> read(std::uint64_t offset, std::span<std::byte> out) override
    {
        if (on_read) on_read();
        if (stopped && stopped()) return lantern::fail(lantern::Category::storage, "stopped");
        if (std::fseek(file, (long)offset, SEEK_SET) != 0 || std::fread(out.data(), 1, out.size(), file) != out.size())
            return lantern::fail(lantern::Category::storage, "the copy could not be read");
        return {};
    }
    std::FILE*            file = nullptr;
    uint64_t              size = 0;
    std::function<bool()> stopped;
    std::function<void()> on_read;
};

// What one save came to.
enum class One
{
    SENT,
    NEXT,   // counted, the run goes on
    STOP,   // the run ends: report->got says why
};

struct Run
{
    lantern::Client&       client;
    Env&                   env;
    const lantern::SaveKey& key;
    const std::string&     data_dir;
    const std::string      uid;
    const SyncHooks&       hooks;
    sync_book::Book        book;
    SyncReport             report;
    // The account's saves there as the run began.
    std::vector<std::pair<std::string, std::string>> there;   // sha256, save_id

    bool keep() { return sync_book::write(data_dir, book); }

    void abandon(const sync_book::Pending& p)
    {
        if (!p.url.empty()) {
            if (const auto gone = client.abandon_upload(p.url); !gone) klog::debug("sync", "upload not abandoned: {}", why_of(gone.error()));
        }
        sync_book::clear_pending(book, uid);
        (void)keep();
    }

    void done(const sync_book::Pending& p, const std::string& save_id)
    {
        sync_book::sent(book, uid, p.title_id, p.tag, p.file, p.content, save_id);
        sync_book::clear_pending(book, uid);
        report.sent++;
        klog::info("sync", "save of {:016X} sent", p.title_id);
        if (!keep() && report.why.empty()) report.why = "the card could not be written";
    }

    // The person of the user of this tag, drawn at random the first time (L-9.6-6).
    std::optional<std::string> person(const std::string& tag)
    {
        std::string id = sync_book::person(book, tag);
        if (id.size() == 32) return id;
        const auto drawn = lantern::new_person_id(env.random);
        if (!drawn) return std::nullopt;
        id.assign(drawn->data(), drawn->size());
        sync_book::set_person(book, tag, id);
        if (!keep()) return std::nullopt;   // never one that the next run would not find
        return id;
    }

    One failed(const lantern::Error& error, const sync_book::Pending& p)
    {
        const uint16_t status = error.status();
        const std::string why = why_of(error);
        klog::warn("sync", "save of {:016X} not sent: {} ({})", p.title_id, why, status);
        if (report.why.empty()) report.why = why;
        if (status == 413) {
            sync_book::clear_pending(book, uid);
            (void)keep();
            report.got = SyncGot::FULL;
            return One::STOP;
        }
        if (status == 401 || status == 403) {
            report.got = status == 403 ? SyncGot::NO_RIGHT : SyncGot::FAILED;
            return One::STOP;
        }
        // No answer, or a server that cannot answer now: the upload is kept for later.
        if (status == 0 || status >= 500 || status == 429) {
            report.got = SyncGot::FAILED;
            return One::STOP;
        }
        abandon(p);
        report.refused++;
        return One::NEXT;
    }

    // `due`'s copy sent, `p` (under way) with it. `fresh`: nothing was sent of it yet.
    One send(const sync_book::Due& due, sync_book::Pending p, bool fresh)
    {
        if (hooks.may_send && !hooks.may_send(client, uid)) {
            report.got = SyncGot::CLOSED;
            klog::info("sync", "no more saves are sent to this server");
            return One::STOP;
        }
        FileSource file;
        file.stopped = hooks.stop;
        if (!file.open(due.dir + "/" + p.file)) {
            klog::warn("sync", "a copy of {:016X} is gone before it was sent", p.title_id);
            abandon(p);
            return One::NEXT;
        }
        const auto&    limits = client.server()->limits;
        const uint64_t limit = limits ? limits->save_size.value_or(0) : 0;
        if (limit && lantern::encrypted_save_size(file.size) > limit) {
            report.too_big++;
            if (!fresh) abandon(p);
            klog::warn("sync", "save of {:016X}: {} bytes, more than the server takes", p.title_id, file.size);
            return One::NEXT;
        }
        const auto broken = [&](const lantern::Error& e) {
            if (hooks.stop && hooks.stop()) {
                report.got = SyncGot::STOPPED;
                return One::STOP;
            }
            if (report.why.empty()) report.why = why_of(e);
            klog::warn("sync", "save of {:016X}: not encrypted: {}", p.title_id, why_of(e));
            if (!fresh) abandon(p);
            report.refused++;
            return One::NEXT;
        };
        lantern::SaveHeader header{};
        if (fresh) {
            const auto made = lantern::make_save_header(key, env.random);
            if (!made) return broken(made.error());
            header = *made;
            p.header = hex_of(header.data(), header.size());
        } else if (!header_from(p.header, &header)) {
            abandon(p);
            return One::NEXT;
        }
        auto sealed = lantern::EncryptingSource::create(key, header, file, file.size);
        if (!sealed) {
            // Another key's header: a new upload, from the start, at the next run.
            if (!fresh) abandon(p);
            return broken(sealed.error());
        }
        const auto digest = sealed->digest();
        if (!digest) return broken(digest.error());
        if (!fresh && hex_of(*digest) != p.sha256) {
            abandon(p);   // the file is not what it was
            return One::NEXT;
        }
        p.sha256 = hex_of(*digest);

        lantern::UploadRequest request;
        if (const auto described = sealed->describe(request); !described) return broken(described.error());
        request.kind = lantern::String(due.copy.kind);
        if (due.copy.version) request.game_version_code = due.copy.version;
        const sync_book::Line line = sync_book::line(book, uid, p.title_id, p.tag);
        std::vector<std::string_view> parents;
        if (!line.base.empty()) parents.emplace_back(line.base);
        request.parents.emplace();
        for (const std::string_view parent : parents) request.parents->emplace_back(parent);

        lantern::SaveBlock block;
        block.sha256 = *digest;
        block.parents = request.parents;
        if (due.copy.kind == "account") {
            const auto who = person(p.tag);
            if (!who) {
                if (report.why.empty()) report.why = "the card could not be written";
                report.got = SyncGot::FAILED;
                return One::STOP;
            }
            block.person = lantern::String(*who);
            block.name = lantern::String(due.copy.person);
        }
        if (const auto content = lantern::digest_from_hex(p.content)) block.content_sha256 = *content;
        const auto words = lantern::seal_save_block(key, PLATFORM, title_text(p.title_id), block, env.random);
        if (!words) return broken(words.error());
        request.sealed = *words;

        lantern::UploadProgress progress;
        if (p.url.size() <= progress.url.size()) {
            std::ranges::copy(p.url, progress.url.begin());
            progress.url_size = p.url.size();
            progress.offset = p.offset;
            progress.chunk_size = p.chunk;
        }
        // Kept before the first byte goes, then as soon as the server said where.
        sync_book::set_pending(book, uid, p);
        if (!keep()) {
            if (report.why.empty()) report.why = "the card could not be written";
            report.got = SyncGot::FAILED;
            return One::STOP;
        }
        const auto note = [&]() {
            if (progress.url_view() == p.url) return;
            p.url = std::string(progress.url_view());
            p.chunk = progress.chunk_size;
            sync_book::set_pending(book, uid, p);
            (void)keep();
        };
        file.on_read = note;
        const auto answer = client.upload_resumable(title_text(p.title_id), request, *sealed, progress, 1024 * 1024, PLATFORM);
        file.on_read = nullptr;
        if (!answer) {
            note();
            p.offset = progress.offset;
            sync_book::set_pending(book, uid, p);
            (void)keep();
            if (hooks.stop && hooks.stop()) {
                report.got = SyncGot::STOPPED;
                return One::STOP;
            }
            // An upload the server let go of: the next run starts it again.
            const uint16_t status = answer.error().status();
            if (!fresh && (status == 404 || status == 410)) {
                sync_book::clear_pending(book, uid);
                (void)keep();
                p.url.clear();
                p.offset = 0;
                return send(due, std::move(p), true);
            }
            return failed(answer.error(), p);
        }
        done(p, *answer ? std::string((*answer)->save_id) : std::string());
        return One::SENT;
    }
};
}   // namespace

SyncLook look_at_saves(const Server& server, Env& env, lantern::CredentialStore& store)
{
    SyncLook out;
    Connected link = connect(server, env, store);
    if (link.status != Status::Ok || !link.client) {
        out.why = link.why;
        klog::warn("sync", "server not reached: {}", out.why);
        return out;
    }
    out.got = allowed(*link.client);
    if (out.got != SyncGot::DONE) {
        klog::info("sync", "saves cannot be sent there: {}", (int)out.got);
        return out;
    }
    const auto saves = link.client->saves();
    if (!saves || !*saves) {
        out.why = saves ? "the server lists its saves in a newer version than this one reads" : why_of(saves.error());
        out.got = SyncGot::FAILED;
        return out;
    }
    for (const lantern::Save& s : (*saves)->saves) {
        if (!s.encryption) continue;
        const std::string id(s.encryption->key_id);
        if (std::ranges::find(out.key_ids, id) == out.key_ids.end()) out.key_ids.push_back(id);
    }
    return out;
}

SyncReport send_saves(const Server& server, Env& env, lantern::CredentialStore& store, const lantern::SaveKey& key,
                      const std::string& data_dir, const SyncHooks& hooks)
{
    SyncReport out;
    sync_book::Book book = sync_book::read(data_dir);
    if (book.newer || server.uid.empty()) {
        out.why = book.newer ? "a newer version of the app wrote the sync's file" : "not signed in to this server";
        return out;
    }
    Connected link = connect(server, env, store);
    if (link.status != Status::Ok || !link.client) {
        out.why = link.why;
        klog::warn("sync", "server not reached: {}", out.why);
        return out;
    }
    out.got = allowed(*link.client);
    if (out.got != SyncGot::DONE) return out;
    const auto saves = link.client->saves();
    if (!saves || !*saves) {
        out.why = saves ? "the server lists its saves in a newer version than this one reads" : why_of(saves.error());
        out.got = SyncGot::FAILED;
        return out;
    }
    Run run{ *link.client, env, key, data_dir, server.uid, hooks, std::move(book), std::move(out), {} };
    for (const lantern::Save& s : (*saves)->saves) run.there.emplace_back(hex_of(s.sha256), std::string(s.save_id));

    std::vector<sync_book::Due> due = sync_book::due(data_dir, run.book, run.uid);
    // The upload left under way, before anything newer of the same save.
    if (sync_book::Pending p; sync_book::pending(run.book, run.uid, &p)) {
        const auto there = std::ranges::find(run.there, p.sha256, &std::pair<std::string, std::string>::first);
        if (there != run.there.end()) {
            run.done(p, there->second);   // it arrived, its answer did not
        } else {
            sync_book::Due under{ p.title_id, "", local_backups::dir_of(data_dir, p.title_id), {} };
            const save_history::Index index = save_history::read(under.dir);
            under.copy = save_history::entry_of(index, p.file);
            if (under.copy.file.empty()) run.abandon(p);
            else if (run.send(under, p, false) == One::STOP) return run.report;
        }
        due = sync_book::due(data_dir, run.book, run.uid);
    }
    klog::info("sync", "{} save(s) to send", due.size());
    for (size_t i = 0; i < due.size(); i++) {
        if (hooks.stop && hooks.stop()) {
            run.report.got = SyncGot::STOPPED;
            return run.report;
        }
        if (hooks.progress) hooks.progress(i, due.size(), due[i].game.empty() ? title_text(due[i].title_id) : due[i].game);
        sync_book::Pending p;
        p.title_id = due[i].title_id;
        p.tag = due[i].copy.tag;
        p.file = due[i].copy.file;
        p.content = due[i].copy.content_sha256;
        if (run.send(due[i], std::move(p), true) == One::STOP) return run.report;
    }
    return run.report;
}

}   // namespace lantern_app
