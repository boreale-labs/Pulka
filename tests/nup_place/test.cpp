// source/lantern_app/nup_place.cpp over a scripted network: a package placed
// through `.part` files and renamed after its SHA-256 matched (one file and
// parts), resumed from what a cut left, a wrong checksum that leaves nothing,
// a stop that keeps the parts; placed.json (schema, a newer one, unknown keys),
// an older version replaced only after the new one is in, a removal that
// stays under /Games/.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "check.h"
#include "fs.hpp"
#include "lantern_app/nup_place.hpp"
#include "temp_dir.hpp"

using namespace lantern_app;

namespace
{
std::vector<PlaceFile> nup_plan(const std::string& title, const std::string& id, int64_t version, uint64_t size, bool split)
{
    return place_files({ .title = title, .app_id = id, .version_code = version, .size = size, .split = split });
}
constexpr uint64_t SIZE = 900'000;
constexpr const char* URL = "https://shelf.example.org/files/frost.nup";

std::string pseudo(uint64_t n, uint32_t salt)
{
    std::string s(n, '\0');
    uint32_t x = salt * 2654435761u + 1;
    for (auto& c : s) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        c = (char)(x >> 11);
    }
    return s;
}

std::span<const std::byte> bytes_of(const std::string& s)
{
    return {reinterpret_cast<const std::byte*>(s.data()), s.size()};
}

std::string hex_of(const std::string& s)
{
    lantern::Sha256 sha;
    sha.update(bytes_of(s));
    return std::string(lantern::to_hex(sha.finish()).data(), 64);
}

struct Server final : lantern::Transport
{
    std::string              body;
    std::vector<std::string> ranges;
    std::atomic<bool>*       stop_after_first = nullptr;   // set the stop flag once a body went out

