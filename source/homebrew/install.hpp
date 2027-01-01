// Installing a homebrew package onto the SD card, from a Lantern server
// (SPEC.md § 8.3) or from a source of homebrew (homebrew/open_source). First a
// plan: what goes where, what asks for consent. A server's is made by the
// library from its manifest, a source's here, from the archive's own table.
// Then the same writing for both: a single file at its place, an archive
// unpacked aside, checked, then moved in; what an update no longer ships is
// removed. The installed ones are kept in a book
// (config/boreale/pulka/homebrew.json, schema 1). Plain C++, host-tested
// (tests/homebrew_install).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <lantern/lantern.hpp>

#include "homebrew/console_check.hpp"
#include "homebrew/open_source.hpp"

namespace homebrew
{

struct Record
{
    std::string              id, version, platform, server_uid;
    uint64_t                 build = 0;
    // From a source: its address, the package's SHA-256 (another one there is
    // an update), the date it was published on and its name. "" for a server's.
    std::string              source, sha256, date, name;
    std::vector<std::string> files;   // every path written, from the SD root
    // Set while an install is under way (and kept if it was cut): `files` then
    // holds the old version's and the new one's, so nothing is left unlisted.
    bool                     pending = false;
};

// What the book keeps one under: a server's by its id, a source's by the
// source too, since two sources may each have an "editor".
std::string key_of(const std::string& source, const std::string& id);
inline std::string key_of(const Record& r) { return key_of(r.source, r.id); }

// What is installed, by key. A file of a newer schema is read as empty and
// never written over.
class Book
{
  public:
    static constexpr size_t MAX_RECORDS = 2000;

    bool load(const std::string& path);
    bool save(const std::string& path) const;
    const Record* find(const std::string& key) const;
    void put(const Record& record);
    void erase(const std::string& key);
    // The files of `record` are its own from now on: another one's record that
    // had the same path no longer lists it, and goes when it has none left.
    void claim(const Record& record);
    // A source changed its address: what came from it is still its own.
    void source_moved(const std::string& from, const std::string& to);
    const std::map<std::string, Record>& all() const { return this->records; }
    bool newer = false;   // the file on disk is of a later schema: not written

  private:
    std::map<std::string, Record> records;
};

struct Outcome
{
    bool                     ok = false;
    bool                     declined = false;   // the user refused the paths that need consent, or the console check said no
    std::string              why;
    Record                   record;
    std::vector<std::string> removed;   // files of the old version no longer shipped
};

// One file of a package, and where it goes.
struct Placed
{
    std::string path;     // from the SD root: "/switch/x/x.nro"
    std::string name;     // in the archive; "" for a single file
    std::string sha256;   // "" when only the whole package's is known
    uint64_t    size = 0;
    bool        asks = false;   // needs the user's consent
};

// What an install will do, before anything is written.
struct Plan
{
    Record              record;   // as the book will have it
    std::string         sha256;   // the package's, and its size
    uint64_t            size = 0;
    bool                archive = false;
    bool                complete = false;   // the archive holds nothing but `files`
    bool                checked = false;    // the package was hashed to make this
    std::vector<Placed> files;
};

// `entry`'s, from its manifest; nullopt and why when it is refused.
std::optional<Plan> plan_of(const lantern::Homebrew& entry, std::string* why);
// `file` of homebrew `id` in the source at `source`, already fetched whole to
// `package_file`: its size and SHA-256 are checked before it is read, then
// where each of its files goes. A settings file already on the card (`config/`)
// is kept and left out, unless `old` had put it there: kept, and still its.
std::optional<Plan> plan_of(const open_source::File& file, const std::string& id, const std::string& source, const std::string& package_file,
                            const std::string& sd_root, const Record* old, std::string* why);

// Asked with the paths that need the user's consent (§ 8.3); false refuses.
using Consent = std::function<bool(const std::vector<std::string>& paths)>;

// Why a package whose size or SHA-256 is another is refused.
inline constexpr const char* NOT_ANNOUNCED = "the package is not the one announced";

// Called once the package is checked and before any file is placed, with the
// record to write down as pending; false stops the install (nothing placed).
using Begin = std::function<bool(const Record& pending)>;

// Asked with what each program (`.nro`, `.ovl`) of the package was built for,
// read from its checked bytes before any file is placed; false stops the
// install (nothing placed).
using Suits = std::function<bool(const std::vector<Built>& programs)>;

// Installs `entry` from `package_file` (fetched whole, its SHA-256 checked
// again here) under `sd_root`; `staging` is a folder this may empty and use.
// `old` is the record of the version being replaced, if any.
Outcome install(const lantern::Homebrew& entry, const std::string& package_file, const std::string& sd_root,
                const std::string& staging, const Record* old, const Consent& consent,
                const Begin& begin = nullptr, const Suits& suits = nullptr);
// The same, already planned.
Outcome install(const Plan& plan, const std::string& package_file, const std::string& sd_root,
                const std::string& staging, const Record* old, const Consent& consent,
                const Begin& begin = nullptr, const Suits& suits = nullptr);

// What an interrupted install leaves behind, removed at startup (never while
// one runs): the downloaded `package_file`, the `staging` folder, and the
// ".part" beside each file the book records (an update's single-file copy).
// A first install's ".part" is not in the book and stays until the next try.
void sweep_leftovers(const Book& book, const std::string& sd_root, const std::string& staging, const std::string& package_file);

// Removes what `record` wrote (a file at a time, then the folders it left
// empty under a "switch/<id>" or "config/<id>" root).
std::vector<std::string> uninstall(const Record& record, const std::string& sd_root);

}   // namespace homebrew
