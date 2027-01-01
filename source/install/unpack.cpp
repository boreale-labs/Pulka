// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "install/unpack.hpp"

#include <algorithm>
#include <array>
#include <cstring>

#include "install/bytes.hpp"
#include "install/content_stream.hpp"
#include "install/nca.hpp"
#include "install/pfs.hpp"
#include "util/klog.hpp"
#include "util/sha256.hpp"

namespace install
{
namespace
{
constexpr uint64_t MAGIC_NCZ_MASK = 0x00ffffffffffffffull;
constexpr uint64_t MAGIC_NCZ = 0x0054434553'5a434eull;   // "NCZSECT"
constexpr uint64_t NCZ_MAX_SECTIONS = 64;
constexpr uint64_t NCA_MAX = 1ull << 40;

void put64(uint8_t* p, uint64_t v)
{
    for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i));
}

// The NCA a .ncz of `size` bytes at `offset` comes to: where its last section ends.
Parsed<uint64_t> ncz_nca_size(Source& src, uint64_t offset, uint64_t size)
{
    uint8_t head[16];
    if (size < NCA_FULL_HEADER + sizeof head) return fail("an NCZ cut short");
    if (const Done r = src.read(offset + NCA_FULL_HEADER, head, sizeof head); !r) return fail(r.error());
    if ((le64(head) & MAGIC_NCZ_MASK) != MAGIC_NCZ) return fail("a .ncz file that is not an NCZ");
    const uint64_t count = le64(head + 8);
    if (!count || count > NCZ_MAX_SECTIONS) return fail("an NCZ with no section, or too many");
    std::vector<uint8_t> table((size_t)count * 0x40);
    if (size < NCA_FULL_HEADER + sizeof head + table.size()) return fail("an NCZ cut short");
    if (const Done r = src.read(offset + NCA_FULL_HEADER + sizeof head, table.data(), table.size()); !r) return fail(r.error());
    uint64_t end = NCA_FULL_HEADER;
    for (uint64_t i = 0; i < count; i++) {
        uint64_t stop = 0;
        if (!add_ok(le64(table.data() + i * 0x40), le64(table.data() + i * 0x40 + 8), &stop) || stop > NCA_MAX)
            return fail("an NCZ section out of range");
        end = std::max(end, stop);
    }
    return end;
}

bool content_id_of(const std::string& name, ContentId* id)
{
    if (name.size() < 32) return false;
    const auto nibble = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    for (size_t i = 0; i < 16; i++) {
        const int a = nibble(name[2 * i]), b = nibble(name[2 * i + 1]);
        if (a < 0 || b < 0) return false;
        (*id)[i] = (uint8_t)(a << 4 | b);
    }
    return name.size() == 32 || name[32] == '.';
}

UnpackPiece copy_piece(uint64_t offset, uint64_t size)
{
    UnpackPiece p;
    p.offset = offset;
    p.size = p.out_size = size;
    return p;
}

// One archive (PFS0, or HFS0) of the source, as the pieces of the result.
struct Made
{
    std::vector<UnpackPiece> pieces;
    uint64_t                 size = 0;
    bool                     changed = false;

    void add(UnpackPiece p)
    {
        if (!p.out_size) return;
        size += p.out_size;
        pieces.push_back(std::move(p));
    }
};

// The first `n` bytes of `pieces`, read back (headers, and the uncompressed start of an NCZ).
Parsed<std::vector<uint8_t>> head_of(Source& src, const std::vector<UnpackPiece>& pieces, uint64_t n)
{
    std::vector<uint8_t> out;
    for (const UnpackPiece& p : pieces) {
        if (out.size() >= n) break;
        const uint64_t take = std::min<uint64_t>(n - out.size(), p.out_size);
        if (!p.bytes.empty()) {
            out.insert(out.end(), p.bytes.begin(), p.bytes.begin() + (long)take);
        } else {
            if (p.ncz && take > NCA_FULL_HEADER) return fail("a hash covering more of an NCZ than its header");
            const size_t at = out.size();
            out.resize(at + (size_t)take);
            if (const Done r = src.read(p.offset, out.data() + at, (size_t)take); !r) return fail(r.error());
        }
    }
    if (out.size() != n) return fail("a hash covering more than its file");
    return out;
}

