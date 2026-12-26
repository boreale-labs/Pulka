// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/given.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include <aurore/extern/nlohmann/json.hpp>

#include "util/klog.hpp"

namespace install
{
namespace
{
using json = nlohmann::json;
constexpr int    SCHEMA = 1;
constexpr size_t REMEMBER_READ = 0x10000;       // a read longer than this is not one of the tables
constexpr size_t REMEMBER_MOST = 4u << 20;      // of all that is remembered

std::string hex_of(std::span<const uint8_t> bytes)
{
    static const char digits[] = "0123456789abcdef";
    std::string       out;
    out.reserve(bytes.size() * 2);
    for (const uint8_t b : bytes) {
        out += digits[b >> 4];
        out += digits[b & 15];
    }
    return out;
}

bool bytes_of(std::string_view hex, std::vector<uint8_t>& out)
{
    if (hex.size() % 2) return false;
    const auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    out.resize(hex.size() / 2);
    for (size_t i = 0; i < out.size(); i++) {
        const int a = digit(hex[2 * i]), b = digit(hex[2 * i + 1]);
        if (a < 0 || b < 0) return false;
        out[i] = (uint8_t)(a * 16 + b);
    }
    return true;
}

// A content of the package that the console holds as it is: "<32 hex digits>.nca" or ".cnmt.nca", of the same size.
std::optional<ContentId> held_as_it_is(const PackageFile& f, Console& console)
{
    if (f.name.size() < 36 || !f.name.ends_with(".nca")) return std::nullopt;
    const std::string_view rest = std::string_view(f.name).substr(32);
    if (rest != ".nca" && rest != ".cnmt.nca") return std::nullopt;
    const auto id = content_id_from_hex(f.name.substr(0, 32));
    if (!id || console.content_size(*id) != f.size) return std::nullopt;
    return id;
}
}   // namespace

bool Given::whole() const
{
    uint64_t at = 0;
    for (const Piece& p : this->pieces) {
        if (p.offset != at || p.length == 0 || p.length > this->size - at) return false;
        if (!p.content && (p.at > this->kept.size() || p.length > this->kept.size() - p.at)) return false;
        if (p.content && p.at + p.length < p.at) return false;
        at += p.length;
    }
    return at == this->size && this->size > 0;
}

std::map<ContentId, uint64_t> Given::contents() const
{
    std::map<ContentId, uint64_t> out;
    for (const Piece& p : this->pieces)
        if (p.content) out[*p.content] = std::max(out[*p.content], p.at + p.length);
    return out;
}

Done Given::read(Console& console, uint64_t offset, std::span<uint8_t> out) const
{
    if (offset > this->size || out.size() > this->size - offset) return fail("past the package's end");
    for (const Piece& p : this->pieces) {
        const uint64_t from = std::max(offset, p.offset), to = std::min<uint64_t>(offset + out.size(), p.offset + p.length);
        if (from >= to) continue;
        const auto     into = out.subspan((size_t)(from - offset), (size_t)(to - from));
        const uint64_t at = p.at + (from - p.offset);
        if (!p.content) {
            if (at > this->kept.size() || into.size() > this->kept.size() - at) return fail("the bytes kept are too few");
            std::memcpy(into.data(), this->kept.data() + at, into.size());
        } else if (const Done got = console.read_content(*p.content, at, into); !got) {
            return got;
        }
    }
    return {};
}

std::string Given::write() const
{
    json list = json::array();
    for (const Piece& p : this->pieces) {
        json one = {{"offset", p.offset}, {"length", p.length}, {"at", p.at}};
        if (p.content) one["content"] = content_id_hex(*p.content);
        list.push_back(std::move(one));
    }
    return json{{"schema", SCHEMA}, {"size", this->size}, {"pieces", std::move(list)}, {"kept", hex_of(this->kept)}}.dump();
}

bool Given::newer(std::string_view text)
{
    const json doc = json::parse(text, nullptr, false);
    return doc.is_object() && doc.contains("schema") && doc["schema"].is_number_integer() && doc["schema"].get<int64_t>() > SCHEMA;
}

Parsed<Given> Given::parse(std::string_view text)
{
    const json doc = json::parse(text, nullptr, false);
    if (!doc.is_object()) return fail("not a map of a given game");
    if (!doc.contains("schema") || !doc["schema"].is_number_integer() || doc["schema"].get<int64_t>() != SCHEMA)
        return fail("a map of another schema");
    Given g;
    if (!doc.contains("size") || !doc["size"].is_number_unsigned() || !doc.contains("pieces") || !doc["pieces"].is_array() ||
        !doc.contains("kept") || !doc["kept"].is_string() || !bytes_of(doc["kept"].get_ref<const std::string&>(), g.kept))
        return fail("a map with a member missing or of another kind");
    g.size = doc["size"].get<uint64_t>();
    for (const json& one : doc["pieces"]) {
        if (!one.is_object()) return fail("a piece that is not one");
        Piece p;
        for (const auto& [name, to] : {std::pair{"offset", &p.offset}, {"length", &p.length}, {"at", &p.at}}) {
            if (!one.contains(name) || !one[name].is_number_unsigned()) return fail("a piece with a member missing");
            *to = one[name].get<uint64_t>();
        }
        if (one.contains("content")) {
            if (!one["content"].is_string()) return fail("a piece of a content that is not named");
            p.content = content_id_from_hex(one["content"].get<std::string>());
            if (!p.content) return fail("a piece of a content that is not named");
        }
        g.pieces.push_back(p);
    }
    if (!g.whole()) return fail("a map that is not the whole package");
    return g;
}

// ---- what passes

void HeadsSource::remember(uint64_t offset, const uint8_t* data, size_t n)
{
    auto& slot = this->had[offset];
    if (slot.size() >= n) return;   // the same bytes, had already
    if (this->total - slot.size() + n > REMEMBER_MOST) {
        if (slot.empty()) this->had.erase(offset);
        return;
    }
    this->total += n - slot.size();
    slot.assign(data, data + n);
}

Done HeadsSource::read(uint64_t offset, uint8_t* out, size_t n)
{
    const Done got = this->inner.read(offset, out, n);
    if (got && n > 0 && n <= REMEMBER_READ) this->remember(offset, out, n);
    return got;
}

Done HeadsSource::stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink)
{
    std::vector<uint8_t> head;
    const size_t         want = (size_t)std::min<uint64_t>(length, GIVEN_HEAD);
    head.reserve(want);
    bool taken = false;
    const Done got = this->inner.stream(offset, length, [&](const uint8_t* data, size_t n) {
        if (head.size() < want) head.insert(head.end(), data, data + std::min(n, want - head.size()));
        if (!taken && head.size() == want) {
            // What was had of a stream that began here before may be what again() doubted: the last read stands.
            if (const auto it = this->had.find(offset); it != this->had.end()) {
                this->total -= it->second.size();
                this->had.erase(it);
            }
            this->remember(offset, head.data(), head.size());
            taken = true;
        }
        return sink(data, n);
    });
    return got;
}

