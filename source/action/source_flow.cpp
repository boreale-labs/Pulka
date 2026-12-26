// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/source_flow.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <sys/stat.h>
#include <thread>

#include <aurore.hpp>
#include <aurore/cadran/ui/live_prefs.hpp>

#include "action/homebrew_console.hpp"
#include "action/homebrew_flow.hpp"
#include "action/insights_index.hpp"
#include "action/library_flow.hpp"
#include "homebrew/on_card.hpp"
#include "saves/archive.hpp"
#include "ui/ui.hpp"
#include "util/http.hpp"
#include "util/http_cache.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/sha256.hpp"

using namespace aurore::literals;
using open_source::Row;
using open_source::Sheet;

namespace source_flow
{

namespace
{
constexpr long   DAY = 24 * 3600;
constexpr size_t MOST_NEEDED = 8;

homebrew::Sources                 s_sources;
bool                              s_sources_read = false, s_loading = false;
std::map<std::string, Data>       s_read;       // by address
std::map<std::string, std::string> s_failed;
std::vector<std::function<void()>> s_waiting;
std::vector<homebrew::Program>    s_programs;   // on the SD card, as last looked at
std::map<std::string, std::string> s_digests;   // theirs, by path: the ones asked
std::map<std::string, std::map<std::string, homebrew::ByHand>> s_by_hand;   // by address, then id
std::map<int, std::function<void()>> s_listeners;
int                               s_next = 0;

void changed()
{
    const auto told = s_listeners;   // one may stop listening
    for (const auto& [id, fn] : told)
        if (s_listeners.contains(id)) fn();
}

std::string sources_file() { return paths::data_dir() + "/sources.json"; }

std::string sha_of(const std::string& bytes)
{
    Sha256 h;
    h.update(bytes);
    return h.hex();
}

std::string file_sha(const std::string& path)
{
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return "";
    Sha256               h;
    std::vector<uint8_t> buf(64 * 1024);
    size_t               n;
    while ((n = std::fread(buf.data(), 1, buf.size(), f)) > 0) h.update(std::span<const uint8_t>(buf.data(), n));
    std::fclose(f);
    return h.hex();
}

// Where a source's files are kept.
std::string folder(const std::string& address) { return homebrew::copies_dir(paths::cache_dir(), address); }

std::string kept_file(const std::string& path)
{
    std::string text;
    return paths::read_file(path, text) ? text : std::string();
}

void keep(const std::string& path, const std::string& text)
{
    if (!paths::ensure_dir(path.substr(0, path.rfind('/'))) || !paths::atomic_write(path, text)) klog::warn("sources", "a copy could not be kept on the SD card");
}

std::string flat(std::string path)
{
    std::ranges::replace(path, '/', '_');
    return path;
}

struct Got
{
    std::string text, why;
    bool        ok() const { return this->why.empty(); }
};
Got fetch(const std::string& url, size_t most)
{
    const auto t0 = std::chrono::steady_clock::now();
    if (!url.starts_with("https://")) return { "", "not an https address" };
    const auto reply = http::get(url, most, 20);
    klog::debug("sources", "{}: {} in {} ms", url, reply ? std::to_string(reply->body.size()) + " bytes" : reply.error().error,
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    if (!reply) return { "", reply.error().error };
    if (reply->status != 200) return { "", "HTTP " + std::to_string(reply->status) };
    return { reply->body, "" };
}

// A translated file, "" when the source has none: English then.
std::string texts_of(const std::string& address, const open_source::Source& source, const std::string& language, const std::string& file, bool again)
{
    const std::string path = open_source::text_path(source, language, file);
    if (path.empty()) return "";
    const std::string at = folder(address) + "/" + flat(path);
    std::string       text = kept_file(at);
    if (!text.empty() && !again) return text;
    if (Got got = fetch(open_source::address(address, path), open_source::LIST_MOST); got.ok()) {
        text = std::move(got.text);
        keep(at, text);
    }
    return text;
}

// A console's texts as read from its one file, and the list they were read beside.
struct Words
{
    std::string                              of;
    std::shared_ptr<const open_source::Texts> texts;
};
std::mutex                   s_words_lock;
std::map<std::string, Words> s_words;   // by address: the language and console shown

// The files of texts kept one a homebrew, by a version from before a console's came in one file.
// Goes once Bivouac has stopped publishing them and consoles have had the time to open a homebrew:
// with Pulka 1.0.0.
void forget_each(const std::string& at, const open_source::Source& source)
{
    std::vector<std::string> starts;
    std::set<std::string>    ours;   // what is still read: never those, whatever the source's paths
    for (const std::string& language : source.languages) {
        const std::string one = flat(open_source::text_path(source, language, open_source::sheet_path(source, "")));
        if (const size_t dot = one.rfind(".json"); dot != std::string::npos && dot > 0) starts.push_back(one.substr(0, dot));
        ours.insert(flat(open_source::sheet_texts_path(source, language, console())));
        ours.insert(flat(open_source::text_path(source, language, console() + ".json")));
        if (const open_source::List* list = source.list_of(console())) ours.insert(flat(open_source::text_path(source, language, list->file)));
    }
    size_t gone = 0;
    for (const std::string& name : paths::list_files(at, ".json"))
        if (!ours.contains(name) && std::ranges::any_of(starts, [&](const std::string& start) { return name.starts_with(start); }) && std::remove((at + "/" + name).c_str()) == 0)
            gone++;
    if (gone) klog::info("sources", "{}: {} file(s) of texts from before a console's came in one are removed", source.name, gone);
}

// The texts of all this console's homebrew, on a worker thread: nullptr when the source has a file for
// each homebrew instead. Read from the source once for a list, parsed once for a session; the next to
// ask waits for the first instead of reading it too. Empty when it could not be read: English then.
std::shared_ptr<const open_source::Texts> sheet_words(const Read& from, const std::string& language)
{
    const std::string path = open_source::sheet_texts_path(from.source, language, console());
    if (path.empty()) return nullptr;
    const open_source::List* list = from.source.list_of(console());
    const std::string        of = path + "\n" + (list && !list->sha256.empty() ? list->sha256 : from.source.updated);
    const std::lock_guard    lock(s_words_lock);
    if (const auto it = s_words.find(from.address); it != s_words.end() && it->second.of == of) return it->second.texts;
    const auto        t0 = std::chrono::steady_clock::now();
    const std::string at = folder(from.address) + "/" + flat(path), beside = at + ".of";
    // The one kept, and whether it is this list's: when not, or not read, it serves until the next is.
    auto       texts = std::make_shared<open_source::Texts>(open_source::read_texts(kept_file(at)));
    const bool same = !texts->empty() && kept_file(beside) == of;
    if (!same) {
        std::string failed;
        if (Got got = fetch(open_source::address(from.address, path), open_source::LIST_MOST); !got.ok()) {
            failed = got.why;
        } else if (auto read = open_source::read_texts(got.text); read.empty()) {
            failed = "no text in it";
        } else {
            *texts = std::move(read);
            keep(at, got.text);
            keep(beside, of);
            forget_each(folder(from.address), from.source);
        }
        if (!failed.empty())
            klog::warn("sources", "{}: {} not read: {}{}", from.source.name, path, failed, texts->empty() ? ", its homebrew are in English" : ", the last one is kept");
    }
    klog::debug("sources", "{}: {} text(s) of {} {} in {} ms", from.source.name, texts->size(), path, same ? "kept" : "read",
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    s_words[from.address] = { of, texts };
    return texts;
}

std::shared_ptr<Read> parse(const std::string& address, const std::string& source_text, const std::string& list_text, const std::string& texts, std::string* why)
{
    auto source = open_source::read_source(source_text, why);
    if (!source) return nullptr;
    auto out = std::make_shared<Read>();
    out->address = address;
    out->source = std::move(*source);
    if (list_text.empty()) return out;   // nothing for this console
    auto rows = open_source::read_list(list_text, console(), why);
    if (!rows) return nullptr;
    out->rows = std::move(*rows);
    if (!texts.empty()) open_source::translate(out->rows, open_source::read_texts(texts));
    return out;
}

// One source, on a worker thread: nullptr and why when nothing of it can be shown.
std::shared_ptr<Read> read_one(const std::string& address, const std::string& locale, bool fresh, std::string* why)
{
    const std::string at = folder(address), source_file = at + "/source.json", list_file = at + "/" + console() + ".json";
    const std::string old_source = kept_file(source_file), old_list = kept_file(list_file);
    const auto        old = old_source.empty() ? std::nullopt : open_source::read_source(old_source, why);
    const auto        kept = [&](const std::string& failed) -> std::shared_ptr<Read> {
        std::string           unread;
        std::shared_ptr<Read> out;
        if (old) out = parse(address, old_source, old->list_of(console()) ? old_list : "", texts_of(address, *old, open_source::language_for(*old, locale), console() + ".json", false), &unread);
        if (out && !failed.empty()) {
            out->kept = true;
            out->why = failed;
            klog::warn("sources", "{}: {}, the last one read is kept", address, failed);
        }
        if (!out) *why = failed.empty() ? unread : failed;
        return out;
    };
    const long age = old ? insights_index::age(source_file) : -1;
    if (!fresh && age >= 0 && age < DAY && (!old->list_of(console()) || !old_list.empty()))
        if (auto out = kept("")) {
            klog::debug("sources", "{}: read {} min ago, {} homebrew", address, age / 60, out->rows.size());
            return out;
        }

    bool       same = false;
    const auto reply = http_cache::get(address, open_source::SOURCE_MOST, 20, {}, &same);
    if (!reply) return kept(reply.error().error);
    if (reply->status != 200) return kept("HTTP " + std::to_string(reply->status));
    std::string unread;
    const auto  source = open_source::read_source(reply->body, &unread);
    if (!source) return kept(unread);
    const open_source::List* list = source->list_of(console());
    std::string              text;
    bool                     again = !old || old->updated != source->updated;
    if (list) {
        text = old_list;
        if (text.empty() || list->sha256.empty() || sha_of(text) != list->sha256) {
            Got got = fetch(open_source::address(address, list->file), open_source::LIST_MOST);
            if (!got.ok()) return kept(got.why);
            if (!list->sha256.empty() && sha_of(got.text) != list->sha256) return kept("its list is not the one it announces");
            text = std::move(got.text);
            again = true;
        }
    }
    const std::string language = open_source::language_for(*source, locale);
    auto out = parse(address, reply->body, text, list ? texts_of(address, *source, language, list->file, again) : "", &unread);
    if (!out) return kept(unread);
    // The texts are kept under the list's own name; kept() looks for it by the console's
    if (list && !language.empty()) {
        const std::string named = at + "/" + flat(open_source::text_path(*source, language, list->file)), ours = at + "/" + flat(open_source::text_path(*source, language, console() + ".json"));
        if (named != ours && again) keep(ours, kept_file(named));
    }
    if (list && text != old_list) keep(list_file, text);
    keep(source_file, reply->body);   // last, and each time: its age is the read's
    klog::info("sources", "{}: {} homebrew read, {}", out->source.name, out->rows.size(), same ? "not changed since" : "new");
    return out;
}

std::vector<homebrew::Program> look_at_card()
{
    std::vector<homebrew::Program> out;
    const std::string              root = paths::sd_root();
    for (homebrew::OnCard& one : homebrew::on_card(root)) {
        struct stat st {};
        if (::stat((root + "/" + one.path).c_str(), &st) == 0) out.push_back({ "/" + one.path, std::move(one.name), std::move(one.version), (uint64_t)st.st_size });
    }
    return out;
}

bool owned(const std::string& path)
{
    for (const auto& [key, record] : homebrew_flow::book().all())
        if (std::ranges::contains(record.files, path)) return true;
    return false;
}

void match_card()
{
    s_by_hand.clear();
    // A file is hashed when a row has its size: on the read's worker, before (see load())
    for (const auto& [address, data] : s_read)
        s_by_hand[address] = homebrew::by_hand(data->rows, s_programs,
                                               [](const std::string& path) {
                                                   const auto it = s_digests.find(path);
                                                   return it == s_digests.end() ? std::string() : it->second;
                                               },
                                               owned);
}

void read_sources()
{
    if (s_sources_read) return;
    s_sources_read = true;
    s_sources.load(sources_file());
}

void save_sources()
{
    std::string why;
    if (!s_sources.save(sources_file(), &why)) ui::error("pulka/sources/not_saved"_i18n, why);
}

// `show(answer)` on the UI thread, waited for here; `other` when the app quits.
int asked(const std::function<void(std::shared_ptr<std::atomic<int>>)>& show, int other)
{
    auto answer = std::make_shared<std::atomic<int>>(-1);
    aurore::sync([show, answer]() { show(answer); });
    while (*answer < 0 && !ui::quitting()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return *answer < 0 ? other : answer->load();
}
}   // namespace

std::string console()
{
    return homebrew_console::here() == homebrew::Console::Switch2 ? "switch2" : "switch";
}

const homebrew::Sources& sources()
{
    read_sources();
    return s_sources;
}

std::vector<Data> read()
{
    std::vector<Data> out;
    for (const homebrew::Source& s : sources().all())
        if (const auto it = s_read.find(s.address); s.on && it != s_read.end()) out.push_back(it->second);
    return out;
}

Data read_of(const std::string& address)
{
    const auto it = s_read.find(address);
    return it == s_read.end() ? nullptr : it->second;
}

std::string failure(const std::string& address)
{
    const auto it = s_failed.find(address);
    return it == s_failed.end() ? std::string() : it->second;
}

bool loading() { return s_loading; }

void load(bool fresh, std::function<void()> done)
{
    if (done) s_waiting.push_back(std::move(done));
    if (s_loading) return;
    s_loading = true;
    std::vector<std::string> addresses;
    for (const homebrew::Source& s : sources().all())
        if (s.on) addresses.push_back(s.address);
    klog::info("sources", "{} source(s) to read{}", addresses.size(), fresh ? ", asked again" : "");
    ui::in_background("homebrew sources", [addresses, fresh, locale = live_prefs::locale(), digests = s_digests]() mutable {
        std::map<std::string, Data>        got;
        std::map<std::string, std::string> failed;
        for (const std::string& address : addresses) {
            std::string why;
            if (Data one = read_one(address, locale, fresh, &why)) got[address] = std::move(one);
            else failed[address] = why;
        }
        auto programs = look_at_card();
        // The fingerprints match_card() asks for, read here: a program may weigh a hundred megabytes
        std::set<uint64_t> sizes;
        for (const auto& [address, data] : got)
            for (const Row& r : data->rows)
                if (r.size) sizes.insert(r.size);
        for (const homebrew::Program& p : programs)
            if (sizes.contains(p.size) && !digests.contains(p.path)) digests[p.path] = file_sha(paths::sd_root() + p.path);
        aurore::sync([addresses, got, failed, programs = std::move(programs), digests = std::move(digests)]() {
            s_loading = false;
            for (const std::string& address : addresses) {
                s_failed.erase(address);
                if (const auto it = got.find(address); it != got.end()) s_read[address] = it->second;
                else if (const auto no = failed.find(address); no != failed.end()) {
                    s_failed[address] = no->second;
                    klog::warn("sources", "{} not read: {}", address, no->second);
                }
            }
            s_programs = programs;
            s_digests = digests;
            bool renamed = false;
            for (const auto& [address, data] : got) renamed |= s_sources.named(address, data->source.id, data->source.name);
            std::string why;
            if (renamed && !s_sources.newer()) (void)s_sources.save(sources_file(), &why);
            match_card();
            auto waiting = std::move(s_waiting);
            s_waiting.clear();
            for (const auto& fn : waiting) fn();
            changed();
            homebrew_flow::tell_changed();
        });
    });
}

void preload()
{
    const auto& all = homebrew_flow::book().all();
    if (std::ranges::any_of(all, [](const auto& one) { return !one.second.source.empty(); })) load(false, nullptr);
    else klog::debug("sources", "nothing installed from a source: not read at start");
}

// ---- The list of them

void look(const std::string& typed, const std::function<void(std::string, std::optional<open_source::Source>, std::string)>& done)
{
    const std::string address = open_source::typed_address(typed);
    if (address.empty()) return done("", std::nullopt, "pulka/sources/bad_address"_i18n);
    if (sources().find(address)) return done("", std::nullopt, "pulka/sources/there_already"_i18n);
    klog::info("sources", "a source to add: {}", open_source::host_of(address));
    ui::in_background("homebrew source", [address, done]() {
        const Got   got = fetch(address, open_source::SOURCE_MOST);
        std::string why = got.why;
        auto        source = got.ok() ? open_source::read_source(got.text, &why) : std::nullopt;
        aurore::sync([address, source, why, done, http = !got.ok()]() {
            if (!source) klog::warn("sources", "not a source: {}", why);
            done(address, source, source ? "" : http ? library_flow::reason_text(why) : "pulka/sources/not_a_source"_i18n);
        });
    });
}

void add(const std::string& address, const open_source::Source& source)
{
    read_sources();
    if (!s_sources.add({ address, source.id, source.name })) return ui::info(aurore::getStr("pulka/sources/too_many", homebrew::Sources::MOST));
    klog::info("sources", "added: {} ({})", source.name, open_source::host_of(address));
    save_sources();
    load(false, nullptr);
    changed();
}

void remove(const std::string& address)
{
    read_sources();
    if (!s_sources.remove(address)) return;
    klog::info("sources", "removed: {}", open_source::host_of(address));
    s_read.erase(address);
    s_failed.erase(address);
    s_by_hand.erase(address);
    save_sources();
    std::string why;
    (void)save_archive::clear_dir(folder(address), &why);
    ::rmdir(folder(address).c_str());
    changed();
    homebrew_flow::tell_changed();
}

void turn(const std::string& address, bool on)
{
    read_sources();
    klog::info("sources", "{} turned {}", open_source::host_of(address), on ? "on" : "off");
    s_sources.turn(address, on);
    save_sources();
    if (on && !s_read.contains(address)) load(false, nullptr);
    changed();
    homebrew_flow::tell_changed();
}

void follow(const std::string& address)
{
    const Data data = read_of(address);
    if (!data || !s_sources.move(address, data->source.moved)) return;
    klog::info("sources", "{} followed to {}", open_source::host_of(address), open_source::host_of(data->source.moved));
    homebrew_flow::source_moved(address, data->source.moved);
    s_read.erase(address);
    save_sources();
    load(true, nullptr);
    changed();
}

// ---- One homebrew

namespace
{
// On a worker thread.
std::optional<Sheet> read_sheet(const Data& from, const std::string& id, const std::string& rev, const std::string& locale, std::string* why)
{
    const std::string path = open_source::sheet_path(from->source, id), at = folder(from->address) + "/app/" + id + ".json";
    std::string       text = kept_file(at);
    const bool        same = !text.empty() && !rev.empty() && sha_of(text).starts_with(rev);
    std::string       failed;
    if (!same) {
        Got got = fetch(open_source::address(from->address, path), open_source::SHEET_MOST);
        if (got.ok()) {
            std::string unread;
            if (open_source::read_sheet(got.text, id, &unread)) {
                text = std::move(got.text);
                keep(at, text);
            } else {
                failed = unread;
            }
        } else {
            failed = got.why;
        }
        if (!failed.empty()) klog::warn("sources", "{}: its sheet not read: {}{}", id, failed, text.empty() ? "" : ", the last one is kept");
    }
    auto sheet = text.empty() ? std::nullopt : open_source::read_sheet(text, id, &failed);
    if (!sheet) {
        *why = failed;
        return std::nullopt;
    }
    const std::string language = open_source::language_for(from->source, locale);
    if (const auto all = sheet_words(*from, language))
        open_source::translate(*sheet, *all);
    else if (const std::string words = texts_of(from->address, from->source, language, path, !same); !words.empty())   // a file for each homebrew
        open_source::translate(*sheet, open_source::read_texts(words));
    return sheet;
}

const Row* row_of(const Data& from, const std::string& id)
{
    const auto it = std::ranges::find(from->rows, id, &Row::id);
    return it == from->rows.end() ? nullptr : &*it;
}
}   // namespace

void sheet(const Data& from, const std::string& id, const std::function<void(std::optional<Sheet>, std::string)>& done)
{
    const Row* row = row_of(from, id);
    ui::in_background("homebrew sheet", [from, id, done, rev = row ? row->rev : "", locale = live_prefs::locale()]() {
        std::string why;
        auto        got = read_sheet(from, id, rev, locale, &why);
        aurore::sync([got, why, done]() { done(got, why); });
    });
}

Standing standing(const Data& from, const Row& row)
{
    if (const homebrew::Record* r = homebrew_flow::book().find(homebrew::key_of(from->address, row.id)))
        return r->pending || (!row.sha256.empty() && row.sha256 != r->sha256) ? Standing::Update : Standing::Installed;
    return by_hand(from, row.id) ? Standing::ByHand : Standing::New;
}

const homebrew::ByHand* by_hand(const Data& from, const std::string& id)
{
    const auto all = s_by_hand.find(from->address);
    if (all == s_by_hand.end()) return nullptr;
    const auto it = all->second.find(id);
    return it == all->second.end() ? nullptr : &it->second;
}

void adopt(const Data& from, const Row& row)
{
    const homebrew::ByHand* there = by_hand(from, row.id);
    if (!there || !there->same) return;
    homebrew::Record record;
    record.id = row.id;
    record.name = row.name;
    record.version = row.version;
    record.platform = console();
    record.source = from->address;
    record.sha256 = row.sha256;
    record.date = row.date;
    record.files = { there->path };
    klog::info("sources", "{} was on the SD card already: followed from now on", row.id);
    homebrew_flow::placed(record);
    match_card();
    changed();
}

std::vector<Pending> updates()
{
    std::vector<Pending> out;
    for (const Data& data : read())
        for (const Row& row : data->rows)
            if (standing(data, row) == Standing::Update) out.push_back({ data, row });
    return out;
}

std::vector<homebrew::Record> strays()
{
    std::vector<homebrew::Record> out;
    if (s_loading) return out;
    const std::vector<Data> all = read();
    for (const auto& [key, record] : homebrew_flow::book().all()) {
        if (record.source.empty()) continue;
        const auto it = std::ranges::find_if(all, [&](const Data& data) { return data->address == record.source; });
        if (it == all.end() ? failure(record.source).empty() : !row_of(*it, record.id)) out.push_back(record);
    }
    return out;
}

void needs(const Data& from, const Sheet& sheet, const std::function<void(Needs)>& done)
{
    // What is there, or put there by hand, is not asked again
    std::set<std::string> there;
    for (const Row& row : from->rows)
        if (standing(from, row) != Standing::New) there.insert(row.id);
    // The names of the programs on the card, for a need the source does not carry
    ui::in_background("homebrew needs", [from, sheet, there, done, locale = live_prefs::locale()]() {
        Needs                                                          out;
        std::set<std::string>                                          seen{ sheet.id };
        const std::function<void(const Sheet&)>                        walk = [&](const Sheet& of) {
            for (const open_source::Need& need : of.needed) {
                if (std::ranges::any_of(need.any, [&](const open_source::Link& l) { return there.contains(l.id) || seen.contains(l.id); })) continue;
                const Row* best = nullptr;
                for (const size_t i : open_source::rows_of(from->rows, need.any, true))
                    if (from->rows[i].installs && !best) best = &from->rows[i];
                std::string why;
                auto        theirs = best && out.get.size() < MOST_NEEDED ? read_sheet(from, best->id, best->rev, locale, &why) : std::nullopt;
                if (!theirs || !theirs->file_of(console()) || !theirs->file_of(console())->installs()) {
                    out.by_hand.push_back(need.any.front());
                    continue;
                }
                seen.insert(best->id);
                walk(*theirs);   // what it needs itself goes first
                out.get.push_back({ *best, std::move(*theirs) });
            }
        };
        walk(sheet);
        klog::debug("sources", "{} needs {} homebrew more, {} to get by hand", sheet.id, out.get.size(), out.by_hand.size());
        aurore::sync([out, done]() { done(out); });
    });
}

// ---- Installing

void install(const Data& from, const Sheet& sheet, const std::string& replaces, const std::shared_ptr<std::atomic<bool>>& cancel, const Progress& progress,
             const std::function<void(Outcome)>& done)
{
    const open_source::File* listed = sheet.file_of(console());
    if (!listed || !listed->installs() || !homebrew_flow::take_turn()) {
        klog::warn("sources", "install of {} refused: nothing to install, or another one is under way", sheet.id);
        Outcome out;
        out.why = "pulka/homebrew/busy"_i18n;
        return done(out);
    }
    const homebrew::Record*         old = homebrew_flow::book().find(homebrew::key_of(from->address, sheet.id));
    std::optional<homebrew::Record> before = old ? std::optional(*old) : std::nullopt;
    if (!before && !replaces.empty()) {
        before.emplace();
        before->files = { replaces };
    }
    klog::info("sources", "install of {} {} from {}: {} byte(s), {}", sheet.id, listed->version, open_source::host_of(listed->url), listed->size,
               old ? "an update" : replaces.empty() ? "new" : "in place of one put there by hand");
    const homebrew::Console here = homebrew_console::here();
    ui::in_background("homebrew source install", [from, sheet, file = *listed, before, here, cancel, progress, done, locale = live_prefs::locale()]() {
        const auto        t0 = std::chrono::steady_clock::now();
        const std::string package = homebrew_flow::package_path();
        Outcome           out;
        std::remove(package.c_str());
        // Said once a percent: the screen draws no more
        uint64_t   last = 0;
        const auto got = http::download(file.url, package, (size_t)file.size, 1800,
                                        [&](uint64_t have, uint64_t) {
                                            if (have - last < file.size / 100 && have != file.size) return;
                                            last = have;
                                            aurore::sync([progress, have, all = file.size]() { progress(have, all); });
                                        },
                                        0, cancel.get());
        homebrew::Record record;
        if (cancel && *cancel) {
            out.declined = true;
            klog::info("sources", "install of {} stopped by the user", sheet.id);
        } else if (!got) {
            out.why = got.error().error;
            klog::warn("sources", "{}: not downloaded: {}", sheet.id, out.why);
        } else {
            std::string why;
            auto        plan = homebrew::plan_of(file, sheet.id, from->address, package, paths::sd_root(), before ? &*before : nullptr, &why);
            if (!plan) out.why = why;
            else {
                plan->record.name = sheet.name;
                const auto consent = [&](const std::vector<std::string>& paths_asked) {
                    // A button was held for it already, which said that it may block the console: not asked twice
                    if (sheet.holds()) {
                        klog::info("sources", "{} writes in {} place(s) the console starts from: agreed to by holding", sheet.id, paths_asked.size());
                        return true;
                    }
                    return asked([&](const std::shared_ptr<std::atomic<int>>& answer) {
                        // A module's folder says as much as each of its files
                        std::string body = aurore::getStr("pulka/homebrew/consent_body", sheet.name);
                        for (size_t i = 0; i < paths_asked.size(); i++) {
                            if (i == 6 && paths_asked.size() > 7) {
                                body += "\n" + aurore::getStr("pulka/sources/more_paths", paths_asked.size() - i);
                                break;
                            }
                            body += "\n" + paths_asked[i];
                        }
                        ui::confirm(body, "pulka/homebrew/consent_yes"_i18n, [answer]() { *answer = 1; }, [answer]() { *answer = 0; });
                    }, 0) == 1;
                };
                const auto suits = [&](const std::vector<homebrew::Built>& programs) {
                    const homebrew::Built best = homebrew::best_of(programs, here);
                    const homebrew::Fit   fit = homebrew::fit(best, here);
                    return fit == homebrew::Fit::Ok || fit == homebrew::Fit::Unsaid || homebrew_console::ask(sheet.name, best, here) == homebrew_console::Answer::Anyway;
                };
                const auto written = homebrew::install(*plan, package, paths::sd_root(), homebrew_flow::staging_path(), before ? &*before : nullptr, consent,
                                                       homebrew_flow::note_pending, suits);
                out.ok = written.ok;
                out.declined = written.declined;
                if (!written.declined) out.why = written.why;
                record = written.record;
                out.restart = std::ranges::any_of(record.files, open_source::wants_restart);
            }
            // Not the file the source announced: its author changed it, or the source has a newer one
            if (!plan && why == homebrew::NOT_ANNOUNCED) {
                std::string unread;
                const Got   now = fetch(open_source::address(from->address, open_source::sheet_path(from->source, sheet.id)), open_source::SHEET_MOST);
                const auto  again = now.ok() ? open_source::read_sheet(now.text, sheet.id, &unread) : std::nullopt;
                const auto* theirs = again ? again->file_of(console()) : nullptr;
                out.changed = theirs && theirs->sha256 != file.sha256;
                klog::warn("sources", "{}: the file is not the one its source announces ({})", sheet.id, out.changed ? "the source has another by now" : "the source says the same");
            }
        }
        std::remove(package.c_str());
        klog::debug("sources", "install of {}: {} in {} ms", sheet.id, out.ok ? "done" : out.declined ? "declined" : out.why,
                    std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        auto programs = out.ok ? look_at_card() : std::vector<homebrew::Program>();
        aurore::sync([out, record, programs, done, locale]() {
            homebrew_flow::end_turn();
            if (out.ok) {
                klog::info("sources", "{} {} installed: {} file(s){}", record.id, record.version, record.files.size(), out.restart ? ", there after a restart" : "");
                homebrew_flow::placed(record);
                s_programs = programs;
                for (const std::string& path : record.files) s_digests.erase(path);
                match_card();
            } else if (!out.declined) {
                klog::error("sources", "not installed: {}", out.why);
            }
            if (out.changed) load(true, nullptr);
            done(out);
            changed();
        });
    });
}

std::string uninstall(const std::string& key)
{
    const homebrew::Record* record = homebrew_flow::book().find(key);
    const auto              files = record ? record->files : std::vector<std::string>();
    const std::string       why = homebrew_flow::remove(key);
    std::erase_if(s_programs, [&](const homebrew::Program& p) { return std::ranges::contains(files, p.path); });
    match_card();
    changed();
    return why;
}

std::string picture(const Data& from, const std::string& file)
{
    return open_source::picture(from->source, from->address, file);
}

int listen(std::function<void()> fn)
{
    s_listeners[++s_next] = std::move(fn);
    return s_next;
}

void unlisten(int id) { s_listeners.erase(id); }

}   // namespace source_flow