    lantern::Result<void> send(const lantern::Request& r, lantern::ResponseHandler& h) override
    {
        std::string range;
        for (const auto& hd : r.headers)
            if (hd.name == "Range") range = std::string(hd.value);
        ranges.push_back(range);
        uint64_t first = 0, last = body.size() - 1;
        if (range.starts_with("bytes=")) {
            char* dash = nullptr;
            first = std::strtoull(range.c_str() + 6, &dash, 10);
            if (dash[1] != '\0') last = std::strtoull(dash + 1, nullptr, 10);   // "bytes=450000-" runs to the end
            if (!h.on_status(206) ||
                !h.on_header("Content-Range", "bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(body.size())))
                return {};
        } else if (!h.on_status(200)) {
            return {};
        }
        // In two pieces, so that a stop can fall between them.
        const size_t total = (size_t)(last - first + 1), half = total / 2;
        (void)h.on_body(bytes_of(body).subspan((size_t)first, half));
        if (stop_after_first) stop_after_first->store(true);
        (void)h.on_body(bytes_of(body).subspan((size_t)first + half, total - half));
        return {};
    }
};

struct Random final : lantern::RandomSource
{
    lantern::Result<void> fill(std::span<std::uint8_t> out) override
    {
        for (size_t i = 0; i < out.size(); i++) out[i] = (uint8_t)(i * 31 + 7);
        return {};
    }
};

struct Clock final : lantern::Clock
{
    std::int64_t unix_seconds() override { return 1'800'000'000; }
};

struct World
{
    TempDir              tmp{"nup_place"};
    Server               server;
    Random               random;
    Clock                clock;
    lantern::ServerTrust trust;
    std::unique_ptr<lantern::Client> client;
    PackageRequest       request;
    std::string          file;

    explicit World(const std::string& body)
    {
        file = body;
        server.body = body;
        lantern::ClientConfig config;
        config.origin = "https://shelf.example.org";
        config.user_agent = "Pulka/test";
        config.platform = "switch";
        config.random = &random;
        config.clock = &clock;
        config.trust = &trust;
        auto made = lantern::Client::create(server, config);
        client = std::make_unique<lantern::Client>(std::move(*made));
        request = {URL, body.size(), hex_of(body), {}};
    }
    std::string abs(const std::string& path) const { return tmp.path() + path; }
    std::string read(const std::string& path) const { return fs::content_of(abs(path)); }
    PlaceResult run(const std::vector<PlaceFile>& plan, const std::atomic<bool>* stop = nullptr)
    {
        return place_nup(*client, request, plan, tmp.path(), stop, nullptr);
    }
};

const std::vector<PlaceFile> ONE = { { "/Games/Frostline Tales [0100ABCD00010000][v0].nup", SIZE } };
const std::vector<PlaceFile> THREE = { { "/Games/Frostline Tales [0100ABCD00010000][v0].nup.001", 400'000 },
                                       { "/Games/Frostline Tales [0100ABCD00010000][v0].nup.002", 400'000 },
                                       { "/Games/Frostline Tales [0100ABCD00010000][v0].nup.003", 100'000 } };

void test_one_file()
{
    World w(pseudo(SIZE, 1));
    const PlaceResult r = w.run(ONE);
    CHECK(r.ok);
    CHECK(w.read(ONE[0].path) == w.file);
    CHECK(!fs::exists(w.abs(ONE[0].path + ".part")));   // renamed, nothing left that is not a package
}

void test_parts()
{
    World w(pseudo(SIZE, 2));
    const PlaceResult r = w.run(THREE);
    CHECK(r.ok);
    CHECK(r.files.size() == 3);
    CHECK(w.read(THREE[0].path) == w.file.substr(0, 400'000));
    CHECK(w.read(THREE[1].path) == w.file.substr(400'000, 400'000));
    CHECK(w.read(THREE[2].path) == w.file.substr(800'000));
    for (const auto& p : THREE) CHECK(!fs::exists(w.abs(p.path + ".part")));
}

void test_wrong_checksum_leaves_nothing()
{
    World w(pseudo(SIZE, 3));
    w.request.sha256 = std::string(64, '0');
    const PlaceResult r = w.run(THREE);
    CHECK(!r.ok);
    for (const auto& p : THREE) {
        CHECK(!fs::exists(w.abs(p.path)));
        CHECK(!fs::exists(w.abs(p.path + ".part")));
    }
}

void test_resume()
{
    World w(pseudo(SIZE, 4));
    // A cut left the first part whole and 50 000 bytes of the second.
    fs::write(w.abs(THREE[0].path + ".part"), w.file.substr(0, 400'000));
    fs::write(w.abs(THREE[1].path + ".part"), w.file.substr(400'000, 50'000));
    const PlaceResult r = w.run(THREE);
    CHECK(r.ok);
    CHECK(w.server.ranges.size() == 1 && w.server.ranges[0].starts_with("bytes=450000-"));
    CHECK(w.read(THREE[1].path) == w.file.substr(400'000, 400'000));
    CHECK(w.read(THREE[2].path) == w.file.substr(800'000));
}

void test_resume_of_another_file_fails_clean()
{
    World w(pseudo(SIZE, 5));
    fs::write(w.abs(ONE[0].path + ".part"), pseudo(100'000, 99));   // not this package's start
    const PlaceResult r = w.run(ONE);
    CHECK(!r.ok);   // the SHA-256 of the whole does not match
    CHECK(!fs::exists(w.abs(ONE[0].path)));
    CHECK(!fs::exists(w.abs(ONE[0].path + ".part")));   // so the next try starts over
}

void test_stop_keeps_parts()
{
    World w(pseudo(SIZE, 6));
    std::atomic<bool> stop{ false };
    w.server.stop_after_first = &stop;
    const PlaceResult r = w.run(THREE, &stop);
    CHECK(!r.ok && r.stopped);
    CHECK(fs::exists(w.abs(THREE[0].path + ".part")));   // what was written stays, for the next try
    CHECK(!fs::exists(w.abs(THREE[0].path)));
}

void test_plan_that_does_not_fit_is_refused()
{
    World w(pseudo(SIZE, 7));
    const PlaceResult r = w.run({ { "/Games/x.nup", SIZE - 1 } });
    CHECK(!r.ok && !r.why.empty());
    const PlaceResult out = w.run({ { "/atmosphere/contents/x", SIZE } });
    CHECK(!out.ok);   // never outside /Games/
    CHECK(!fs::exists(w.abs("/atmosphere/contents/x")));
}

void test_resumable_drops_a_set_that_does_not_fit()
{
    TempDir tmp("nup_resume");
    fs::write(tmp.path() + THREE[1].path + ".part", std::string(1000, 'a'));   // a second part with no first
    CHECK(resumable(THREE, tmp.path()) == 0);
    CHECK(!fs::exists(tmp.path() + THREE[1].path + ".part"));
    fs::write(tmp.path() + THREE[0].path + ".part", std::string(400'000, 'a'));
    fs::write(tmp.path() + THREE[1].path + ".part", std::string(10, 'b'));
    CHECK(resumable(THREE, tmp.path()) == 400'010);
    fs::write(tmp.path() + THREE[0].path + ".part", std::string(400'001, 'a'));   // larger than planned
    CHECK(resumable(THREE, tmp.path()) == 0);
}

void test_plan_names()
{
    const auto one = nup_plan("Frostline: Tales?", "0100ABCD00010000", 65536, 6'442'450'944ull, false);
    CHECK(one.size() == 1 && one[0].path == "/Games/Frostline Tales [0100ABCD00010000][v65536].nup");
    const auto two = nup_plan("Frostline Tales", "0100ABCD00010000", 0, 4'294'967'296ull, true);   // one byte over 4 GiB - 1
    CHECK(two.size() == 2 && two[0].size == 4'294'967'295ull && two[1].size == 1);
    CHECK(two[0].path.ends_with(".nup.001") && two[1].path.ends_with(".nup.002"));
    const auto under = nup_plan("Frostline Tales", "0100ABCD00010000", 0, 4'294'967'295ull, true);
    CHECK(under.size() == 1 && under[0].path.ends_with("[v0].nup"));
}

// The package over several connections: its bytes in order, up to `until`,
// where it fails or `stop` is set.
struct Ranges final : install::Source
{
    const std::string& body;
    uint64_t           until;
    std::atomic<bool>* stop;
    uint64_t           from = 0;

    explicit Ranges(const std::string& b, uint64_t u = UINT64_MAX, std::atomic<bool>* s = nullptr) : body(b), until(u), stop(s) {}
    uint64_t      size() const override { return body.size(); }
    install::Done read(uint64_t, uint8_t*, size_t) override { return install::fail("not asked"); }
    install::Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        from = offset;
        for (uint64_t at = offset; at < offset + length;) {
            if (at >= until) {
                if (stop) *stop = true;
                return install::fail(stop ? "cancelled" : "HTTP 503");
            }
            const uint64_t n = std::min<uint64_t>({ offset + length - at, 60'000, until - at });
            if (!sink(reinterpret_cast<const uint8_t*>(body.data()) + at, (size_t)n)) return install::fail("stopped");
            at += n;
        }
        return {};
    }
};

void test_several_connections()
{
    {
        World  w(pseudo(SIZE, 8));
        Ranges ranges(w.file);
        fs::write(w.abs(THREE[0].path + ".part"), w.file.substr(0, 150'000));   // taken up there too
        CHECK(place_nup(*w.client, w.request, THREE, w.tmp.path(), nullptr, nullptr, &ranges).ok);
        CHECK(ranges.from == 150'000);
        CHECK(w.server.ranges.empty());   // nothing left to ask for
        CHECK(w.read(THREE[0].path) + w.read(THREE[1].path) + w.read(THREE[2].path) == w.file);
    }
    {   // What they do not bring comes in one request.
        World  w(pseudo(SIZE, 9));
        Ranges ranges(w.file, 500'000);
        CHECK(place_nup(*w.client, w.request, ONE, w.tmp.path(), nullptr, nullptr, &ranges).ok);
        CHECK(w.server.ranges.size() == 1 && w.server.ranges[0].starts_with("bytes=500000-"));
        CHECK(w.read(ONE[0].path) == w.file);
    }
    {   // Bytes that are not the package's: nothing of it is left.
        World             w(pseudo(SIZE, 10));
        const std::string other = pseudo(SIZE, 11);
        Ranges            ranges(other);
        CHECK(!place_nup(*w.client, w.request, ONE, w.tmp.path(), nullptr, nullptr, &ranges).ok);
        CHECK(!fs::exists(w.abs(ONE[0].path)) && !fs::exists(w.abs(ONE[0].path + ".part")));
    }
    {   // A stop: the parts are kept, nothing more is asked.
        World             w(pseudo(SIZE, 12));
        std::atomic<bool> stop{ false };
        Ranges            ranges(w.file, 500'000, &stop);
        const PlaceResult r = place_nup(*w.client, w.request, THREE, w.tmp.path(), &stop, nullptr, &ranges);
        CHECK(!r.ok && r.stopped);
        CHECK(w.server.ranges.empty());
        CHECK(resumable(THREE, w.tmp.path()) == 500'000);
    }
}

PlacedRecord record(int64_t version, std::vector<std::string> files)
{
    PlacedRecord r;
    r.app_id = "0100ABCD00010000";
    r.version_code = version;
    r.name = "Frostline Tales";
    r.server_uid = "srv";
    r.size = 5;
    r.files = std::move(files);
    return r;
}

void test_book_round_trip_and_newer()
{
    TempDir tmp("nup_book");
    const std::string path = tmp.path() + "/placed.json";
    PlacedBook b;
    CHECK(b.load(path) && b.all().empty());   // none yet
    b.put(record(3, { "/Games/a.nup" }));
    CHECK(b.save(path));
    PlacedBook c;
    CHECK(c.load(path));
    CHECK(c.find("0100ABCD00010000") && c.find("0100ABCD00010000")->version_code == 3);
    CHECK(c.versions().at("0100ABCD00010000") == 3);

    // A newer schema is read as empty and never written over.
    fs::write(path, "{\"schema\": 2, \"placed\": [{\"app_id\": \"0100ABCD00010000\"}]}");
    PlacedBook n;
    CHECK(n.load(path) && n.newer && n.all().empty());
    CHECK(!n.save(path));
    CHECK(fs::read(path).find("\"schema\": 2") != std::string::npos);
    CHECK(!commit_placed(path, tmp.path(), record(4, { "/Games/b.nup" })).empty());
    CHECK(fs::read(path).find("\"schema\": 2") != std::string::npos);
}

void test_book_keeps_unknown_keys()
{
    TempDir tmp("nup_keys");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(path, "{\"schema\": 1, \"future\": {\"a\": 1}, \"placed\": [{\"app_id\": \"0100ABCD00010000\", \"version_code\": 1, "
                    "\"files\": [\"/Games/a.nup\"], \"note\": \"kept\"}]}");
    PlacedBook b;
    CHECK(b.load(path));
    CHECK(b.save(path));
    const std::string text = fs::read(path);
    CHECK(text.find("\"future\"") != std::string::npos);
    CHECK(text.find("\"note\"") != std::string::npos);
}

void test_commit_replaces_older_version_only_after()
{
    TempDir tmp("nup_commit");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.001", "old1");
    fs::write(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.002", "old2");
    fs::write(tmp.path() + "/Games/Other [0100ABCD00020000][v0].nup", "other");   // another game: untouched
    CHECK(commit_placed(path, tmp.path(), record(0, { "/Games/Old [0100ABCD00010000][v0].nup.001", "/Games/Old [0100ABCD00010000][v0].nup.002" })).empty());
    fs::write(tmp.path() + "/Games/Old [0100ABCD00010000][v1].nup", "new");
    CHECK(commit_placed(path, tmp.path(), record(1, { "/Games/Old [0100ABCD00010000][v1].nup" })).empty());
    CHECK(!fs::exists(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.001"));
    CHECK(!fs::exists(tmp.path() + "/Games/Old [0100ABCD00010000][v0].nup.002"));
    CHECK(fs::exists(tmp.path() + "/Games/Old [0100ABCD00010000][v1].nup"));
    CHECK(fs::exists(tmp.path() + "/Games/Other [0100ABCD00020000][v0].nup"));
    PlacedBook b;
    CHECK(b.load(path));
    CHECK(b.find("0100ABCD00010000")->version_code == 1 && b.find("0100ABCD00010000")->files.size() == 1);
}

void test_remove_stays_under_games()
{
    TempDir tmp("nup_remove");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(tmp.path() + "/Games/a.nup", "a");
    fs::write(tmp.path() + "/atmosphere/precious", "keep me");
    fs::write(path, "{\"schema\": 1, \"placed\": [{\"app_id\": \"0100ABCD00010000\", \"version_code\": 1, "
                    "\"files\": [\"/Games/a.nup\", \"/atmosphere/precious\", \"/Games/../atmosphere/precious\"]}]}");
    std::string why;
    const auto  left = remove_placed(path, tmp.path(), "0100ABCD00010000", &why);
    CHECK(left.empty() && why.empty());
    CHECK(!fs::exists(tmp.path() + "/Games/a.nup"));
    CHECK(fs::exists(tmp.path() + "/atmosphere/precious"));   // a path outside /Games/ is never touched
    PlacedBook b;
    CHECK(b.load(path) && b.all().empty());
}

// A version placed again under the same name spelled otherwise: the card has one file, which stays.
void test_commit_keeps_the_file_across_case()
{
    TempDir tmp("nup_case");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(tmp.path() + "/Games/Case [0100ABCD00010000][v0].nup", "one");
    CHECK(commit_placed(path, tmp.path(), record(0, { "/games/case [0100ABCD00010000][v0].nup" })).empty());
    CHECK(commit_placed(path, tmp.path(), record(0, { "/Games/Case [0100ABCD00010000][v0].nup" })).empty());
    CHECK(fs::exists(tmp.path() + "/Games/Case [0100ABCD00010000][v0].nup"));
}

// Placed under a folder chosen before: not touched, but said and still listed.
void test_remove_says_what_is_in_an_earlier_folder()
{
    TempDir tmp("nup_moved");
    const std::string path = tmp.path() + "/placed.json";
    fs::write(tmp.path() + "/mine/a.nup", "a");
    fs::write(path, "{\"schema\": 1, \"placed\": [{\"app_id\": \"0100ABCD00010000\", \"version_code\": 1, "
                    "\"files\": [\"/mine/a.nup\"]}]}");
    set_deposit(DEFAULT_DEPOSIT);
    std::string why;
    CHECK(remove_placed(path, tmp.path(), "0100ABCD00010000", &why).size() == 1);
    CHECK(fs::exists(tmp.path() + "/mine/a.nup"));
    PlacedBook b;
    CHECK(b.load(path) && b.all().size() == 1);
}

// The deposit folder: a launcher's own, refused when it is not a folder to write to, and the plan follows it.
void test_deposit_folder()
{
    using namespace lantern_app;
    CHECK(normalize_deposit("/Games/") == "/Games/");
    CHECK(normalize_deposit("/nx2-flow/games") == "/nx2-flow/games/");   // the slash at the end is added
    CHECK(normalize_deposit("").empty() && normalize_deposit("/").empty() && normalize_deposit("Games/").empty());
    CHECK(normalize_deposit("/a/../b/").empty() && normalize_deposit("/a//b/").empty() && normalize_deposit("/./a/").empty());
    CHECK(normalize_deposit("/a\\b/").empty() && normalize_deposit("/sd:/a/").empty() && normalize_deposit("/a\nb/").empty());
    CHECK(normalize_deposit("/" + std::string(201, 'x')).empty());

    CHECK(deposit() == DEFAULT_DEPOSIT);
    const auto plain = nup_plan("Some Game", "0100000000001000", 0, 1000, false);
    CHECK(plain.size() == 1 && plain[0].path.starts_with("/Games/"));
    set_deposit("/nx2-flow/games/");
    CHECK(deposit() == "/nx2-flow/games/");
    const auto moved = nup_plan("Some Game", "0100000000001000", 0, 1000, false);
    CHECK(moved.size() == 1 && moved[0].path == "/nx2-flow/games/" + plain[0].path.substr(std::string("/Games/").size()));
    set_deposit("/../etc/");   // refused: the last folder stays
    CHECK(deposit() == "/nx2-flow/games/");
    set_deposit(DEFAULT_DEPOSIT);
    CHECK(deposit() == DEFAULT_DEPOSIT);

    // Nothing chosen: the platform's own folder (a platform that cannot install uses /games/); a choice wins, a bad one falls back.
    CHECK(resolve_deposit("", true) == "/Games/" && resolve_deposit("", false) == "/games/");
    CHECK(resolve_deposit("/nx2-flow/games", false) == "/nx2-flow/games/" && resolve_deposit("/Games/", false) == "/Games/");
    CHECK(resolve_deposit("/a/../b/", true) == "/Games/" && resolve_deposit("games", false) == "/games/");
    CHECK(deposit_choices(false) == std::vector<std::string>({ "/games/", "/nx2-flow/games/" }));
    CHECK(deposit_choices(true) == std::vector<std::string>({ "/Games/", "/nx2-flow/games/" }));
    set_deposit(resolve_deposit("", false));
    const auto launcher = nup_plan("Some Game", "0100000000001000", 0, 1000, false);
    CHECK(launcher.size() == 1 && launcher[0].path == "/games/" + plain[0].path.substr(std::string("/Games/").size()));
    set_deposit(DEFAULT_DEPOSIT);
}

// A file of the same name that Pulka did not put there is never written over;
// the very same package is kept as it is (a cut between renames ends here too).
void test_never_over_another_file()
{
    {
        World w(pseudo(SIZE, 20));
        fs::write(w.abs(ONE[0].path), "the user's own");
        const PlaceResult r = w.run(ONE);
        CHECK(!r.ok && r.why.find("did not put it there") != std::string::npos);
        CHECK(w.read(ONE[0].path) == "the user's own");
        CHECK(w.server.ranges.empty() && !fs::exists(w.abs(ONE[0].path + ".part")));
    }
    {   // What placed.json lists is replaced.
        World w(pseudo(SIZE, 21));
        fs::write(w.abs(ONE[0].path), "an earlier copy");
        std::string listed = ONE[0].path;
        for (char& c : listed) c = (char)std::tolower((unsigned char)c);
        CHECK(place_nup(*w.client, w.request, ONE, w.tmp.path(), nullptr, nullptr, nullptr, nullptr, { listed }).ok);
        CHECK(w.read(ONE[0].path) == w.file);
    }
    {   // One part renamed, the others not: finished without a download.
        World w(pseudo(SIZE, 22));
        fs::write(w.abs(THREE[0].path), w.file.substr(0, 400'000));
        fs::write(w.abs(THREE[1].path + ".part"), w.file.substr(400'000, 400'000));
        fs::write(w.abs(THREE[2].path + ".part"), w.file.substr(800'000));
        CHECK(w.run(THREE).ok);
        CHECK(w.server.ranges.empty());
        CHECK(w.read(THREE[0].path) + w.read(THREE[1].path) + w.read(THREE[2].path) == w.file);
    }
}

// What the card holds is read back before it takes its name.
void test_read_back()
{
    World       w(pseudo(SIZE, 23));
    const auto  spoil = [&](uint64_t done) {
        if (done == SIZE) fs::write(w.abs(ONE[0].path + ".part"), std::string(SIZE, 'x'));
    };
    const PlaceResult r = place_nup(*w.client, w.request, ONE, w.tmp.path(), nullptr, spoil);
    CHECK(!r.ok && r.why.find("read back") != std::string::npos);
    CHECK(!fs::exists(w.abs(ONE[0].path)) && !fs::exists(w.abs(ONE[0].path + ".part")));
}

// A Switch package for a launcher, its parts as a folder: written under
// `<name>.part/`, renamed once checked, removed with its folder.
void test_folder_parts()
{
    set_deposit(LAUNCHER_DEPOSIT);
    const auto big = place_files({ .title = "Frostline Tales", .app_id = "0100ABCD00010800", .version_code = 65536,
                                   .format = "nsp", .size = 6'442'450'944ull, .split = true, .folder_parts = true });
    CHECK(big.size() == 2 && big[0].path == "/games/Frostline Tales [0100ABCD00010800][v65536].nsp/00" && big[1].path.ends_with(".nsp/01"));
    CHECK(part_path(big[0]) == "/games/Frostline Tales [0100ABCD00010800][v65536].nsp.part/00");
    const auto numbered = place_files({ .title = "Frostline Tales", .app_id = "0100ABCD00010000", .format = "xci",
                                        .size = 6'442'450'944ull, .split = true });
    CHECK(numbered.size() == 2 && numbered[0].path == "/games/Frostline Tales [0100ABCD00010000][v0].xci.001");

    const std::vector<PlaceFile> plan = { { "/games/Frostline [0100ABCD00010000][v0].nsp/00", 500'000, true },
                                          { "/games/Frostline [0100ABCD00010000][v0].nsp/01", 400'000, true } };
    World w(pseudo(SIZE, 24));
    fs::write(w.abs(part_path(plan[0])), w.file.substr(0, 100'000));   // taken up
    CHECK(w.run(plan).ok);
    CHECK(w.read(plan[0].path) + w.read(plan[1].path) == w.file);
    CHECK(!fs::exists(w.abs("/games/Frostline [0100ABCD00010000][v0].nsp.part")));

    // The user's own file in that folder: the folder is not ours any more.
    World other(pseudo(SIZE, 25));
    fs::write(other.abs(plan[0].path), "the user's own");
    CHECK(!other.run(plan).ok);
    CHECK(other.read(plan[0].path) == "the user's own");

    const std::string book = w.tmp.path() + "/placed.json";
    CHECK(commit_placed(book, w.tmp.path(), record(0, { plan[0].path, plan[1].path })).empty());
    std::string why;
    CHECK(remove_placed(book, w.tmp.path(), "0100ABCD00010000", &why).empty() && why.empty());
    CHECK(!fs::exists(w.abs("/games/Frostline [0100ABCD00010000][v0].nsp")));
    set_deposit(DEFAULT_DEPOSIT);
}
}   // namespace

int main()
{
    test_one_file();
    test_parts();
    test_wrong_checksum_leaves_nothing();
    test_resume();
    test_resume_of_another_file_fails_clean();
    test_stop_keeps_parts();
    test_several_connections();
    test_plan_that_does_not_fit_is_refused();
    test_resumable_drops_a_set_that_does_not_fit();
    test_plan_names();
    test_book_round_trip_and_newer();
    test_book_keeps_unknown_keys();
    test_commit_replaces_older_version_only_after();
    test_remove_stays_under_games();
    test_commit_keeps_the_file_across_case();
    test_remove_says_what_is_in_an_earlier_folder();
    test_deposit_folder();
    test_never_over_another_file();
    test_read_back();
    test_folder_parts();
    return CHECK_DONE("nup place: placement through .part files, parts, resume, the book passed");
}
