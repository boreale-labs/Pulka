// A `nup` package placed on the SD card for a launcher to run (SPEC.md
// Annex A.1, L-A.1-1 to L-A.1-5): fetched into `<path>.part` files under
// the deposit folder (/Games/ by default), in parts of 4 GiB - 1 at most when the card is FAT32, renamed
// once the SHA-256 of the whole file matched, an older version of the same
// game removed only after that. Never installed: the launcher of the user's
// choice runs it. What was placed is kept in placed.json (schema 1).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <lantern/lantern.hpp>

#include "install/package.hpp"
#include "lantern_app/line_watch.hpp"
#include "lantern_app/package.hpp"

namespace lantern_app
{

// The folder of the card a package goes to: "/Games/" unless the user chose
// another (Preferences, `deposit_dir`), always between slashes, from the root.
inline const std::string DEFAULT_DEPOSIT = "/Games/";

// The folder of a platform that cannot install (kit core/capabilities): the launchers read the card's
// "/games/" there. The card's file system ignores the case, so it is the same folder as "/Games/".
inline const std::string LAUNCHER_DEPOSIT = "/games/";
// nx2-flow's own folder, offered beside the console's default.
inline const std::string NX2FLOW_DEPOSIT = "/nx2-flow/games/";

// The folder to place in: the setting when it holds one ("" means none chosen yet), else the console's own
// default: LAUNCHER_DEPOSIT where the app cannot install, DEFAULT_DEPOSIT elsewhere.
std::string resolve_deposit(std::string_view configured, bool can_install);

// The folders the preferences offer, the console's default first, then the launcher's own folder.
std::vector<std::string> deposit_choices(bool can_install);

// `folder` as the setting keeps it, or "" when it is not a folder to write to:
// from the card's root, not the root itself, no "..", "." or empty part, no
// control character, backslash or colon, 200 characters at most.
std::string normalize_deposit(std::string_view folder);

// Sets the folder the next placements use (a folder refused leaves the last one).
void set_deposit(std::string_view folder);
const std::string& deposit();

// A file the placement writes: a path from the SD card's root, and its size.
struct PlaceFile
{
    std::string path;
    uint64_t    size = 0;
    bool        in_folder = false;   // a part `00`, `01`... of a folder that stands for the file
};

// Where a part is written until the whole is checked: `<path>.part`, or, for a
// part of a folder, the same name in `<folder>.part/` (L-A.1-4).
std::string part_path(const PlaceFile& file);

// One package to place. `format`: "nup", or an `nsp`, `nsz`, `xci` or `xcz`
// of the first Switch placed for a launcher (L-A.1-7); `split` on a FAT32 card;
// `folder_parts`: the parts as a folder, for a launcher that reads no `.001`.
struct Placement
{
    std::string title;   // the base game's, for its updates and add-ons too
    std::string app_id;
    int64_t     version_code = 0;
    std::string format = "nup";
    uint64_t    size = 0;
    bool        split = false;
    bool        folder_parts = false;
};

// Where the package goes, and in which parts (lantern::nup_files, launcher_files).
std::vector<PlaceFile> place_files(const Placement& what);

struct PlaceResult : PackageResult
{
    std::vector<PlaceFile> files;   // what was placed, once ok
};

// How many bytes of the plan's `.part` files can be taken up: the parts in
// order, all full but the last. A set that does not fit the plan (a part
// larger than planned, one missing in the middle) is deleted and gives 0.
uint64_t resumable(const std::vector<PlaceFile>& plan, const std::string& sd_root);

// Fetches `request` into the plan's `.part` files under `sd_root` (resuming
// what they hold), checks the SHA-256 of the whole, as received and as read
// back from the card, then renames them to their final names. A final name
// that is taken and not in `ours` (what placed.json lists) is never written
// over: it is kept when it already holds this very package, refused otherwise. On a failed check the parts are deleted; on `stop` they
// are kept. `ranges`: the same package read over several connections
// (range_source.hpp), asked first; what it does not bring, `client` asks for
// in one request. `watch`: the client's, when it waits for its turn (IN_LINE).
PlaceResult place_nup(lantern::Client& client, const PackageRequest& request, const std::vector<PlaceFile>& plan,
                      const std::string& sd_root, const std::atomic<bool>* stop,
                      const std::function<void(uint64_t)>& progress, install::Source* ranges = nullptr,
                      const LineWatch* watch = nullptr, const std::set<std::string>& ours = {}, bool staged = false);

// The same over the server's own link (open_link), `connections` of them at
// most, `piece` bytes a request (piece_for); false `ok` and `why` when there is none.
PlaceResult place_package(lantern_kit::Platform& platform, const lantern_kit::Server& server, const PackageRequest& request,
                          const std::vector<PlaceFile>& plan, const std::string& sd_root, int connections, uint64_t piece,
                          const std::atomic<bool>* stop, const std::function<void(uint64_t)>& progress,
                          const std::set<std::string>& ours = {}, bool staged = false);

// With `staged`, place_nup and place_package stop once the whole is checked:
// the file stays in its `.part` files, which no launcher lists, for what
// makes something else of it (convert_place.hpp).

// What place_nup refuses to write or delete: a path outside the deposit folder (and the default ones), or with `..`.
bool safe_path(const std::string& path);

// Whether one of the plan's final names holds something not in `ours` (placed.json's files, in lower case).
bool taken(const std::vector<PlaceFile>& plan, const std::string& sd_root, const std::set<std::string>& ours);

// Gives the checked `.part` files of the plan their final names.
bool name_parts(const std::vector<PlaceFile>& plan, const std::string& sd_root, std::string* why);

// Whether the plan's parts are on the card, whole and of that SHA-256: a file to convert needs no server then.
bool staged_whole(const std::vector<PlaceFile>& plan, const std::string& sd_root, const std::string& sha256, uint64_t size,
                  const std::atomic<bool>* stop);

// Deletes the plan's `.part` files (a placement given up).
void drop_parts(const std::vector<PlaceFile>& plan, const std::string& sd_root);

// What Pulka placed: one record by app id, the last version only.
struct PlacedRecord
{
    std::string              app_id;          // 16 hex digits
    int64_t                  version_code = 0;
    std::string              name;            // the game's, for a screen
    std::string              server_uid;
    uint64_t                 size = 0;
    std::vector<std::string> files;           // paths from the SD root
    std::string              kept;            // the record's keys this build does not know (a JSON object)
};

class PlacedBook
{
  public:
    static constexpr int    SCHEMA = 1;
    static constexpr size_t MAX_RECORDS = 2000;
    static constexpr size_t MAX_FILES = 512;

