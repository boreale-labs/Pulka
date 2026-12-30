// homebrew/install.cpp: a single file put at its place, an archive unpacked
// and checked against its manifest, an update that drops a file, consent
// asked for the paths outside the app's own folders, a package that is not
// the announced one refused, the book written and read (schema, a newer one
// left alone), an uninstall that leaves no empty folder.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <ctime>
#include <string>
#include <vector>

#include "check.h"
#include "fs.hpp"
#include "homebrew/install.hpp"
#include "program_head.hpp"
#include "temp_dir.hpp"
#include "util/sha256.hpp"
#include "util/zip_write.hpp"

using namespace homebrew;

namespace
{
lantern::Digest digest_of(const std::string& bytes)
{
    Sha256 h;
    h.update(bytes);
    return h.digest();
}

lantern::Homebrew entry_for(const std::string& id, const std::string& version, const std::string& format, const std::string& file_bytes,
                            const std::string& path)
{
    lantern::Homebrew e;
    e.id = id.c_str();
    e.platform = "switch";
    e.kind = "app";
    e.name = "Demo";
    e.version = version.c_str();
    e.build = 1;
    e.package.format = format.c_str();
    e.package.file = "/files/demo";
    e.package.size = file_bytes.size();
    e.package.sha256 = digest_of(file_bytes);
    e.package.path = path.c_str();
    lantern::ManifestEntry m;
    m.path = path.c_str();
    m.size = file_bytes.size();
    m.sha256 = e.package.sha256;
    e.package.manifest.push_back(m);
    e.package.manifest_sha256 = lantern::manifest_digest(e.package.manifest);
    return e;
}

void test_single_file()
{
    TempDir     t("hb_single");
    const std::string nro = "NRO0demo-bytes";
    const std::string pkg = t.path() + "/dl.nro", sd = t.path() + "/sd";
    fs::write(pkg, nro);
    const auto e = entry_for("org.example.demo", "1.0", "nro", nro, "/switch/org.example.demo/org.example.demo.nro");
    const auto out = install(e, pkg, sd, t.path() + "/stage", nullptr, nullptr);
    if (!CHECK(out.ok)) {
        fprintf(stderr, "  %s\n", out.why.c_str());
        return;
    }
    CHECK(fs::read(sd + "/switch/org.example.demo/org.example.demo.nro") == nro);
    CHECK(out.record.id == "org.example.demo" && out.record.files == std::vector<std::string>({ "/switch/org.example.demo/org.example.demo.nro" }));
    // A package that is not the announced one is refused and nothing written.
    fs::write(pkg, "other");
    const std::string sd2 = t.path() + "/sd2";
    CHECK(!install(e, pkg, sd2, t.path() + "/stage", nullptr, nullptr).ok && !fs::exists(sd2 + "/switch/org.example.demo/org.example.demo.nro"));
    // An uninstall takes the file and the folder.
    CHECK(uninstall(out.record, sd).size() == 1 && !fs::exists(sd + "/switch/org.example.demo"));
}

lantern::Homebrew zip_entry(const std::string& version, const std::vector<std::pair<std::string, std::string>>& files, const std::string& zip)
{
    lantern::Homebrew e = entry_for("org.example.demo", version, "zip", zip, "");
    e.package.manifest.clear();
    for (const auto& [path, bytes] : files) {
        lantern::ManifestEntry m;
        m.path = path.c_str();
        m.size = bytes.size();
        m.sha256 = digest_of(bytes);
        e.package.manifest.push_back(m);
    }
    e.package.manifest_sha256 = lantern::manifest_digest(e.package.manifest);
    return e;
}

std::string zip_of(const std::vector<std::pair<std::string, std::string>>& files)
{
    std::vector<std::pair<std::string, std::string>> named;
    for (const auto& [path, bytes] : files) named.push_back({ path.substr(1), bytes });
    const std::time_t now = 1700000000;
    std::tm tm {};
    gmtime_r(&now, &tm);
    return zip_write::stored(tm, named);
}

void test_archive()
{
    TempDir     t("hb_zip");
    const std::string sd = t.path() + "/sd", stage = t.path() + "/stage", pkg = t.path() + "/dl.zip";
    const std::string base = "/switch/org.example.demo/";
    const std::vector<std::pair<std::string, std::string>> v1 = { { base + "demo.nro", "one" }, { base + "data/a.bin", "aaa" }, { base + "old.txt", "old" } };
    const std::string z1 = zip_of(v1);
    fs::write(pkg, z1);
    const auto first = install(zip_entry("1.0", v1, z1), pkg, sd, stage, nullptr, nullptr);
    if (!CHECK(first.ok)) {
        fprintf(stderr, "  %s\n", first.why.c_str());
        return;
    }
    CHECK(fs::read(sd + base + "data/a.bin") == "aaa" && first.record.files.size() == 3);
    // The update ships two files only: old.txt goes.
    const std::vector<std::pair<std::string, std::string>> v2 = { { base + "demo.nro", "two" }, { base + "data/a.bin", "aaa" } };
    const std::string z2 = zip_of(v2);
    fs::write(pkg, z2);
    const auto second = install(zip_entry("2.0", v2, z2), pkg, sd, stage, &first.record, nullptr);
    CHECK(second.ok && second.removed == std::vector<std::string>({ base + "old.txt" }));
    CHECK(fs::read(sd + base + "demo.nro") == "two" && !fs::exists(sd + base + "old.txt"));
    // An archive with a file its manifest does not list is refused, nothing moved.
    const std::string z3 = zip_of({ { base + "demo.nro", "three" }, { base + "extra", "x" } });
    fs::write(pkg, z3);
    CHECK(!install(zip_entry("3.0", { { base + "demo.nro", "three" } }, z3), pkg, sd, stage, nullptr, nullptr).ok);
    CHECK(fs::read(sd + base + "demo.nro") == "two");
    // A path outside the app's folders asks the user; a refusal writes nothing.
    const std::vector<std::pair<std::string, std::string>> v4 = { { base + "demo.nro", "four" }, { "/atmosphere/contents/x/exefs.nsp", "p" } };
    const std::string z4 = zip_of(v4);
    fs::write(pkg, z4);
    size_t asked = 0;
    const auto no = install(zip_entry("4.0", v4, z4), pkg, sd, stage, nullptr, [&](const std::vector<std::string>& p) { asked = p.size(); return false; });
    CHECK(!no.ok && no.declined && asked == 1 && fs::read(sd + base + "demo.nro") == "two");
    CHECK(install(zip_entry("4.0", v4, z4), pkg, sd, stage, nullptr, [](const std::vector<std::string>&) { return true; }).ok);
    CHECK(fs::read(sd + "/atmosphere/contents/x/exefs.nsp") == "p");
}

// The programs' console is read from the package's own bytes, and a "no"
// leaves the card and the book as they were.
void test_console()
{
    TempDir            t("hb_console");
    const std::string  base = "/switch/org.example.demo/", at = base + "org.example.demo.nro";
    const std::string  pkg = t.path() + "/dl", sd = t.path() + "/sd", stage = t.path() + "/stage";
    std::vector<Built> seen;
    bool               yes = false, begun = false;
    const Suits        suits = [&](const std::vector<Built>& p) { seen = p; return yes; };
    const Begin        begin = [&](const Record&) { begun = true; return true; };

    const std::string nro = program_head(2) + "rest of the program";
    fs::write(pkg, nro);
    const auto single = entry_for("org.example.demo", "1.0", "nro", nro, at);
    const auto no = install(single, pkg, sd, stage, nullptr, nullptr, begin, suits);
    CHECK(!no.ok && no.declined && !begun && seen == std::vector<Built>({ Built::Switch2 }) && !fs::exists(sd + at));
    yes = true;
    CHECK(install(single, pkg, sd, stage, nullptr, nullptr, begin, suits).ok && begun && fs::read(sd + at) == nro);

    const std::vector<std::pair<std::string, std::string>> files = { { at, program_head() }, { base + "read.me", "text" },
                                                                     { "/switch/.overlays/demo.ovl", program_head(1) } };
    const std::string zip = zip_of(files);
    const auto        consent = [](const std::vector<std::string>&) { return true; };
    fs::write(pkg, zip);
    yes = begun = false;
    const auto kept = install(zip_entry("2.0", files, zip), pkg, sd, stage, nullptr, consent, begin, suits);
    CHECK(!kept.ok && kept.declined && !begun && seen == std::vector<Built>({ Built::Unmarked, Built::Switch1 }));
    CHECK(fs::read(sd + at) == nro && !fs::exists(stage + at));
    yes = true;
    CHECK(install(zip_entry("2.0", files, zip), pkg, sd, stage, nullptr, consent, begin, suits).ok && fs::read(sd + at) == program_head());
}

void test_book()
{
    TempDir     t("hb_book");
    const std::string file = t.path() + "/homebrew.json";
    Book        b;
    CHECK(b.load(file) && b.all().empty());
    Record r;
    r.id = "demo";
    r.version = "1.0";
    r.platform = "switch";
    r.build = 3;
    r.files = { "/switch/demo/demo.nro" };
    b.put(r);
    CHECK(b.save(file));
    Book c;
    CHECK(c.load(file) && c.find("demo") && c.find("demo")->build == 3 && c.find("demo")->files == r.files);
    // A later schema is read as empty and never written over.
    fs::write(file, "{\"schema\":9,\"installed\":[{\"id\":\"x\"}]}");
    Book d;
    CHECK(d.load(file) && d.newer && d.all().empty() && !d.save(file));
    CHECK(fs::read(file).find("\"schema\":9") != std::string::npos);
    // Not JSON: not read.
    fs::write(file, "nope");
    CHECK(!Book().load(file));
}

void test_pending()
{
    TempDir     t("hb_pending");
    const std::string sd = t.path() + "/sd", stage = t.path() + "/stage", pkg = t.path() + "/dl.zip";
    const std::string base = "/switch/org.example.demo/";
    const std::vector<std::pair<std::string, std::string>> v1 = { { base + "demo.nro", "one" }, { base + "old.txt", "old" } };
    const std::string z1 = zip_of(v1);
    fs::write(pkg, z1);
    const auto first = install(zip_entry("1.0", v1, z1), pkg, sd, stage, nullptr, nullptr);
    CHECK(first.ok && !first.record.pending);
    const std::vector<std::pair<std::string, std::string>> v2 = { { base + "demo.nro", "two" }, { base + "new.txt", "n" } };
    const std::string z2 = zip_of(v2);
    fs::write(pkg, z2);
    // The book is told first, before any file moves, and lists both versions' files.
    Record seen;
    bool   untouched = false;
    const auto second = install(zip_entry("2.0", v2, z2), pkg, sd, stage, &first.record, nullptr, [&](const Record& p) {
        seen = p;
        untouched = fs::read(sd + base + "demo.nro") == "one" && !fs::exists(sd + base + "new.txt");
        return true;
    });
    CHECK(second.ok && !second.record.pending);
    CHECK(untouched && seen.pending && seen.build == second.record.build);
    CHECK(seen.files.size() == 3);   // demo.nro, new.txt, and old.txt of the old version
    // A book that cannot be written stops the install before it begins.
    fs::write(pkg, z1);
    const auto refused = install(zip_entry("1.0", v1, z1), pkg, sd, stage, &second.record, nullptr, [](const Record&) { return false; });
    CHECK(!refused.ok && fs::read(sd + base + "demo.nro") == "two");
    // pending survives the book file; an absent flag reads false.
    Book b;
    b.put(seen);
    const std::string file = t.path() + "/homebrew.json";
    CHECK(b.save(file));
    Book c;
    CHECK(c.load(file) && c.find(seen.id) && c.find(seen.id)->pending);
    Book d;
    fs::write(file, "{\"schema\":1,\"installed\":[{\"id\":\"x\"}]}");
    CHECK(d.load(file) && d.find("x") && !d.find("x")->pending);
}

void test_sweep()
{
    TempDir     t("hb_sweep");
    const std::string sd = t.path() + "/sd", stage = t.path() + "/stage", pkg = t.path() + "/dl.pkg";
    Book        b;
    Record      r;
    r.id = "demo";
    r.files = { "/switch/demo/demo.nro" };
    b.put(r);
    fs::write(pkg, "half");
    fs::write(stage + "/switch/demo/x", "x");
    fs::write(sd + "/switch/demo/demo.nro", "kept");
    fs::write(sd + "/switch/demo/demo.nro.part", "cut");
    sweep_leftovers(b, sd, stage, pkg);
    CHECK(!fs::exists(pkg) && !fs::exists(stage) && !fs::exists(sd + "/switch/demo/demo.nro.part"));
    CHECK(fs::read(sd + "/switch/demo/demo.nro") == "kept");
    sweep_leftovers(b, sd, stage, pkg);   // nothing left: no harm
}

// ---- From a source of homebrew (homebrew/open_source)

const std::string SOURCE = "https://homebrew.example.org/source.json";

std::string hex_of(const std::string& bytes)
{
    Sha256 h;
    h.update(bytes);
    return h.hex();
}

open_source::File source_file(const std::string& bytes, open_source::Install install, const std::string& version = "1.0")
{
    open_source::File f;
    f.console = "switch";
    f.version = version;
    f.name = "x";
    f.url = "https://homebrew.example.org/x";
    f.size = bytes.size();
    f.sha256 = hex_of(bytes);
    f.install = std::move(install);
    return f;
}

void test_from_source()
{
    TempDir           t("hb_source");
    const std::string sd = t.path() + "/sd", stage = t.path() + "/stage", pkg = t.path() + "/dl";
    std::string       why;
    const auto        yes = [](const std::vector<std::string>&) { return true; };

    // One file: its size and fingerprint before anything
    const std::string nro = "NRO0lamp";
    const auto        lamp = source_file(nro, { open_source::Install::How::File, "switch/lamp.nro", "", {} });
    fs::write(pkg, "NRO0evil");
    CHECK(!plan_of(lamp, "lamp", SOURCE, pkg, sd, nullptr, &why) && why == "the package is not the one announced");
    fs::write(pkg, nro);
    auto plan = plan_of(lamp, "lamp", SOURCE, pkg, sd, nullptr, &why);
    if (!CHECK(plan)) return;
    auto done = install(*plan, pkg, sd, stage, nullptr, nullptr);
    CHECK(done.ok && fs::read(sd + "/switch/lamp.nro") == nro && done.record.source == SOURCE && done.record.sha256 == lamp.sha256);
    // The one put there by hand, elsewhere, gives way to it
    fs::write(sd + "/switch/old/lamp.nro", "hand");
    Record hand;
    hand.files = { "/switch/old/lamp.nro" };
    CHECK(install(*plan, pkg, sd, stage, &hand, nullptr).ok && !fs::exists(sd + "/switch/old/lamp.nro"));
    CHECK(!plan_of(source_file(nro, { open_source::Install::How::File, "boot.dat", "", {} }), "lamp", SOURCE, pkg, sd, nullptr, &why));

    // An archive: what `take` names, the settings already there kept
    const auto                  how = open_source::Install{ open_source::Install::How::Archive, "", "", { "switch/", "config/", "atmosphere/contents/" } };
    const std::string           module = "/atmosphere/contents/0100000000001234/exefs.nsp", settings = "/config/tide/set.ini";
    const std::string           z1 = zip_of({ { "/switch/tide.nro", "one" }, { settings, "theirs" }, { module, "m" }, { "/README.md", "r" }, { "/switch/gone.txt", "g" } });
    const auto                  v1 = source_file(z1, how);
    std::vector<std::string>    asked;
    fs::write(pkg, z1);
    fs::write(sd + settings, "mine");
    plan = plan_of(v1, "tide", SOURCE, pkg, sd, nullptr, &why);
    if (!CHECK(plan)) return;
    CHECK(!install(*plan, pkg, sd, stage, nullptr, [&](const std::vector<std::string>& p) { asked = p; return false; }).ok);
    CHECK(asked == std::vector<std::string>({ module }) && !fs::exists(sd + "/switch/tide.nro"));
    done = install(*plan, pkg, sd, stage, nullptr, yes);
    CHECK(done.ok && done.record.files.size() == 3 && fs::read(sd + settings) == "mine" && fs::read(sd + module) == "m" && !fs::exists(sd + "/README.md"));

    // An update: asks nothing for what it had, drops what is gone
    const std::string z2 = zip_of({ { "/switch/tide.nro", "two" }, { module, "m2" }, { "/README.md", "r" } });
    const auto        v2 = source_file(z2, how, "2.0");
    fs::write(pkg, z2);
    plan = plan_of(v2, "tide", SOURCE, pkg, sd, &done.record, &why);
    CHECK(plan && install(*plan, pkg, sd, stage, &done.record, nullptr).ok);
    CHECK(fs::read(sd + "/switch/tide.nro") == "two" && fs::read(sd + module) == "m2" && !fs::exists(sd + "/switch/gone.txt") && fs::read(sd + settings) == "mine");

    // Settings it had put there itself stay through an update, and stay its own
    const std::string z3 = zip_of({ { "/switch/tide.nro", "one" }, { "/config/tide/new.ini", "first" } });
    fs::write(pkg, z3);
    plan = plan_of(source_file(z3, how), "tide", SOURCE, pkg, sd, nullptr, &why);
    done = install(*plan, pkg, sd, stage, nullptr, yes);
    CHECK(done.ok && fs::read(sd + "/config/tide/new.ini") == "first");
    fs::write(pkg, z2);
    plan = plan_of(v2, "tide", SOURCE, pkg, sd, &done.record, &why);
    const auto after = install(*plan, pkg, sd, stage, &done.record, yes);
    CHECK(after.ok && fs::exists(sd + "/config/tide/new.ini") && after.record.files.size() == 3);

    fs::write(pkg, "not a zip");
    CHECK(!plan_of(source_file("not a zip", how), "tide", SOURCE, pkg, sd, nullptr, &why) && why.starts_with("the archive is damaged"));
}

void test_book_of_sources()
{
    TempDir           t("hb_book_source");
    const std::string file = t.path() + "/homebrew.json";
    Record            server, source;
    server.id = source.id = "editor";
    server.server_uid = "u";
    server.files = { "/switch/editor/editor.nro" };
    source.source = SOURCE;
    source.sha256 = "ab";
    source.date = "2026-12-01";
    source.files = { "/switch/Editor.nro" };
    Book b;
    b.put(server);
    b.put(source);
    CHECK(b.all().size() == 2 && b.save(file));
    Book c;
    CHECK(c.load(file) && c.all().size() == 2 && c.find("editor") && c.find("editor")->source.empty());
    const Record* kept = c.find(key_of(SOURCE, "editor"));
    CHECK(kept && kept->sha256 == "ab" && kept->date == "2026-12-01" && kept->files == source.files);
    c.source_moved(SOURCE, "https://example.org/new.json");
    CHECK(c.all().size() == 2 && !c.find(key_of(SOURCE, "editor")) && c.find(key_of("https://example.org/new.json", "editor")));
    c.source_moved("https://example.org/new.json", SOURCE);
    // A third writes over the one of the source, whatever the capitals: its record goes, the other stays
    Record third;
    third.id = "third";
    third.files = { "/switch/editor.nro" };
    c.put(third);
    c.claim(third);
    CHECK(c.all().size() == 2 && !c.find(key_of(SOURCE, "editor")) && c.find("editor"));
}
}   // namespace

int main()
{
    test_from_source();
    test_book_of_sources();
    test_single_file();
    test_pending();
    test_sweep();
    test_archive();
    test_console();
    test_book();
    return CHECK_DONE("homebrew install: a single file, the book, uninstall, a wrong package refused");
}
