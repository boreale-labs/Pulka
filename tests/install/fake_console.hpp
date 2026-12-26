// The console in memory that the install suites install to: its placeholders, contents, content meta records,
// application records and tickets, with a failure injected at the n-th call of a step.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <algorithm>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "install/installer.hpp"
#include "packages.hpp"

namespace test_install
{
using namespace install;

struct FakeConsole : Console
{
    std::map<ContentId, Bytes>        held, contents;   // placeholders, contents
    std::map<ContentId, size_t>       flushed;          // of a placeholder, the bytes on the card (the rest is in the cache)
    std::map<std::string, Bytes>      meta;   // committed
    std::map<std::string, Bytes>      meta_pending;
    std::set<std::string>             meta_removed;
    std::vector<std::pair<uint64_t, MetaKey>> app_records;
    std::vector<std::pair<Bytes, Bytes>>      tickets;
    std::vector<std::pair<uint64_t, uint32_t>> changed;   // what the console was told: the application, its launch version
    void application_changed(uint64_t app, uint32_t launch_version) override { changed.push_back({app, launch_version}); }
    uint64_t                          space = 1u << 30;
    uint32_t                          version = 0x0c0000;   // 12.0.0
    // A failure injected at the n-th call of `fail_at` (0: none).
    std::string fail_at;
    int         fail_n = 0, calls = 0;
    std::chrono::milliseconds slow{0};   // each write

    static std::string key(const MetaKey& k) { return std::to_string(k.id) + ":" + std::to_string(k.version); }
    Done               inject(const char* what)
    {
        if (fail_at == what && ++calls == fail_n) return fail(std::string("injected: ") + what);
        return {};
    }
    bool has_content(const ContentId& id) override { return contents.count(id) != 0; }
    Done create_placeholder(const ContentId& id, uint64_t size) override
    {
        if (const Done r = inject("create"); !r) return r;
        if (held.count(id)) return fail("placeholder exists");
        held[id].reserve(size);
        return {};
    }
    Done write_placeholder(const ContentId& id, uint64_t offset, const uint8_t* data, size_t size) override
    {
        if (const Done r = inject("write"); !r) return r;
        if (slow.count()) std::this_thread::sleep_for(slow);
        Bytes& p = held.at(id);
        // In order, or again over what was written last (a resumed install
        // goes on from its journal's offset, which may be behind).
        if (offset > p.size()) return fail("write out of order");
        p.resize(offset);
        p.insert(p.end(), data, data + size);
        return {};
    }
    Done flush_placeholders() override
    {
        if (const Done r = inject("flush"); !r) return r;
        for (const auto& [id, bytes] : held) flushed[id] = bytes.size();
        return {};
    }
    Done register_placeholder(const ContentId& id) override
    {
        if (const Done r = inject("register"); !r) return r;
        contents[id] = held.at(id);
        return {};
    }
    void     delete_placeholder(const ContentId& id) override { held.erase(id); }
    bool     has_placeholder(const ContentId& id) override { return held.count(id) != 0; }
    std::vector<ContentId> placeholders() override
    {
        std::vector<ContentId> out;
        for (const auto& kv : held) out.push_back(kv.first);
        return out;
    }
    std::optional<uint64_t> content_size(const ContentId& id) override
    {
        const auto it = contents.find(id);
        if (it == contents.end()) return std::nullopt;
        return it->second.size();
    }
    Done read_content(const ContentId& id, uint64_t at, std::span<uint8_t> out) override
    {
        const auto it = contents.find(id);
        if (it == contents.end() || at > it->second.size() || out.size() > it->second.size() - at) return fail("content gone");
        std::copy_n(it->second.begin() + (long)at, out.size(), out.begin());
        return {};
    }
    void     delete_content(const ContentId& id) override { contents.erase(id); }
    uint64_t free_space() override { return space; }
    std::optional<Bytes> get_meta(const MetaKey& k) override
    {
        const auto it = meta.find(key(k));
        if (it == meta.end()) return std::nullopt;
        return it->second;
    }
    Done set_meta(const MetaKey& k, const Bytes& record) override
    {
        if (const Done r = inject("set_meta"); !r) return r;
        meta_pending[key(k)] = record;
        meta_removed.erase(key(k));
        return {};
    }
    Done remove_meta(const MetaKey& k) override
    {
        meta_pending.erase(key(k));
        meta_removed.insert(key(k));
        return {};
    }
    Done commit_meta() override
    {
        if (const Done r = inject("commit"); !r) return r;
        for (auto& kv : meta_pending)
            meta[kv.first] = kv.second;
        for (const auto& k : meta_removed)
            meta.erase(k);
        meta_pending.clear();
        meta_removed.clear();
        return {};
    }
    Done push_application_record(uint64_t app, const MetaKey& k) override
    {
        if (const Done r = inject("record"); !r) return r;
        app_records.push_back({app, k});
        return {};
    }
    Done import_ticket(const Bytes& t, const Bytes& c) override
    {
        if (const Done r = inject("ticket"); !r) return r;
        tickets.push_back({t, c});
        return {};
    }
    uint32_t system_version() override { return version; }
};

}   // namespace test_install
