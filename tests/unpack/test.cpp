// source/install/unpack.cpp: an NSZ made into its NSP and an XCZ into its
// XCI with no key, byte for byte what the uncompressed package was (a game
// card NCA included), a content that does not match its name, and what is
// not an NSZ or an XCZ.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>

#include "../install/packages.hpp"
#include "install/unpack.hpp"

using namespace install;
using namespace test_install;

namespace
{
std::string name_of(const Bytes& nca)
{
    Sha256 sha;
    sha.update(nca);
    const auto d = sha.digest();
    ContentId  id{};
    std::copy(d.begin(), d.begin() + 16, id.begin());
    return content_id_hex(id);
}

// A package's files, the program compressed or not, each NCA named after its hash.
std::vector<File> files(bool compressed, uint8_t distribution = 0)
{
    const Bytes program = content_nca(0, 0x15300, "program", distribution);
    const Bytes control = content_nca(2, 0x900, "control", distribution);
    return { { name_of(control) + ".nca", control },
             { name_of(program) + (compressed ? ".ncz" : ".nca"), compressed ? ncz_of(program) : program },
             { "01000000000100000000000000000003.tik", stream(0x2c0, "ticket") } };
}

Bytes card(const std::vector<File>& f)
{
    const Bytes secure = archive(PfsKind::Hfs0, f, 0x200);
    const Bytes root = archive(PfsKind::Hfs0, { { "update", archive(PfsKind::Hfs0, {}) }, { "secure", secure } }, 0x200);
    Bytes       img(0xf000);
    img[7] = 0x42;   // the signature, as it was
    put_le32(img.data() + 0x100, 0x44414548);
    put_le64(img.data() + 0x130, img.size());
    put_le64(img.data() + 0x138, pfs_header_size(root)->size);
    img.insert(img.end(), root.begin(), root.end());
    return img;
}

Parsed<Bytes> unpack(const Bytes& in, uint64_t* planned = nullptr)
{
    MemorySource src(in, 1000);
    const auto   plan = unpack_plan(src);
    if (!plan) return fail(plan.error());
    if (planned) *planned = plan->size;
    Bytes      out;
    const Done done = unpack_write(*plan, src, [&](const uint8_t* d, size_t n) {
        out.insert(out.end(), d, d + n);
        return true;
    });
    if (!done) return fail(done.error());
    return out;
}
}   // namespace

int main()
{
    // An NSZ gives the NSP it was made from, of the size said beforehand.
    const Bytes nsz = archive(PfsKind::Pfs0, files(true)), nsp = archive(PfsKind::Pfs0, files(false));
    uint64_t    planned = 0;
    const auto  made = unpack(nsz, &planned);
    CHECK(made);
    CHECK(planned == nsp.size());
    CHECK(made && *made == nsp);

    // An XCZ gives its XCI: same partitions, the card header untouched; a game card NCA stays one; hashes made again.
    {
        const Bytes xcz = card(files(true, 1)), xci = card(files(false, 1));
        const auto  back = unpack(xcz, &planned);
        CHECK(back);
        CHECK(planned == xci.size());
        CHECK(back && back->size() == xci.size());
        CHECK(back && std::equal(xci.begin(), xci.begin() + 0xf000, back->begin()));
        CHECK(back && *back == xci);
    }

    // Nothing to decompress: the same bytes.
    const auto same = unpack(nsp);
    CHECK(same && *same == nsp);

    // A content that is not what its name says.
    auto bad = files(true);
    bad[1].name = std::string(32, '0') + ".ncz";
    const auto refused = unpack(archive(PfsKind::Pfs0, bad));
    CHECK(!refused);
    CHECK(!refused && refused.error().find("fingerprint") != std::string::npos);

    // A .ncz not named after a content, one that is no NCZ, a cut file, and noise.
    auto named = files(true);
    named[1].name = "program.ncz";
    CHECK(!unpack(archive(PfsKind::Pfs0, named)));
    auto plain = files(true);
    plain[1].data = content_nca(0, 0x15300, "program");
    CHECK(!unpack(archive(PfsKind::Pfs0, plain)));
    Bytes cut = nsz;
    cut.resize(cut.size() - 2000);
    CHECK(!unpack(cut));
    CHECK(!unpack(stream(0x4000, "noise")));
    CHECK(!unpack(Bytes(10)));

    return CHECK_DONE("unpack: NSZ to NSP, XCZ to XCI byte for byte, no key, refusals passed");
}