    // A missing file is an empty book; a file of a newer schema is read as
    // empty, `newer` set, and never written over.
    bool load(const std::string& path);
    bool save(const std::string& path) const;

    const PlacedRecord* find(const std::string& app_id) const;
    void                put(const PlacedRecord& record);
    void                erase(const std::string& app_id);
    const std::map<std::string, PlacedRecord>& all() const { return records; }

    // Every file the book lists, in lower case (the card ignores the case).
    std::set<std::string> files() const;

    // What the console tells /v1/apps/missing: app id -> version placed.
    std::map<std::string, int64_t> versions() const;

    bool newer = false;

  private:
    std::map<std::string, PlacedRecord> records;
    std::string                         kept;   // the file's top-level keys this build does not know
};

// `fresh` recorded in the book at `book_path` once its files are in place
// (L-A.1-5): the older record's files that `fresh` does not reuse are
// deleted after the book lists both, then the book is written with `fresh`
// only. "" or why not (a newer book is never written over).
std::string commit_placed(const std::string& book_path, const std::string& sd_root, const PlacedRecord& fresh);

// Deletes a placed game's files and forgets it (the launcher's saves are
// never touched): paths that could not be removed.
std::vector<std::string> remove_placed(const std::string& book_path, const std::string& sd_root, const std::string& app_id,
                                       std::string* why);

}   // namespace lantern_app
