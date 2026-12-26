// open_source — a source of homebrew in the open format of Bivouac
// (docs/source.md of boreale-labs/Bivouac, version 1): JSON files on any
// static host. `source.json` says who publishes and where the rest is, a list
// has a line for each homebrew of a console, a sheet all that is known of one,
// and the texts are translated beside them. These read the four, compare one
// homebrew with another as the scale says, and say where a file goes on the
// SD card. A `schema` newer than this one's is not read, a field, a `how` or a
// `kind` not known is passed over. Plain C++, no network and no file:
// host-tested (tests/open_source); action/source_flow fetches and keeps them.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace open_source
{

constexpr int         SCHEMA = 1;
constexpr const char* BIVOUAC = "https://bivouac.boreale.dev/api/1/source.json";
// What a reader refuses beyond, as the format says.
constexpr size_t SOURCE_MOST = 64 << 10, LIST_MOST = 4 << 20, SHEET_MOST = 256 << 10;
constexpr size_t MAX_ROWS = 4000;

struct List
{
    std::string console, file, sha256;
    size_t      count = 0;
};

struct Source
{
    std::string              id, name, about, home, updated;
    std::vector<List>        lists;
    std::string              sheets;              // "app/{id}.json"
    std::vector<std::string> languages;
    std::string              texts, pictures;     // "" none; the pictures' folder
    std::string              sheet_texts;         // "text/{language}/sheets-{console}.json", "" none
    std::string              moved;               // its new address, "" none

    const List* list_of(const std::string& console) const;
};

constexpr int BEST = 5;   // a grade goes from 1 to this; 0: not rated yet
// Why it asks for care, from what it does and never from what its author admits: it works before the
// system does, it handles the system's software, it drives the hardware, it opens the system's files.
enum class Deep { Start, Firmware, Hardware, System, Other };
// What a documented risk touches, from the gravest.
enum class Risk { Brick, Security, Crash, Other };
enum class Upkeep { Unknown, Active, Finished, Unmaintained, Archived };
enum class Status { Unsaid, UpToDate, MayCrash, NotVerifiable };

struct Row
{
    std::string id, rev, name, summary, category, author, icon, version, date, sha256, replaced_by;
    std::string firmware_min, firmware_max;
    int         grade = 0;
    bool        deep = false;   // what it does asks for care: its sheet says why
    Upkeep      upkeep = Upkeep::Unknown;
    Status      status = Status::Unsaid;
    uint64_t    size = 0;
    bool        installs = false;

    bool ended() const { return this->upkeep == Upkeep::Unmaintained || this->upkeep == Upkeep::Archived; }
};

struct RiskNote
{
    Risk        kind = Risk::Other;
    std::string what, protect, source;
    bool        read = false;   // in its file, not documented: the file's status says it
};

// Another homebrew: of the same source by its id, or by its name and maybe an address.
struct Link
{
    std::string id, name, url, how;
};
// One of `any` is enough.
struct Need
{
    std::vector<Link> any;
};

struct Install
{
    enum class How { None, File, Archive };
    How                      how = How::None;
    std::string              to, from;
    std::vector<std::string> take;
};

struct File
{
    std::string console, version, date, page, name, url, sha256;
    std::string firmware_min, firmware_max;
    uint64_t    size = 0;
    Status      status = Status::Unsaid;
    Install     install;

    // The console can take it by itself: a file, its fingerprint, and where it goes.
    bool installs() const { return !this->url.empty() && this->install.how != Install::How::None; }
};

struct Shot
{
    std::string file, small;
};

struct Sheet
{
    std::string id, name, summary, category, needs, know, docs, author, repository_url, repository_name;
    bool        closed = false;
    std::vector<File>                                files;
    std::optional<std::vector<RiskNote>>             risks;   // none: nobody looked
    std::vector<std::string>                         features;
    std::vector<std::pair<std::string, std::string>> controls;   // press, does
    std::vector<Shot>                                shots;
    std::string                                      icon;
    std::optional<std::vector<Deep>>                 deep;    // none: its source does not work it out
    bool                                             open_door = false;   // it answers the network without a password
    int                                              grade = 0;
    Upkeep                                           upkeep = Upkeep::Unknown;
    std::vector<Need>                                needed;
    std::vector<Link>                                works_with, conflicts, replacements, similar, versions;

    const File* file_of(const std::string& console) const;
    // It may block the console or damage it: asked by holding. From `deep`, the same for all; from a
    // documented brick when the source does not work `deep` out.
    bool        holds() const;
};

// "tide-clock": small letters, digits and dashes.
bool is_id(const std::string& s);

using Texts = std::map<std::string, std::string>;

// nullopt, with why in English: not JSON, a newer schema, a field required missing.
std::optional<Source>           read_source(const std::string& json, std::string* why);
std::optional<std::vector<Row>> read_list(const std::string& json, const std::string& console, std::string* why);
std::optional<Sheet>            read_sheet(const std::string& json, const std::string& id, std::string* why);
// text/<language>/apps-<console>.json (each summary by its id), text/<language>/sheets-<console>.json
// (each translation by its English, for all of a console's homebrew) and, from a source that has no
// such file, text/<language>/app/<id>.json (the same for one homebrew): empty when not read.
Texts read_texts(const std::string& json);

void translate(std::vector<Row>& rows, const Texts& summaries);
void translate(Sheet& sheet, const Texts& texts);

// Its address, absolute, "" unless https: a path is relative to source.json.
std::string address(const std::string& source_json, const std::string& path);
std::string sheet_path(const Source& source, const std::string& id);
std::string text_path(const Source& source, const std::string& language, const std::string& file);
// The texts of all of a console's homebrew, in one file; "" when the source has a file for each instead.
std::string sheet_texts_path(const Source& source, const std::string& language, const std::string& console);
std::string picture(const Source& source, const std::string& source_json, const std::string& file);
// The one of the source's languages for a player's ("fr-CA": its own, else "fr"); "" English.
std::string language_for(const Source& source, const std::string& locale);

// "https://host/…/source.json" of what a person typed (the scheme and the file
// may be left out), "" when it is no address.
std::string typed_address(const std::string& text);
std::string host_of(const std::string& url);

// "18.0.0" before "21.0.0": two versions of the system compared by their numbers.
bool older(const std::string& a, const std::string& b);

// The first of two worth more: maintained and not crashing, then the higher
// grade, then the name. A documented risk counts for nothing: its author helps.
bool better(const Row& a, const Row& b);
// The rows `links` name, in their order, those not in the list left out; sorted by better() when `rated`.
std::vector<size_t> rows_of(const std::vector<Row>& rows, const std::vector<Link>& links, bool rated);
// Same category, the best first, at most `most`: for a sheet whose source gives no `similar`.
std::vector<size_t> alike(const std::vector<Row>& rows, const std::string& id, size_t most);
// The others of its author.
std::vector<size_t> of_author(const std::vector<Row>& rows, const std::string& id);

// Whether `path` may be written on the card for a homebrew: from its root, no "..",
// nothing of the console's own (Nintendo's folder, Atmosphère's core, a boot file), nor Pulka itself.
bool may_place(const std::string& path);
// Whether a person is asked before it is written: outside switch/ (and its
// overlays) and config/, where a homebrew keeps its settings and nothing already there is written over.
bool asks(const std::string& path);
// Whether it only starts with the console: something of Atmosphère's.
bool wants_restart(const std::string& path);
// Where each name of an archive goes, "/switch/…" by its name in it: what is
// under `from` and named by `take`. Empty, with why, when one may not be placed
// or nothing is left.
std::map<std::string, std::string> places(const Install& install, const std::vector<std::string>& names, std::string* why);

// "deep", "upkeep"… as the words the texts are under: "start", "active".
const char* word(Deep deep);
const char* word(Upkeep upkeep);
const char* word(Status status);

}   // namespace open_source