// `partitions`: this is a game card's root HFS0, whose files are HFS0s themselves.
Parsed<Made> rebuild(Source& src, uint64_t at, uint64_t length, bool partitions, uint32_t& contents)
{
    Made    out;
    uint8_t base[PFS_BASE_HEADER];
    if (length < sizeof base) return fail("an archive cut short");
    if (const Done r = src.read(at, base, sizeof base); !r) return fail(r.error());
    const auto hs = pfs_header_size(base);
    if (!hs || hs->size > length) return fail("not a PFS0 or HFS0 archive, or a header too big");
    std::vector<uint8_t> header((size_t)hs->size);
    if (const Done r = src.read(at, header.data(), header.size()); !r) return fail(r.error());
    const auto pfs = pfs_parse(header, length);
    if (!pfs) return fail(pfs.error());
    const bool   hfs = pfs->kind == PfsKind::Hfs0;
    const size_t entry = hfs ? 0x40 : 0x18;
    const size_t names = PFS_BASE_HEADER + pfs->entries.size() * entry;

    std::vector<size_t> order(pfs->entries.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::ranges::stable_sort(order, {}, [&](size_t i) { return pfs->entries[i].offset; });

    uint64_t src_end = hs->size;   // of the source, from `at`
    for (const size_t i : order) {
        const PfsEntry& e = pfs->entries[i];
        if (e.offset < src_end) return fail("an archive whose files overlap");
        out.add(copy_piece(at + src_end, e.offset - src_end));   // the gap before it
        src_end = e.offset + e.size;

        uint8_t* field = header.data() + PFS_BASE_HEADER + i * entry;
        const uint64_t start = out.size;
        Made           file;
        if (partitions) {
            auto inner = rebuild(src, at + e.offset, e.size, false, contents);
            if (!inner) return fail(inner.error());
            if (inner->changed) file = std::move(*inner);
            else file.add(copy_piece(at + e.offset, e.size));
        } else if (e.name.ends_with(".ncz")) {
            UnpackPiece p;
            p.ncz = true;
            p.offset = at + e.offset;
            p.size = e.size;
            if (!content_id_of(e.name, &p.id)) return fail("a .ncz not named after its content: " + e.name);
            const auto nca = ncz_nca_size(src, p.offset, p.size);
            if (!nca) return fail(nca.error());
            p.out_size = *nca;
            file.changed = true;
            file.add(std::move(p));
            contents++;
            // ".ncz" to ".nca": the same length, so the string table stays as it is.
            const size_t name_at = names + le32(field + 16);
            header[name_at + e.name.size() - 1] = 'a';
        } else {
            file.add(copy_piece(at + e.offset, e.size));
        }
        put64(field + 8, file.size);
        if (file.changed) {
            out.changed = true;
            if (hfs && e.hashed_size) {
                const auto head = head_of(src, file.pieces, e.hashed_size);
                if (!head) return fail(head.error());
                Sha256 sha;
                sha.update(*head);
                const auto digest = sha.digest();
                std::memcpy(field + 32, digest.data(), digest.size());
            }
        }
        out.changed = out.changed || file.changed;
        for (UnpackPiece& p : file.pieces) out.add(std::move(p));
        // Offsets count from the header's end.
        put64(field, start);
    }
    out.add(copy_piece(at + src_end, length - src_end));   // what follows the last file

    UnpackPiece head;
    head.out_size = header.size();
    head.bytes = std::move(header);
    out.size += head.out_size;
    out.pieces.insert(out.pieces.begin(), std::move(head));
    return out;
}
}   // namespace

std::string unpacked_format(const std::string& format)
{
    return format == "nsz" ? "nsp" : format == "xcz" ? "xci" : "";
}

Parsed<UnpackPlan> unpack_plan(Source& src)
{
    const uint64_t size = src.size();
    uint8_t        card[XCI_HEADER];
    uint8_t        magic[4] = {};
    if (size < XCI_HEADER) return fail("not an NSZ or an XCZ");
    if (const Done r = src.read(0, card, sizeof card); !r) return fail(r.error());
    std::memcpy(magic, card, 4);
    uint32_t contents = 0;
    Made     made;
    uint64_t prefix = 0;
    if (std::memcmp(magic, "PFS0", 4) == 0) {
        auto r = rebuild(src, 0, size, false, contents);
        if (!r) return fail(r.error());
        made = std::move(*r);
    } else {
        const auto root = xci_root(card, size);
        if (!root) return fail(root.error());
        prefix = root->offset;
        auto r = rebuild(src, root->offset, size - root->offset, true, contents);
        if (!r) return fail(r.error());
        made = std::move(*r);
    }
    UnpackPlan plan;
    if (prefix) {
        plan.pieces.push_back(copy_piece(0, prefix));   // the card header and what it holds, untouched
        plan.size += prefix;
    }
    for (UnpackPiece& p : made.pieces) plan.pieces.push_back(std::move(p));
    plan.size += made.size;
    plan.contents = contents;
    klog::info("unpack", "{} bytes to {}, {} content(s) to decompress", size, plan.size, plan.contents);
    return plan;
}

Done unpack_write(const UnpackPlan& plan, Source& src, const std::function<bool(const uint8_t*, size_t)>& sink,
                  const std::function<void(uint64_t)>& progress)
{
    uint64_t   given = 0;
    const auto give = [&](const uint8_t* data, size_t n) {
        if (!sink(data, n)) return false;
        given += n;
        if (progress) progress(given);
        return true;
    };
    for (const UnpackPiece& p : plan.pieces) {
        if (!p.bytes.empty()) {
            if (!give(p.bytes.data(), p.bytes.size())) return fail("stopped");
        } else if (!p.ncz) {
            const Done r = src.stream(p.offset, p.size, give);
            if (!r) return fail(r.error());
        } else {
            bool          refused = false;
            ContentStream stream(p.id, [&](uint64_t, const uint8_t* data, size_t n) {
                refused = !give(data, n);
                return !refused;
            });
            const Done r = src.stream(p.offset, p.size, [&](const uint8_t* data, size_t n) { return stream.feed({ data, n }); });
            if (refused) return fail("stopped");
            if (!stream.error().empty()) return fail(stream.error());
            if (!r) return fail(r.error());
            if (!stream.finish()) return fail(stream.error());
            if (stream.written() != p.out_size) return fail("a content came out at another size");
        }
    }
    if (given != plan.size) return fail("the result came out at another size");
    return {};
}

}   // namespace install