Done HeadsSource::recall(uint64_t offset, uint8_t* out, size_t n)
{
    // What was read in several goes (a table's header, then its entries) is put together again.
    size_t done = 0;
    while (done < n) {
        auto it = this->had.upper_bound(offset + done);
        if (it == this->had.begin()) break;
        --it;
        const uint64_t inside = offset + done - it->first;
        if (inside >= it->second.size()) break;
        const size_t take = (size_t)std::min<uint64_t>(n - done, it->second.size() - inside);
        std::memcpy(out + done, it->second.data() + inside, take);
        done += take;
    }
    if (done == n) return {};
    klog::verbose("install", "given: {} bytes at {} asked of the source again", n, offset);
    return this->inner.read(offset, out, n);
}

// ---- the map

Parsed<Given> note_given(uint64_t size, const ReadAt& read, const Package& pkg, Console& console)
{
    if (size == 0) return fail("a package of no known size");
    struct Held
    {
        const PackageFile* file;
        ContentId          id;
    };
    std::vector<Held> held;
    for (const PackageFile& f : pkg.files)
        if (f.size > 0 && f.offset <= size && f.size <= size - f.offset)
            if (const auto id = held_as_it_is(f, console)) held.push_back({&f, *id});
    std::sort(held.begin(), held.end(), [](const Held& a, const Held& b) { return a.file->offset < b.file->offset; });

    Given g;
    g.size = size;
    uint64_t at = 0;
    Done     failed;
    // [from, from + n) of the package, kept as it is.
    const auto keep = [&](uint64_t from, uint64_t n) {
        if (n == 0 || !failed) return;
        if (n > GIVEN_KEPT_MAX - g.kept.size()) {
            failed = fail("the console holds too little of this package to give it");
            return;
        }
        const size_t had = g.kept.size();
        g.kept.resize(had + (size_t)n);
        if (const Done got = read(from, g.kept.data() + had, (size_t)n); !got) {
            failed = fail("the package could not be read again: " + got.error());
            return;
        }
        if (!g.pieces.empty() && !g.pieces.back().content && g.pieces.back().offset + g.pieces.back().length == from) g.pieces.back().length += n;
        else g.pieces.push_back({from, n, std::nullopt, had});
    };
    // The same from the content `id`, where it holds these very bytes.
    const auto from_content = [&](uint64_t from, uint64_t n, const ContentId& id, uint64_t inside) {
        if (n == 0) return;
        Given::Piece* last = g.pieces.empty() ? nullptr : &g.pieces.back();
        if (last && last->content == id && last->offset + last->length == from && last->at + last->length == inside) last->length += n;
        else g.pieces.push_back({from, n, id, inside});
    };

    std::vector<uint8_t> ours(GIVEN_HEAD), theirs(GIVEN_HEAD);
    for (const Held& h : held) {
        if (h.file->offset < at) continue;   // a file inside another: what it holds is kept with the first
        keep(at, h.file->offset - at);
        if (!failed) return std::unexpected(failed.error());
        // The first bytes, sector by sector: installing a content changes at most its header.
        const size_t head = (size_t)std::min<uint64_t>(h.file->size, GIVEN_HEAD);
        if (const Done got = read(h.file->offset, theirs.data(), head); !got) return fail("the package could not be read again: " + got.error());
        if (const Done got = console.read_content(h.id, 0, std::span(ours.data(), head)); !got) return fail("a content could not be read again: " + got.error());
        size_t changed = 0;
        for (size_t s = 0; s < head; s += GIVEN_SECTOR) {
            const size_t n = std::min(GIVEN_SECTOR, head - s);
            if (std::memcmp(ours.data() + s, theirs.data() + s, n) == 0) {
                from_content(h.file->offset + s, n, h.id, s);
            } else {
                changed++;
                keep(h.file->offset + s, n);
                if (!failed) return std::unexpected(failed.error());
            }
        }
        if (changed) klog::debug("install", "given: {} sector(s) of {} are not what the console keeps", changed, h.file->name);
        from_content(h.file->offset + head, h.file->size - head, h.id, head);
        at = h.file->offset + h.file->size;
    }
    keep(at, size - at);
    if (!failed) return std::unexpected(failed.error());
    klog::info("install", "given: the package of {} bytes is {} piece(s) of {} content(s) and {} bytes kept", size, g.pieces.size(),
               g.contents().size(), g.kept.size());
    return g;
}

}   // namespace install
