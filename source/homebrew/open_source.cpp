// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "homebrew/open_source.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <set>
#include <tuple>
#include <utility>

#include "library/catalog.hpp"
#include "saves/archive.hpp"
#include "util/json_util.hpp"
#include "util/klog.hpp"

namespace open_source
{

namespace
{
using nlohmann::json;
using json_util::array_at;
using json_util::integer_or;
using json_util::object_at;
using json_util::string_at;

constexpr size_t MAX_LINKS = 64, MAX_FILES = 16, MAX_ID = 64;
// A console's texts in one file: 1,900 for the 850 homebrew of the Switch, so room for MAX_ROWS of them.
constexpr size_t MAX_TEXTS = 16000;
constexpr size_t SHORT = 128, LONG = 400;

std::string lower(std::string s)
{
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

// A text for the screen.
std::string text_at(const json& j, const char* key, size_t most = SHORT)
{
    return library::display_text(string_at(j, key), most);
}

std::string https_at(const json& j, const char* key)
{
    std::string url = string_at(j, key);
    return url.starts_with("https://") && url.size() <= 2048 ? url : std::string();
}

std::string digest_at(const json& j, const char* key)
{
    std::string s = string_at(j, key);
    return s.size() == 64 && std::ranges::all_of(s, [](unsigned char c) { return std::isdigit(c) || (c >= 'a' && c <= 'f'); }) ? s : std::string();
}

uint64_t size_at(const json& j, const char* key)
{
    return (uint64_t)std::max<int64_t>(0, integer_or(j, key));
}

template <class T, size_t N>
T named(const std::string& s, const std::array<std::pair<const char*, T>, N>& names, T other)
{
    const auto it = std::ranges::find_if(names, [&](const auto& one) { return s == one.first; });
    return it == names.end() ? other : it->second;
}

template <class T, size_t N>
const char* name_of(T value, const std::array<std::pair<const char*, T>, N>& names, const char* other)
{
    const auto it = std::ranges::find_if(names, [&](const auto& one) { return value == one.second; });
    return it == names.end() ? other : it->first;
}

constexpr std::array<std::pair<const char*, int>, 4> LEVELS = { { { "valley", 0 }, { "trail", 3 }, { "ridge", 4 }, { "summit", 5 } } };
constexpr std::array<std::pair<const char*, Deep>, 4> DEEPS = { { { "start", Deep::Start }, { "firmware", Deep::Firmware }, { "hardware", Deep::Hardware }, { "system", Deep::System } } };
constexpr std::array<std::pair<const char*, Risk>, 3> RISKS = { { { "brick", Risk::Brick }, { "security", Risk::Security }, { "crash", Risk::Crash } } };
constexpr std::array<std::pair<const char*, Upkeep>, 4> UPKEEPS = { { { "active", Upkeep::Active }, { "finished", Upkeep::Finished }, { "unmaintained", Upkeep::Unmaintained }, { "archived", Upkeep::Archived } } };
constexpr std::array<std::pair<const char*, Status>, 3> STATUSES = { { { "up-to-date", Status::UpToDate }, { "may-crash", Status::MayCrash }, { "not-verifiable", Status::NotVerifiable } } };

// The document, when it is one this version reads.
std::optional<json> document(const std::string& text, std::string* why)
{
    json doc;
    if (!json_util::parse(text, &doc) || !doc.is_object()) {
        *why = "not a JSON object";
        return std::nullopt;
    }
    int64_t schema = 0;
    if (!json_util::integer_at(doc, "schema", &schema) || schema < 1) {
        *why = "no schema";
        return std::nullopt;
    }
    if (schema > SCHEMA) {
        *why = "schema " + std::to_string(schema) + " is newer than this version reads";
        return std::nullopt;
    }
    return doc;
}

void firmware_of(const json& j, std::string* min, std::string* max)
{
    if (const json* range = object_at(j, "firmware")) {
        *min = text_at(*range, "min", 16);
        *max = text_at(*range, "max", 16);
    }
}

std::vector<Link> links_at(const json& j, const char* key)
{
    std::vector<Link> out;
    if (const json* list = array_at(j, key))
        for (const json& one : *list) {
            if (!one.is_object() || out.size() >= MAX_LINKS) continue;
            Link link{ string_at(one, "id"), text_at(one, "name"), https_at(one, "url"), string_at(one, "how") };
            if (!is_id(link.id)) link.id.clear();
            if (!link.id.empty() || !link.name.empty()) out.push_back(std::move(link));
        }
    return out;
}

// A path of the card as a source writes one.
bool card_path(const std::string& path)
{
    return path.size() <= 512 && save_archive::safe_name(path) && path.find_first_of("*?\"<>|") == std::string::npos &&
           std::ranges::none_of(path, [](unsigned char c) { return c < 0x20 || c == 0x7F; });
}

// A folder of it, with or without its last '/': "" is the root.
bool card_folder(const std::string& path)
{
    return path.empty() || card_path(path.ends_with('/') ? path.substr(0, path.size() - 1) : path);
}

Install install_at(const json& file)
{
    Install    out;
    const json* j = object_at(file, "install");
    if (!j) return out;
    const std::string how = string_at(*j, "how"), to = string_at(*j, "to");
    if (how == "file" && card_path(to)) {
        out.how = Install::How::File;
        out.to = to;
    } else if (how == "archive" && card_folder(to) && card_folder(string_at(*j, "from"))) {
        // A 7z is not read here: its page is opened instead
        if (!lower(string_at(file, "name")).ends_with(".zip")) return out;
        out.to = to;
        out.from = string_at(*j, "from");
        if (const json* take = array_at(*j, "take"))
            for (const json& one : *take) {
                if (!one.is_string() || !card_folder(one.get<std::string>()) || one.get<std::string>().empty()) return Install{};
                out.take.push_back(one.get<std::string>());
            }
        for (std::string* folder : { &out.to, &out.from })
            if (!folder->empty() && !folder->ends_with('/')) *folder += '/';
        out.how = Install::How::Archive;
    } else {
        klog::debug("sources", "install: how \"{}\" is not one this version does", how);
    }
    return out;
}

// The grade a source gives, else what its level is worth: under the first one, a level alone does not say.
int grade_at(const json& j)
{
    int64_t grade = 0;
    if (json_util::integer_at(j, "grade", &grade)) return grade >= 1 && grade <= BEST ? (int)grade : 0;
    return named(string_at(j, "level"), LEVELS, 0);
}

// The gravest first; none when the source works nothing out. An unlock is said apart, in the sources of before too.
std::optional<std::vector<Deep>> deep_at(const json& j)
{
    const json* list = array_at(j, "deep");
    if (!list) return json_util::flag_at(j, "unlocks") ? std::optional(std::vector{ Deep::Start }) : std::nullopt;
    std::vector<Deep> out;
    for (const json& one : *list)
        if (const Deep deep = one.is_string() ? named(one.get<std::string>(), DEEPS, Deep::Other) : Deep::Other; !std::ranges::contains(out, deep)) out.push_back(deep);
    std::ranges::sort(out);
    return out;
}
}   // namespace

bool is_id(const std::string& s)
{
    return !s.empty() && s.size() <= MAX_ID && s.front() != '-' && s.back() != '-' &&
           std::ranges::all_of(s, [](unsigned char c) { return std::islower(c) || std::isdigit(c) || c == '-'; });
}

const List* Source::list_of(const std::string& console) const
{
    const auto it = std::ranges::find(this->lists, console, &List::console);
    return it == this->lists.end() ? nullptr : &*it;
}

const File* Sheet::file_of(const std::string& console) const
{
    const auto it = std::ranges::find(this->files, console, &File::console);
    return it == this->files.end() ? nullptr : &*it;
}

bool Sheet::holds() const
{
    if (this->deep) return std::ranges::any_of(*this->deep, [](Deep one) { return one == Deep::Start || one == Deep::Firmware || one == Deep::Hardware; });
    return this->risks && std::ranges::contains(*this->risks, Risk::Brick, &RiskNote::kind);
}

// ---- Read

std::optional<Source> read_source(const std::string& text, std::string* why)
{
    const auto doc = document(text, why);
    if (!doc) return std::nullopt;
    Source s;
    s.id = text_at(*doc, "id");
    s.name = text_at(*doc, "name", 64);
    s.about = text_at(*doc, "about", LONG);
    s.home = https_at(*doc, "home");
    s.updated = text_at(*doc, "updated", 10);
    s.sheets = string_at(*doc, "sheets");
    s.texts = string_at(*doc, "texts");
    // Without both of its places it names one file for every language or console: as if not announced.
    if (const std::string all = string_at(*doc, "sheet_texts"); all.contains("{language}") && all.contains("{console}")) s.sheet_texts = all;
    s.pictures = string_at(*doc, "pictures");
    s.moved = https_at(*doc, "moved");
    if (const json* lists = array_at(*doc, "lists"))
        for (const json& one : *lists) {
            if (!one.is_object()) continue;
            List list{ string_at(one, "console"), string_at(one, "file"), digest_at(one, "sha256"), (size_t)size_at(one, "count") };
            if (!list.console.empty() && !list.file.empty()) s.lists.push_back(std::move(list));
        }
    if (const json* languages = array_at(*doc, "languages"))
        for (const json& one : *languages)
            if (one.is_string() && one.get<std::string>().size() <= 16 && card_path(one.get<std::string>())) s.languages.push_back(one.get<std::string>());
    if (s.id.empty() || s.name.empty() || !s.sheets.contains("{id}")) {
        *why = "its id, its name or the path of its homebrew is missing";
        return std::nullopt;
    }
    return s;
}

std::optional<std::vector<Row>> read_list(const std::string& text, const std::string& console, std::string* why)
{
    const auto doc = document(text, why);
    if (!doc) return std::nullopt;
    const json* apps = array_at(*doc, "apps");
    if (!apps || string_at(*doc, "console") != console) {
        *why = "not the list of this console";
        return std::nullopt;
    }
    std::vector<Row>      rows;
    std::set<std::string> seen;
    size_t                passed = 0;
    for (const json& one : *apps) {
        Row r;
        if (one.is_object()) {
            r.id = string_at(one, "id");
            r.name = text_at(one, "name", 80);
        }
        // Pulka has its own updates: a source never proposes one
        if (!is_id(r.id) || r.name.empty() || r.id == "pulka" || rows.size() >= MAX_ROWS || !seen.insert(r.id).second) {
            passed++;
            continue;
        }
        r.rev = string_at(one, "rev");
        r.summary = text_at(one, "summary", LONG);
        r.category = text_at(one, "category", 32);
        r.author = text_at(one, "author", 64);
        r.icon = string_at(one, "icon");
        r.version = text_at(one, "version", 40);
        r.date = text_at(one, "date", 10);
        r.sha256 = digest_at(one, "sha256");
        r.replaced_by = string_at(one, "replaced_by");
        firmware_of(one, &r.firmware_min, &r.firmware_max);
        r.grade = grade_at(one);
        const auto deep = deep_at(one);
        r.deep = deep && !deep->empty();
        r.upkeep = named(string_at(one, "upkeep"), UPKEEPS, Upkeep::Unknown);
        r.status = named(string_at(one, "status"), STATUSES, Status::Unsaid);
        r.size = size_at(one, "size");
        r.installs = json_util::flag_at(one, "installs");
        rows.push_back(std::move(r));
    }
    klog::debug("sources", "list of {}: {} homebrew, {} passed over", console, rows.size(), passed);
    return rows;
}

std::optional<Sheet> read_sheet(const std::string& text, const std::string& id, std::string* why)
{
    const auto doc = document(text, why);
    if (!doc) return std::nullopt;
    Sheet s;
    s.id = string_at(*doc, "id");
    s.name = text_at(*doc, "name", 80);
    if (s.id != id || s.name.empty()) {
        *why = "not the homebrew asked";
        return std::nullopt;
    }
    s.summary = text_at(*doc, "summary", LONG);
    s.category = text_at(*doc, "category", 32);
    s.needs = text_at(*doc, "needs", LONG);
    s.know = text_at(*doc, "know", LONG);
    s.docs = https_at(*doc, "docs");
    s.closed = json_util::flag_at(*doc, "closed");
    if (const json* owner = object_at(*doc, "owner")) s.author = text_at(*owner, "login", 64);
    if (const json* repository = object_at(*doc, "repository")) {
        s.repository_name = text_at(*repository, "name");
        s.repository_url = https_at(*repository, "url");
    }
    if (const json* files = array_at(*doc, "files"))
        for (const json& one : *files) {
            if (!one.is_object() || s.files.size() >= MAX_FILES) continue;
            File f;
            f.console = string_at(one, "console");
            f.version = text_at(one, "version", 40);
            f.date = text_at(one, "date", 10);
            f.page = https_at(one, "page");
            f.name = text_at(one, "name");
            f.url = https_at(one, "url");
            f.size = size_at(one, "size");
            f.sha256 = digest_at(one, "sha256");
            f.status = named(string_at(one, "status"), STATUSES, Status::Unsaid);
            firmware_of(one, &f.firmware_min, &f.firmware_max);
            // The four or none: without its size and fingerprint a file is not taken
            if (f.url.empty() || !f.size || f.sha256.empty()) f.url.clear();
            else f.install = install_at(one);
            if (!f.console.empty()) s.files.push_back(std::move(f));
        }
    if (const json* risks = array_at(*doc, "risks")) {
        s.risks.emplace();
        for (const json& one : *risks) {
            if (!one.is_object() || s.risks->size() >= MAX_LINKS) continue;
            RiskNote note{ named(string_at(one, "kind"), RISKS, Risk::Other), text_at(one, "what", LONG), text_at(one, "protect", LONG), https_at(one, "source"),
                           json_util::flag_at(one, "read") };
            if (!note.what.empty()) s.risks->push_back(std::move(note));
        }
        std::ranges::stable_sort(*s.risks, {}, &RiskNote::kind);
    }
    if (const json* features = array_at(*doc, "features"))
        for (const json& one : *features)
            if (one.is_string() && s.features.size() < MAX_LINKS) s.features.push_back(library::display_text(one.get<std::string>(), LONG));
    if (const json* controls = array_at(*doc, "controls"))
        for (const json& one : *controls)
            if (one.is_object() && s.controls.size() < MAX_LINKS) s.controls.emplace_back(text_at(one, "press"), text_at(one, "does", LONG));
    if (const json* pictures = object_at(*doc, "pictures")) {
        if (const json* icon = object_at(*pictures, "icon")) s.icon = string_at(*icon, "file");
        if (const json* shots = array_at(*pictures, "shots"))
            for (const json& one : *shots) {
                if (!one.is_object() || s.shots.size() >= MAX_FILES) continue;
                Shot shot{ string_at(one, "file"), string_at(one, "small") };
                if (shot.small.empty()) shot.small = shot.file;
                if (!shot.file.empty()) s.shots.push_back(std::move(shot));
            }
    }
    s.deep = deep_at(*doc);
    if (const json* touches = object_at(*doc, "touches"))
        if (const json* listens = object_at(*touches, "listens")) s.open_door = string_at(*listens, "how") == "open";
    if (const json* quality = object_at(*doc, "quality")) s.grade = grade_at(*quality);
    if (const json* upkeep = object_at(*doc, "upkeep")) s.upkeep = named(string_at(*upkeep, "state"), UPKEEPS, Upkeep::Unknown);
    if (const json* links = object_at(*doc, "links")) {
        if (const json* needs = array_at(*links, "needs"))
            for (const json& one : *needs) {
                if (!one.is_object() || s.needed.size() >= MAX_LINKS) continue;
                Need need;
                if (array_at(one, "any")) need.any = links_at(one, "any");
                else need.any = links_at(json{ { "one", json::array({ one }) } }, "one");
                if (!need.any.empty()) s.needed.push_back(std::move(need));
            }
        s.works_with = links_at(*links, "works_with");
        s.conflicts = links_at(*links, "conflicts");
        s.replacements = links_at(*links, "replacements");
        s.similar = links_at(*links, "similar");
        s.versions = links_at(*links, "versions");
    }
    klog::debug("sources", "sheet {}: {} file(s), {} risk(s), {} need(s), {} similar, {} replacement(s)", s.id, s.files.size(),
                s.risks ? (int)s.risks->size() : -1, s.needed.size(), s.similar.size(), s.replacements.size());
    return s;
}

Texts read_texts(const std::string& text)
{
    Texts       out;
    std::string why;
    const auto  doc = document(text, &why);
    if (!doc) return out;
    for (const char* key : { "summaries", "texts" })
        if (const json* all = object_at(*doc, key))
            for (const auto& [from, to] : all->items())
                if (to.is_string() && out.size() < MAX_TEXTS + MAX_ROWS) out[library::display_text(from, LONG)] = library::display_text(to.get<std::string>(), LONG);
    return out;
}

void translate(std::vector<Row>& rows, const Texts& summaries)
{
    for (Row& r : rows)
        if (const auto it = summaries.find(r.id); it != summaries.end() && !it->second.empty()) r.summary = it->second;
}

void translate(Sheet& s, const Texts& texts)
{
    const auto put = [&](std::string& text) {
        if (const auto it = texts.find(text); it != texts.end() && !it->second.empty()) text = it->second;
    };
    for (std::string* text : { &s.summary, &s.needs, &s.know }) put(*text);
    for (std::string& text : s.features) put(text);
    for (auto& [press, does] : s.controls) put(does);
    if (s.risks)
        for (RiskNote& note : *s.risks) {
            put(note.what);
            put(note.protect);
        }
}

// ---- Addresses

std::string address(const std::string& source_json, const std::string& path)
{
    return path.empty() ? std::string() : library::resolve(source_json, path);
}

namespace
{
std::string filled(std::string pattern, const std::string& what, const std::string& with)
{
    if (const size_t at = pattern.find(what); at != std::string::npos) pattern.replace(at, what.size(), with);
    return pattern;
}
}   // namespace

std::string sheet_path(const Source& source, const std::string& id)
{
    return filled(source.sheets, "{id}", id);
}

std::string text_path(const Source& source, const std::string& language, const std::string& file)
{
    if (source.texts.empty() || language.empty()) return "";
    return filled(filled(source.texts, "{language}", language), "{file}", file);
}

std::string sheet_texts_path(const Source& source, const std::string& language, const std::string& console)
{
    if (source.sheet_texts.empty() || language.empty() || console.empty()) return "";
    return filled(filled(source.sheet_texts, "{language}", language), "{console}", console);
}

std::string picture(const Source& source, const std::string& source_json, const std::string& file)
{
    if (file.empty()) return "";
    std::string folder = source.pictures;
    if (!folder.empty() && !folder.ends_with('/')) folder += '/';
    return address(source_json, file.starts_with("https://") ? file : folder + file);
}

std::string language_for(const Source& source, const std::string& locale)
{
    const std::string wanted = lower(locale), spoken = wanted.substr(0, wanted.find('-'));
    if (spoken == "en") return "";
    for (const std::string& want : { wanted, spoken })
        for (const std::string& one : source.languages)
            if (lower(one) == want) return one;
    // "es-ES" or "pt-PT" where the source has "es-419" alone: closer than English
    for (const std::string& one : source.languages)
        if (lower(one).starts_with(spoken + "-") && spoken != "zh") return one;
    return "";
}

std::string typed_address(const std::string& text)
{
    std::string url = text;
    std::erase_if(url, [](unsigned char c) { return std::isspace(c); });
    if (lower(url.substr(0, 8)) == "https://") url = "https://" + url.substr(8);
    else if (url.contains("://")) return "";
    else url = "https://" + url;
    url.resize(std::min(url.find('#'), url.size()));
    const std::string host = host_of(url);
    if (host.empty() || !host.contains('.') || url.contains('@') || url.size() > 512 ||
        std::ranges::any_of(url, [](unsigned char c) { return c <= 0x20 || c >= 0x7F; }))
        return "";
    if (!lower(url).ends_with(".json")) {
        if (!url.ends_with('/')) url += '/';
        url += "source.json";
    }
    return "https://" + lower(host) + url.substr(8 + host.size());
}

std::string host_of(const std::string& url)
{
    if (!url.starts_with("https://")) return "";
    return url.substr(8, url.find_first_of("/?#", 8) - 8);
}

// ---- One beside another

bool older(const std::string& a, const std::string& b)
{
    const auto numbers = [](const std::string& text) {
        std::vector<int> out;
        int              n = -1;
        for (const char c : text + ".")
            if (std::isdigit((unsigned char)c)) n = std::min(std::max(n, 0) * 10 + (c - '0'), 99999);
            else if (n >= 0) out.push_back(std::exchange(n, -1));
        // "21" is every 21.x: only what both say is compared
        return out;
    };
    auto x = numbers(a), y = numbers(b);
    x.resize(std::min(x.size(), y.size()));
    y.resize(x.size());
    return x < y;
}

bool better(const Row& a, const Row& b)
{
    const auto key = [](const Row& r) {
        const bool poor = r.ended() || r.status == Status::MayCrash;
        return std::tuple(poor, -r.grade, lower(r.name));
    };
    return key(a) < key(b);
}

std::vector<size_t> rows_of(const std::vector<Row>& rows, const std::vector<Link>& links, bool rated)
{
    std::vector<size_t> out;
    for (const Link& link : links) {
        const auto it = std::ranges::find(rows, link.id, &Row::id);
        if (link.id.empty() || it == rows.end()) continue;
        const size_t at = (size_t)(it - rows.begin());
        if (std::ranges::find(out, at) == out.end()) out.push_back(at);
    }
    if (rated) std::ranges::stable_sort(out, [&](size_t a, size_t b) { return better(rows[a], rows[b]); });
    return out;
}

std::vector<size_t> alike(const std::vector<Row>& rows, const std::string& id, size_t most)
{
    const auto          self = std::ranges::find(rows, id, &Row::id);
    std::vector<size_t> out;
    if (self == rows.end() || self->category.empty()) return out;
    for (size_t i = 0; i < rows.size(); i++)
        if (rows[i].category == self->category && rows[i].id != id) out.push_back(i);
    std::ranges::stable_sort(out, [&](size_t a, size_t b) { return better(rows[a], rows[b]); });
    if (out.size() > most) out.resize(most);
    return out;
}

std::vector<size_t> of_author(const std::vector<Row>& rows, const std::string& id)
{
    const auto          self = std::ranges::find(rows, id, &Row::id);
    std::vector<size_t> out;
    if (self == rows.end() || self->author.empty()) return out;
    for (size_t i = 0; i < rows.size(); i++)
        if (rows[i].id != id && lower(rows[i].author) == lower(self->author)) out.push_back(i);
    std::ranges::stable_sort(out, [&](size_t a, size_t b) { return better(rows[a], rows[b]); });
    return out;
}

// ---- On the SD card

bool may_place(const std::string& path)
{
    if (!path.starts_with('/') || !card_path(path.substr(1))) return false;
    const std::string p = lower(path);
    // A file at the root is a boot file more often than not
    if (p.find('/', 1) == std::string::npos) return false;
    for (const char* folder : { "/nintendo/", "/emummc/", "/bootloader/", "/config/pulka/", "/switch/pulka/" })
        if (p.starts_with(folder)) return false;
    if (p == "/switch/pulka.nro") return false;
    if (!p.starts_with("/atmosphere/")) return true;
    // Of Atmosphère, what a module or a theme is made of; never its core, its settings, nor what patches
    // the checks of a signature
    for (const char* folder : { "/atmosphere/exefs_patches/es_patches", "/atmosphere/exefs_patches/nfim", "/atmosphere/exefs_patches/nim", "/atmosphere/contents/420000000000000b/" })
        if (p.starts_with(folder)) return false;
    for (const char* folder : { "/atmosphere/contents/", "/atmosphere/hbl_html/", "/atmosphere/exefs_patches/", "/atmosphere/kips/" })
        if (p.starts_with(folder)) return true;
    return false;
}

bool asks(const std::string& path)
{
    return !path.starts_with("/switch/") && !path.starts_with("/config/");
}

bool wants_restart(const std::string& path)
{
    return lower(path).starts_with("/atmosphere/");
}

std::map<std::string, std::string> places(const Install& install, const std::vector<std::string>& names, std::string* why)
{
    std::map<std::string, std::string> out;
    std::set<std::string>              taken;
    for (const std::string& name : names) {
        if (!name.starts_with(install.from) || name.size() == install.from.size()) continue;
        const std::string rest = name.substr(install.from.size());
        if (!install.take.empty() && std::ranges::none_of(install.take, [&](const std::string& one) {
                return rest == one || (rest.starts_with(one) && (one.ends_with('/') || rest[one.size()] == '/'));
            }))
            continue;
        const std::string to = "/" + install.to + rest;
        if (!may_place(to)) {
            *why = "it would write " + to;
            return {};
        }
        // The card does not tell capitals apart
        if (!taken.insert(lower(to)).second) {
            *why = "two of its files go to " + to;
            return {};
        }
        out[name] = to;
    }
    if (out.empty()) *why = "the archive has nothing where its source says";
    return out;
}

const char* word(Deep deep) { return name_of(deep, DEEPS, "other"); }
const char* word(Upkeep upkeep) { return name_of(upkeep, UPKEEPS, "unknown"); }
const char* word(Status status) { return name_of(status, STATUSES, "unsaid"); }

}   // namespace open_source
