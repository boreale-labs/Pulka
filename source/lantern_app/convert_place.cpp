// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "lantern_app/convert_place.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <sys/stat.h>
#include <unistd.h>

#include "install/unpack.hpp"
#include "lantern_app/file_sink.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

namespace lantern_app
{
namespace
{
constexpr uint64_t SPARE = 64ull << 20;

std::string absolute(const std::string& root, const std::string& path)
{
    std::string r = root;
    while (!r.empty() && r.back() == '/') r.pop_back();
    return r + (path.empty() || path[0] != '/' ? "/" : "") + path;
}

// The downloaded file, read from its parts.
class Parts final : public install::Source
{
  public:
    Parts(const std::vector<PlaceFile>& plan_, const std::string& root_) : plan(plan_), root(root_)
    {
        for (const PlaceFile& p : plan) total += p.size;
    }
    ~Parts() override { close(); }
    Parts(const Parts&) = delete;
    Parts& operator=(const Parts&) = delete;

    uint64_t size() const override { return total; }

    install::Done read(uint64_t offset, uint8_t* out, size_t n) override
    {
        if (offset > total || n > total - offset) return install::fail("read past the file's end");
        uint64_t start = 0;
        for (size_t i = 0; i < plan.size() && n; start += plan[i].size, i++) {
            if (offset >= start + plan[i].size) continue;
            const uint64_t in_part = offset - start;
            const size_t   take = (size_t)std::min<uint64_t>(n, plan[i].size - in_part);
            if (!open(i) || fseeko(file, (off_t)in_part, SEEK_SET) != 0 || std::fread(out, 1, take, file) != take)
                return install::fail("the downloaded file could not be read back from the SD card");
            out += take;
            offset += take;
            n -= take;
        }
        return {};
    }

    install::Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        std::vector<uint8_t> buf((size_t)std::min<uint64_t>(length, 256 * 1024));
        while (length) {
            const size_t n = (size_t)std::min<uint64_t>(length, buf.size());
            if (const install::Done r = read(offset, buf.data(), n); !r) return r;
            if (!sink(buf.data(), n)) return install::fail("stopped");
            offset += n;
            length -= n;
        }
        return {};
    }

  private:
    bool open(size_t i)
    {
        if (file && at == i) return true;
        close();
        file = std::fopen(absolute(root, part_path(plan[i])).c_str(), "rb");
        at = i;
        return file != nullptr;
    }
    void close()
    {
        if (file) std::fclose(file);
        file = nullptr;
    }

    const std::vector<PlaceFile>& plan;
    const std::string&            root;
    uint64_t                      total = 0;
    FILE*                         file = nullptr;
    size_t                        at = 0;
};

// The result written across its parts, each one's SHA-256 kept.
class Out
{
  public:
    Out(const std::vector<PlaceFile>& plan_, const std::string& root_) : plan(plan_), root(root_) {}
    ~Out()
    {
        if (file) std::fclose(file);
    }
    Out(const Out&) = delete;
    Out& operator=(const Out&) = delete;

    bool write(const uint8_t* data, size_t n)
    {
        while (n) {
            if (digests.size() >= plan.size()) return false;
            const PlaceFile& p = plan[digests.size()];
            if (!file && !(file = open_private(absolute(root, part_path(p)), false))) return false;
            const size_t take = (size_t)std::min<uint64_t>(n, p.size - pos);
            if (std::fwrite(data, 1, take, file) != take) return false;
            sha.update(std::span(data, take));
            data += take;
            n -= take;
            pos += take;
            if (pos == p.size) {
                const bool flushed = std::fclose(file) == 0;
                file = nullptr;
                if (!flushed) return false;
                digests.push_back(sha.digest());
                sha = Sha256();
                pos = 0;
            }
        }
        return true;
    }

    std::vector<std::array<uint8_t, 32>> digests;   // of the parts written whole

  private:
    const std::vector<PlaceFile>& plan;
    const std::string&            root;
    Sha256                        sha;
    FILE*                         file = nullptr;
    uint64_t                      pos = 0;
};

// Whether the file at `path` is `size` bytes of that SHA-256.
bool file_is(const std::string& path, uint64_t size, const std::array<uint8_t, 32>& digest, const std::atomic<bool>* stop,
             const std::function<void(size_t)>& read)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<uint8_t> buf(256 * 1024);
    Sha256               sha;
    uint64_t             got = 0;
    for (size_t n; !(stop && stop->load()) && (n = std::fread(buf.data(), 1, buf.size(), f)) > 0;) {
        sha.update(std::span(buf.data(), n));
        got += n;
        read(n);
    }
    std::fclose(f);
    return got == size && sha.digest() == digest;
}

// The result already stands under its final names (a cut between its renaming and the book): the same bytes?
bool stands(const install::UnpackPlan& plan, install::Source& src, const std::vector<PlaceFile>& out,
            const std::string& sd_root, const std::atomic<bool>* stop)
{
    FILE*  file = nullptr;
    size_t i = 0;
    // Its final name, or its `.part` when a cut fell between two renames.
    const auto where = [&](const PlaceFile& p) {
        const std::string final_path = absolute(sd_root, p.path);
        struct stat       st;
        return ::stat(final_path.c_str(), &st) == 0 ? final_path : absolute(sd_root, part_path(p));
    };
    const auto same = [&](const uint8_t* data, size_t n) {
        std::vector<uint8_t> there;
        while (n) {
            if (stop && stop->load()) return false;
            if (i >= out.size()) return false;
            if (!file && !(file = std::fopen(where(out[i]).c_str(), "rb"))) return false;
            const size_t take = (size_t)std::min<uint64_t>(n, out[i].size - (uint64_t)ftello(file));
            there.resize(take);
            if (std::fread(there.data(), 1, take, file) != take || !std::equal(there.begin(), there.end(), data)) return false;
            data += take;
            n -= take;
            if ((uint64_t)ftello(file) == out[i].size) {
                const bool ended = std::fgetc(file) == EOF;
                std::fclose(file);
                file = nullptr;
                i++;
                if (!ended) return false;
            }
        }
        return true;
    };
    const bool ok = install::unpack_write(plan, src, same).has_value();
    if (file) std::fclose(file);
    return ok && i == out.size();
}
}   // namespace

