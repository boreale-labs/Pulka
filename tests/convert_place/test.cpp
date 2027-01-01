// source/lantern_app/convert_place.cpp: a downloaded NSZ kept as `.part`
// files made into its NSP on the card (one file, numbered parts, a folder),
// kept when the conversion stops, fails or lacks room, an NSP already there
// taken or refused, and what a cut left cleared.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>

#include "../install/packages.hpp"
#include "check.h"
#include "fs.hpp"
#include "lantern_app/convert_place.hpp"
#include "temp_dir.hpp"

using namespace lantern_app;
using namespace install;
using namespace test_install;
namespace stdfs = std::filesystem;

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

Bytes package(bool compressed)
{
    const Bytes program = content_nca(0, 0x25300, "program");
    return archive(PfsKind::Pfs0, { { name_of(program) + (compressed ? ".ncz" : ".nca"), compressed ? ncz_of(program) : program },
                                    { "01000000000100000000000000000003.tik", stream(0x2c0, "ticket") } });
}

void put(const std::string& path, const Bytes& data)
{
    stdfs::create_directories(stdfs::path(path).parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    out.close();
    REQUIRE(out);
}

Bytes get(const std::string& path)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return {};
    Bytes  out;
    uint8_t buf[4096];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) out.insert(out.end(), buf, buf + n);
    std::fclose(f);
    return out;
}

const Placement WHAT{ .title = "Frost", .app_id = "0100000000010000", .version_code = 0, .format = "nsp" };
const std::string BASE = "/games/Frost [0100000000010000][v0]";

// The downloaded NSZ, as place_nup leaves it (`staged`).
std::vector<PlaceFile> downloaded(const std::string& root, const Bytes& nsz)
{
    const std::vector<PlaceFile> staged = { { BASE + ".nsz", nsz.size(), false } };
    put(root + part_path(staged[0]), nsz);
    return staged;
}
}   // namespace

int main()
{
    set_deposit(LAUNCHER_DEPOSIT);
    const Bytes nsz = package(true), nsp = package(false);

    // Converted: the NSP, no .part of it left; the download is the caller's to delete.
    {
        TempDir     dir("convert");
        const auto  staged = downloaded(dir.path(), nsz);
        uint64_t    seen = 0, total = 0;
        const auto  got = convert_placed(staged, WHAT, dir.path(), {}, nullptr, [&](uint64_t d, uint64_t t) { seen = d; total = t; });
        CHECK(got.ok);
        CHECK(got.files.size() == 1 && got.files[0].path == BASE + ".nsp" && got.files[0].size == nsp.size());
        CHECK(get(dir.path() + BASE + ".nsp") == nsp);
        CHECK(!stdfs::exists(dir.path() + BASE + ".nsp.part"));
        CHECK(stdfs::exists(dir.path() + part_path(staged[0])));
        CHECK(seen == nsp.size() && total == nsp.size());

        // Again, as after a cut before the book: the very same result is taken.
        const auto again = convert_placed(staged, WHAT, dir.path(), {}, nullptr, {});
        CHECK(again.ok);
        // Another file of that name, not ours: left alone.
        put(dir.path() + BASE + ".nsp", stream(0x100, "someone's"));
        const auto refused = convert_placed(staged, WHAT, dir.path(), {}, nullptr, {});
        CHECK(!refused.ok);
        CHECK(get(dir.path() + BASE + ".nsp") == stream(0x100, "someone's"));
    }

    // A stop keeps the download and no part of the result; so does a lack of room.
    {
        TempDir          dir("convert_stop");
        const auto       staged = downloaded(dir.path(), nsz);
        std::atomic<bool> stop{ true };
        const auto       stopped = convert_placed(staged, WHAT, dir.path(), {}, &stop, {});
        CHECK(!stopped.ok && stopped.stopped);
        const auto full = convert_placed(staged, WHAT, dir.path(), {}, nullptr, {}, []() { return uint64_t(1000); });
        CHECK(!full.ok && full.why.find("no room") != std::string::npos);
        CHECK(!stdfs::exists(dir.path() + BASE + ".nsp"));
        CHECK(!stdfs::exists(dir.path() + BASE + ".nsp.part"));
        CHECK(get(dir.path() + part_path(staged[0])) == nsz);

        // A download that is not what it says.
        Bytes bad = nsz;
        bad[bad.size() - 0x2c0 - 20] ^= 1;
        put(dir.path() + part_path(staged[0]), bad);
        const auto wrong = convert_placed(staged, WHAT, dir.path(), {}, nullptr, {});
        CHECK(!wrong.ok && wrong.why.find("cannot be converted") != std::string::npos);
        CHECK(!stdfs::exists(dir.path() + BASE + ".nsp"));
        CHECK(!stdfs::exists(dir.path() + BASE + ".nsp.part"));
    }

    // A download in two numbered parts is read as one file; what a cut left of the result is cleared.
    {
        TempDir      dir("convert_parts");
        const size_t half = nsz.size() / 2;
        const std::vector<PlaceFile> staged = { { BASE + ".nsz.001", half, false }, { BASE + ".nsz.002", nsz.size() - half, false } };
        put(dir.path() + part_path(staged[0]), Bytes(nsz.begin(), nsz.begin() + (long)half));
        put(dir.path() + part_path(staged[1]), Bytes(nsz.begin() + (long)half, nsz.end()));
        put(dir.path() + BASE + ".nsp.part", stream(0x10, "cut"));
        put(dir.path() + BASE + ".nsp.001.part", stream(0x10, "cut"));
        put(dir.path() + BASE + ".nsp.part_other", stream(0x10, "not ours"));
        const auto got = convert_placed(staged, WHAT, dir.path(), {}, nullptr, {});
        CHECK(got.ok);
        CHECK(get(dir.path() + BASE + ".nsp") == nsp);
        CHECK(!stdfs::exists(dir.path() + BASE + ".nsp.001.part"));
        CHECK(stdfs::exists(dir.path() + BASE + ".nsp.part_other"));
        stdfs::create_directories(dir.path() + BASE + ".nsp.part");
        put(dir.path() + BASE + ".nsp.part/00", stream(0x10, "cut"));
        drop_converted(WHAT, dir.path());
        CHECK(!stdfs::exists(dir.path() + BASE + ".nsp.part"));
        CHECK(stdfs::exists(dir.path() + BASE + ".nsp"));
    }

    return CHECK_DONE("convert_place: NSZ to NSP on the card, kept on a stop, room, existing files, cuts passed");
}