void drop_converted(Placement what, const std::string& sd_root)
{
    what.split = false;
    what.size = 1;
    const std::string base = place_files(what).front().path;
    std::remove(absolute(sd_root, base + ".part").c_str());
    // Numbered parts: as many as there are.
    for (int i = 1; i < 1000; i++) {
        char n[8];
        std::snprintf(n, sizeof n, ".%03d", i);
        if (std::remove(absolute(sd_root, base + n + ".part").c_str()) != 0) break;
    }
    const std::string folder = absolute(sd_root, base + ".part");
    for (int i = 0; i < 1000; i++) {
        char n[8];
        std::snprintf(n, sizeof n, "/%02d", i);
        if (std::remove((folder + n).c_str()) != 0) break;
    }
    ::rmdir(folder.c_str());
}

PlaceResult convert_placed(const std::vector<PlaceFile>& staged, Placement what, const std::string& sd_root,
                           const std::set<std::string>& ours, const std::atomic<bool>* stop,
                           const std::function<void(uint64_t, uint64_t)>& progress, const std::function<uint64_t()>& free_space)
{
    PlaceResult out;
    const auto  t0 = std::chrono::steady_clock::now();
    const auto  stopped = [&]() {
        if (!stop || !stop->load()) return false;
        out.stopped = true;
        klog::info("convert", "stopped: the downloaded file is kept");
        return true;
    };
    Parts src(staged, sd_root);
    const auto plan = install::unpack_plan(src);
    if (!plan) {
        out.why = "the file cannot be converted: " + plan.error();
        klog::warn("convert", "{}", out.why);
        return out;
    }
    what.size = plan->size;
    const std::vector<PlaceFile> files = place_files(what);
    for (const PlaceFile& p : files)
        if (!safe_path(p.path)) {
            out.why = "this package's name cannot be placed";
            klog::warn("convert", "refused a path outside {}", deposit());
            return out;
        }
    const auto done = [&]() {
        out.ok = true;
        out.files = files;
        if (progress) progress(plan->size, plan->size);
        klog::info("convert", "{} bytes placed in {} file(s) in {} ms", plan->size, files.size(),
                   std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        return out;
    };
    if (taken(files, sd_root, ours)) {
        if (stands(*plan, src, files, sd_root, stop)) {
            if (!name_parts(files, sd_root, &out.why)) {
                klog::warn("convert", "{}", out.why);
                return out;
            }
            klog::info("convert", "the card holds this very result already: kept");
            return done();
        }
        if (stopped()) return out;
        out.why = "a file of this name is already in the folder and Pulka did not put it there: move or rename it, then try again";
        klog::warn("convert", "{}", out.why);
        return out;
    }
    drop_converted(what, sd_root);   // what a cut left
    if (free_space) {
        const uint64_t room = free_space();
        if (room < plan->size + SPARE) {
            out.why = "the SD card has no room to convert this package: " + std::to_string((plan->size + SPARE - room) >> 20) +
                      " MiB more are needed";
            klog::warn("convert", "{}", out.why);
            return out;
        }
    }
    const std::string first = part_path(files.front());
    if (!paths::ensure_dir(absolute(sd_root, first.substr(0, first.find_last_of('/'))))) {
        out.why = "the deposit folder could not be made on the SD card";
        klog::warn("convert", "{}", out.why);
        return out;
    }
    // Written, then read back: half of the progress each.
    const uint64_t total = plan->size * 2;
    uint64_t       given = 0;
    auto           last = std::chrono::steady_clock::now();
    const auto     step = [&](size_t n) {
        given += n;
        const auto now = std::chrono::steady_clock::now();
        if (!progress || (now - last < std::chrono::milliseconds(500) && given < total)) return;
        last = now;
        progress(given / 2, plan->size);
    };
    Out  sink(files, sd_root);
    bool card = false;
    const install::Done written = install::unpack_write(*plan, src, [&](const uint8_t* data, size_t n) {
        if (stop && stop->load()) return false;
        card = !sink.write(data, n);
        if (!card) step(n);
        return !card;
    });
    const auto fail = [&](std::string why) {
        drop_parts(files, sd_root);
        out.why = std::move(why);
        klog::warn("convert", "{}", out.why);
        return out;
    };
    if (!written) {
        if (stopped()) {
            drop_parts(files, sd_root);
            return out;
        }
        return fail(card ? "the file could not be written (is the SD card full?)" : "the file cannot be converted: " + written.error());
    }
    for (size_t i = 0; i < files.size(); i++)
        if (i >= sink.digests.size() || !file_is(absolute(sd_root, part_path(files[i])), files[i].size, sink.digests[i], stop, step)) {
            if (stopped()) {
                drop_parts(files, sd_root);
                return out;
            }
            return fail("what was read back from the SD card is not what was written");
        }
    // Looked at again: the conversion may have taken a long while.
    if (taken(files, sd_root, ours))
        return fail("a file of this name is already in the folder and Pulka did not put it there: move or rename it, then try again");
    if (!name_parts(files, sd_root, &out.why)) {
        klog::warn("convert", "{}", out.why);
        return out;
    }
    return done();
}

}   // namespace lantern_app
