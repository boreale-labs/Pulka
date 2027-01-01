// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/download_sources.hpp"

#include <algorithm>
#include <cstring>
#include <ctime>
#include <map>
#include <optional>
#include <utility>

#include "download/recovery.hpp"
#include "lantern_app/file_sink.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_app/line_watch.hpp"
#include "lantern_app/package.hpp"
#include "lantern_kit/maintenance.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "lantern_kit/session.hpp"
#include "util/klog.hpp"

namespace download_sources
{
namespace
{
double seconds_now()
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool is_set(const std::atomic<bool>* stop) { return stop && stop->load(); }

// A server that brought nothing more beside another one is not tried beside it again for an hour, as long as Pulka runs.
constexpr double                            NO_FASTER_FOR = 3600;
std::mutex                                  s_no_faster_lock;
std::map<std::pair<std::string, std::string>, double> s_no_faster;   // until when, by the uid of the two of them

// One beside another is of no use silent, and nothing waits for it.
constexpr std::chrono::seconds              PATIENCE{10};

std::string uid_of(const std::vector<lantern_kit::Server>& servers, const std::string& id)
{
    const lantern_kit::Server* s = lantern_kit::find_server(servers, id);
    return s ? s->uid : "";
}

// Without a list of its chunks a file is only known to be right whole: a small one is had so, in memory.
constexpr uint64_t WHOLE_MOST = 16u << 20;

class WholeSink final : public lantern::DownloadSink
{
  public:
    explicit WholeSink(std::vector<uint8_t>& o) : out(o) {}
    lantern::Result<void> write(std::span<const std::byte> bytes) override
    {
        const auto* from = reinterpret_cast<const uint8_t*>(bytes.data());
        out.insert(out.end(), from, from + bytes.size());
        return {};
    }
    lantern::Result<void> restart() override
    {
        out.clear();
        return {};
    }

  private:
    std::vector<uint8_t>& out;
};

class MemorySource final : public install::Source
{
  public:
    explicit MemorySource(std::vector<uint8_t> b) : bytes(std::move(b)) {}
    uint64_t      size() const override { return bytes.size(); }
    install::Done read(uint64_t offset, uint8_t* out, size_t n) override
    {
        if (offset > bytes.size() || n > bytes.size() - offset) return install::fail("a read past the end of the package");
        std::memcpy(out, bytes.data() + offset, n);
        return {};
    }
    install::Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        if (offset > bytes.size() || length > bytes.size() - offset) return install::fail("a read past the end of the package");
        if (length && !sink(bytes.data() + offset, (size_t)length)) return install::fail("stopped");
        return {};
    }

  private:
    const std::vector<uint8_t> bytes;
};
}   // namespace

lantern_app::Permit permit_for(const lantern_kit::Server& server, const std::string& sha256, bool wanted)
{
    if (!wanted || server.uid.empty() || lantern_kit::maintenance::closed(server.uid) || !lantern_app::may_go_without(server.uid)) return nullptr;
    auto permit = lantern_app::kept_permit(server.id, server.uid);
    return lantern_app::opens(permit, sha256, std::time(nullptr)) ? permit : nullptr;
}

// A refusal, a maintenance and a line are its answers. What is not understood is asked again by the client, which judges.
bool may_be_away(const std::string& why)
{
    const download::Cause c = download::cause_of(why);
    return c == download::Cause::Network || c == download::Cause::Server || c == download::Cause::Other;
}

bool gone(const lantern_kit::Server& server, const std::string& url)
{
    lantern_kit::Platform platform;
    std::string           why;
    if (const auto client = lantern_app::open_client(platform, server, url, &why)) {
        const auto said = client->queue_place();
        if (said) return false;
        why = lantern_kit::plain(said.error());
    }
    const download::Cause c   = download::cause_of(why);
    const bool            out = (c == download::Cause::Network || c == download::Cause::Server) && !lantern_kit::maintenance::closed(server.uid);
    klog::debug("download", "sources: {} asked whether it keeps this console's place: {} ({})", server.id, out ? "it does not answer" : "it answers", why);
    if (out) lantern_app::note_away(server.uid, true);
    return out;
}

Fetched fetch_or_without(const lantern_kit::Server& server, const lantern_app::Permit& permit, const std::function<Fetched(const lantern_app::Permit&)>& fetch,
                         const std::function<void(const std::string&, bool)>& away)
{
    const auto told = [&](bool on) {
        lantern_app::note_away(server.uid, on);
        if (away) away(server.id, on);
    };
    bool there = !permit || !lantern_app::lately_away(server.uid);
    for (;;) {
        if (there) {
            Fetched got = fetch(nullptr);
            if (got.ok || got.stopped || !permit || !may_be_away(got.why) || lantern_kit::maintenance::closed(server.uid)) return got;
            klog::info("download", "sources: {} does not answer ({}), its mirrors are asked", server.id, got.why);
        }
        told(true);
        Fetched got = fetch(permit);
        if (!there && !got.ok && !got.stopped && got.why == lantern_app::NOBODY) {   // only its silence of a moment ago was known
            there = true;
            klog::debug("download", "sources: nobody else has it, {} is asked again", server.id);
            Fetched its = fetch(nullptr);
            if (its.ok || its.stopped || !may_be_away(its.why)) {
                told(false);
                return its;
            }
        }
        if (got.ok || got.stopped || got.why != lantern_app::SERVER_BACK) return got;
        klog::info("download", "sources: {} answers again", server.id);
        told(false);
        // It said so to the client a moment ago; when it is not so for all of the file, that is why.
        got = fetch(nullptr);
        if (got.ok || got.stopped || !may_be_away(got.why) || lantern_kit::maintenance::closed(server.uid)) return got;
        there = false;
    }
}

void Others::set(std::vector<download::Place> places)
{
    const std::lock_guard g(lock);
    if (all == places) return;
    klog::debug("download", "sources: {} other server(s) have the file", places.size());
    all = std::move(places);
}

std::vector<download::Place> Others::get() const
{
    const std::lock_guard g(lock);
    return all;
}

Chooser::Chooser(download::Place o, const Others* s) : own(std::move(o)), others(s) {}

// Read again each time: a server set apart, removed or closed meanwhile is not asked.
std::vector<download::Place> Chooser::open_to(const std::string& from) const
{
    const std::vector<lantern_kit::Server> servers = lantern_kit::load_servers();
    const lantern_kit::Server*             left = lantern_kit::find_server(servers, from);
    std::vector<download::Place>           out;
    const auto                             add = [&](const download::Place& p) {
        const lantern_kit::Server* s = lantern_kit::find_server(servers, p.server_id);
        if (!s || p.server_id == from || !left || !lantern_kit::may_help(*left, *s) || lantern_kit::maintenance::closed(s->uid)) return;
        out.push_back(p);
    };
    add(own);
    if (others)
        for (const download::Place& p : others->get())
            if (p.server_id != own.server_id) add(p);
    return out;
}

std::expected<download::Place, std::string> Chooser::next(const install::RelaySource::Failure* failed)
{
    const std::lock_guard g(lock);
    const double          t = seconds_now();
    if (failed && !failed->doubt) roster.failed(failed->id, failed->why, t, failed->wrong);
    else if (!failed && now.empty()) {
        now = own.server_id;
        return own;
    }
    const std::vector<download::Place> places = this->open_to(failed ? failed->id : now);
    const download::Place*             p = roster.next(places, t);
    if (!p) return std::unexpected(roster.why());
    now = p->server_id;
    return *p;
}

bool Chooser::other() const
{
    const std::lock_guard g(lock);
    return roster.next(this->open_to(now.empty() ? own.server_id : now), seconds_now()) != nullptr;
}

std::string Chooser::name_of(const std::string& server_id) const
{
    if (server_id == own.server_id) return own.server;
    if (others)
        for (const download::Place& p : others->get())
            if (p.server_id == server_id) return p.server;
    const auto                 servers = lantern_kit::load_servers();
    const lantern_kit::Server* s = lantern_kit::find_server(servers, server_id);
    return s ? s->name : "";
}

std::optional<download::Place> Chooser::place_of(const std::string& server_id) const
{
    if (server_id == own.server_id) return own;
    if (others)
        for (const download::Place& p : others->get())
            if (p.server_id == server_id) return p;
    return std::nullopt;
}

std::vector<download::Place> Chooser::beside(const std::string& first) const
{
    const std::lock_guard        g(lock);
    std::vector<download::Place> places = this->open_to(first);
    std::erase_if(places, [&](const download::Place& p) { return !roster.allows(p.server_id, seconds_now()); });
    return places;
}

void Chooser::failed_beside(const std::string& server_id, const std::string& why, bool wrong)
{
    const std::lock_guard g(lock);
    roster.failed(server_id, why, seconds_now(), wrong);
}

void Chooser::forgive(const std::string& server_id)
{
    const std::lock_guard g(lock);
    roster.forgive(server_id);
}

// One server's reading: its access, its connections, its trust. What it measured is kept when it goes.
class Supplies::ServerSource final : public install::LaneSource
{
  public:
    ServerSource(Supplies& s, std::string i, std::unique_ptr<lantern_kit::Platform> p, std::unique_ptr<lantern_app::RangeSource> r)
        : owner(s), id(std::move(i)), platform(std::move(p)), ranges(std::move(r))
    {
        const std::lock_guard g(owner.lock);
        owner.reading.emplace_back(id, ranges.get());
    }
    ~ServerSource() override
    {
        const std::lock_guard g(owner.lock);
        owner.before.emplace_back(id, ranges->stats());
        std::erase_if(owner.reading, [this](const auto& r) { return r.second == ranges.get(); });
    }
    uint64_t      size() const override { return ranges->size(); }
    install::Done read(uint64_t offset, uint8_t* out, size_t n) override { return ranges->read(offset, out, n); }
    install::Done stream(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink) override
    {
        return ranges->stream(offset, length, sink);
    }
    uint64_t      border() const override { return ranges->border(); }
    install::Done piece(uint64_t offset, std::span<uint8_t> out, const std::function<bool(size_t)>& told, const std::atomic<bool>* stop) override
    {
        return ranges->piece(offset, out, told, stop);
    }
    install::Done stream_by(uint64_t offset, uint64_t length, const std::function<bool(const uint8_t*, size_t)>& sink, const install::RangeFill& fill,
                            const install::SplitMore& more) override
    {
        return ranges->stream_by(offset, length, sink, fill, more);
    }
    int           connections() const override { return ranges->connections(); }
    uint64_t      room() const override { return ranges->room(); }
    Spent         spent() const override { return ranges->spent(); }

  private:
    Supplies&                                 owner;
    const std::string                         id;
    std::unique_ptr<lantern_kit::Platform>    platform;   // outlives the source
    std::unique_ptr<lantern_app::RangeSource> ranges;
};

Supplies::Supplies(Options o) : options(std::move(o)), chooser(options.own, options.others) {}

lantern_app::PackageRequest Supplies::request_for(const download::Place& place)
{
    lantern_app::PackageRequest request = options.request;
    request.url = place.url;
    request.chunks = place.chunks;
    request.index = &index;
    return request;
}

void Supplies::now_away(const std::string& server_id, bool away)
{
    const std::string now = away ? server_id : "";
    if (now == without) return;
    const std::string told = away ? server_id : without;
    without = now;
    klog::info("download", "sources: {} {}", told, away ? "is away, its mirrors give the file" : "is read without no more");
    if (options.away) options.away(told, away);
}

std::expected<install::Supply, std::string> Supplies::open_there(const lantern_kit::Server& server, const download::Place& place)
{
    const lantern_app::PackageRequest request = this->request_for(place);
    std::string why;
    auto platform = std::make_unique<lantern_kit::Platform>();
    auto link = lantern_app::open_link(*platform, server, place.url, false, &why, request.in_turn, options.stop);
    if (!link) return std::unexpected(why);
    auto chunks = lantern_app::find_chunks(*link->client, server, request);
    lantern_app::Waits waits = options.waits;
    const bool mirrors = permit_for(server, request.sha256, options.without) != nullptr;
    waits.other = [this, mirrors]() { return mirrors || chooser.other(); };
    waits.stay = [this]() { return options.waits.stay && options.waits.stay() && !chooser.other(); };
    auto ranges = lantern_app::open_ranges(*platform, server, request, std::move(link), options.connections, options.piece, options.stop, std::move(waits),
                                           std::move(chunks.file));
    lantern_app::note_away(server.uid, false);
    this->now_away(server.id, false);
    return this->with_another(place, std::make_unique<ServerSource>(*this, place.server_id, std::move(platform), std::move(ranges)), chunks.mixes);
}

install::Supply Supplies::with_another(const download::Place& place, std::unique_ptr<install::LaneSource> first, bool mixes)
{
    if (!mixes || options.connections < 2) return { place.server_id, std::move(first), mixes };
    install::TwoSources::Options two = options.two;
    two.stop = options.stop;
    two.may = [this, id = place.server_id]() { return !this->to_try(id).empty(); };
    two.open = [this, id = place.server_id]() { return this->open_beside(id); };
    two.told = [this, first_id = place.server_id](const std::string& id, install::TwoSources::Said how, const std::string& why) {
        this->told_beside(first_id, id, how, why);
    };
    auto       both = std::make_unique<install::TwoSources>(place.server_id, std::move(first), std::move(two));
    const auto giver = [source = both.get()]() -> const std::string& { return source->giver(); };
    return { place.server_id, std::move(both), mixes, giver };
}

// The servers not tried beside `first` yet, for this file, nor known to bring nothing more there.
std::vector<download::Place> Supplies::to_try(const std::string& first) const
{
    std::vector<download::Place> places = chooser.beside(first);
    if (places.empty()) return places;
    const auto            servers = lantern_kit::load_servers();
    const std::lock_guard g(lock);
    const std::lock_guard known(s_no_faster_lock);
    std::erase_if(places, [&](const download::Place& p) {
        const auto it = s_no_faster.find({ uid_of(servers, first), uid_of(servers, p.server_id) });
        return tried.contains(p.server_id) || (it != s_no_faster.end() && it->second > seconds_now());
    });
    return places;
}

std::optional<install::TwoSources::Second> Supplies::open_beside(const std::string& first)
{
    for (const download::Place& place : this->to_try(first)) {
        if (is_set(options.stop)) return std::nullopt;
        {
            const std::lock_guard g(lock);
            tried.insert(place.server_id);
        }
        const auto                 servers = lantern_kit::load_servers();
        const lantern_kit::Server* server = lantern_kit::find_server(servers, place.server_id);
        const auto                 digest = lantern::digest_from_hex(options.request.sha256);
        if (!server || !digest || lantern_app::lately_away(server->uid)) continue;
        auto file = index.beside(server->uid, { place.url, options.request.size, *digest }, place.chunks);
        if (!file) continue;
        lantern_app::PackageRequest request = this->request_for(place);
        request.in_turn = false;
        request.patience = PATIENCE;
        request.beside = true;
        std::string why;
        auto        platform = std::make_unique<lantern_kit::Platform>();
        auto        link = lantern_app::open_link_beside(*platform, *server, request, &why, options.stop);
        if (!link) {
            klog::info("download", "sources: {} not read beside {}: {}", place.server_id, first, why);
            continue;
        }
        lantern_app::Waits waits;
        waits.other = []() { return true; };
        waits.longest = std::chrono::seconds(0);   // its pieces are the other's meanwhile
        auto ranges = lantern_app::open_ranges(*platform, *server, request, std::move(link), options.connections, options.piece, options.stop, std::move(waits),
                                               std::move(file));
        return install::TwoSources::Second{ place.server_id, std::make_unique<ServerSource>(*this, place.server_id, std::move(platform), std::move(ranges)) };
    }
    return std::nullopt;
}

void Supplies::told_beside(const std::string& first, const std::string& id, install::TwoSources::Said how, const std::string& why)
{
    using Said = install::TwoSources::Said;
    Beside told{ id, chooser.name_of(id), why, how == Said::Kept, how == Said::Failed && why == install::Source::WRONG_BYTES };
    if (how == Said::NoFaster) {
        const auto            servers = lantern_kit::load_servers();
        const std::lock_guard g(s_no_faster_lock);
        s_no_faster[{ uid_of(servers, first), uid_of(servers, id) }] = seconds_now() + NO_FASTER_FOR;
    }
    if (how == Said::Failed) chooser.failed_beside(id, why, told.wrong);
    if (told.wrong) {
        const std::lock_guard g(lock);
        lied.insert(id);
    }
    klog::info("download", "sources: {} {} {}{}{}", id, told.on ? "is read beside" : "is no longer read beside", first, why.empty() ? "" : ": ", why);
    if (options.beside) options.beside(told);
}

std::expected<install::Supply, std::string> Supplies::open_away(const lantern_kit::Server& server, const download::Place& place, const lantern_app::Permit& permit)
{
    lantern_app::PackageRequest request = this->request_for(place);
    request.without = permit;
    std::string why;
    auto platform = std::make_unique<lantern_kit::Platform>();
    auto link = lantern_app::open_away_link(*platform, server, place.url, false, &why, options.stop);
    if (!link) return std::unexpected(why);
    auto found = lantern_app::find_away(*link->client, server, request);
    if (!found.file) return std::unexpected(found.answers ? lantern_app::SERVER_BACK : lantern_app::NOBODY);
    std::unique_ptr<install::Source> source;
    if (found.file->file.index()) {
        auto ranges = lantern_app::open_away_ranges(*platform, server, request, std::move(link), options.connections, options.piece, options.stop, std::move(found.file));
        source = std::make_unique<ServerSource>(*this, place.server_id, std::move(platform), std::move(ranges));
    } else {
        if (request.size > WHOLE_MOST) {
            klog::warn("download", "sources: no list of the chunks of a file of {} bytes, which cannot be checked without its server", request.size);
            return std::unexpected(lantern_app::NOBODY);
        }
        std::vector<uint8_t>   bytes;
        lantern::DownloadState state;
        WholeSink              sink(bytes);
        bytes.reserve((size_t)request.size);
        if (const auto got = link->client->download_without_server(found.file->file, state, sink, options.stop); !got) {
            klog::warn("download", "sources: a small file not had without its server: {}", lantern_kit::describe(got.error()));
            if (found.file->file.away()) return std::unexpected(lantern_app::NOBODY);
            lantern_app::permit_ends(server, got.error());
            return std::unexpected(lantern_app::SERVER_BACK);
        }
        lantern_app::RangeStats all;
        all.bytes = bytes.size();
        all.from_mirrors = found.file->file.read().from_mirrors;
        const std::lock_guard g(lock);
        before.emplace_back(place.server_id, all);
        source = std::make_unique<MemorySource>(std::move(bytes));
    }
    lantern_app::note_away(server.uid, true);
    this->now_away(server.id, true);
    return install::Supply{ place.server_id, std::move(source), found.mixes };
}

std::expected<install::Supply, std::string> Supplies::open(const download::Place& place)
{
    const auto                 servers = lantern_kit::load_servers();
    const lantern_kit::Server* server = lantern_kit::find_server(servers, place.server_id);
    if (!server) return std::unexpected(download::SERVER_GONE);
    const auto permit = permit_for(*server, options.request.sha256, options.without);
    // Its silence was waited for a moment ago.
    bool asked = false;
    if (permit && lantern_app::lately_away(server->uid)) {
        if (auto source = this->open_away(*server, place, permit)) return source;
        asked = true;
    }
    auto source = this->open_there(*server, place);
    if (source || !permit || !may_be_away(source.error()) || is_set(options.stop) || lantern_kit::maintenance::closed(server->uid)) return source;
    if (asked) return std::unexpected(lantern_app::NOBODY);
    klog::info("download", "sources: {} does not answer ({}), its mirrors are asked", place.server_id, source.error());
    auto instead = this->open_away(*server, place, permit);
    // It answered the client after all: what it said first stands, to be tried again
    return instead || instead.error() == lantern_app::SERVER_BACK ? (instead ? std::move(instead) : std::move(source)) : std::move(instead);
}

std::optional<install::Supply> Supplies::same_server(install::RelaySource::Failure& failed)
{
    if (failed.doubt || failed.wrong) return std::nullopt;
    const bool back = failed.why == lantern_app::SERVER_BACK;
    if (!back && (without == failed.id || !may_be_away(failed.why))) return std::nullopt;   // its mirrors gave what they could
    const auto                 place = chooser.place_of(failed.id);
    const auto                 servers = lantern_kit::load_servers();
    const lantern_kit::Server* server = lantern_kit::find_server(servers, failed.id);
    if (!place || !server) return std::nullopt;
    if (back) {
        auto again = this->open_there(*server, *place);
        if (again) return std::move(*again);
        failed.why = again.error();
        klog::info("download", "sources: {} answered, and does not give the file: {}", failed.id, failed.why);
        if (!may_be_away(failed.why)) return std::nullopt;
    }
    const auto permit = permit_for(*server, options.request.sha256, options.without);
    if (!permit || is_set(options.stop)) return std::nullopt;
    auto instead = this->open_away(*server, *place, permit);
    if (instead) return std::move(*instead);
    klog::info("download", "sources: {} cannot be read without: {}", failed.id, instead.error());
    if (instead.error() == lantern_app::NOBODY) failed.why = lantern_app::NOBODY;
    return std::nullopt;
}

bool Supplies::sends_now(const download::Place& place) const
{
    const auto                 servers = lantern_kit::load_servers();
    const lantern_kit::Server* server = lantern_kit::find_server(servers, place.server_id);
    lantern_kit::Platform      platform;
    const bool                 now = server && lantern_app::sends_now(platform, *server, place.url);
    klog::info("download", "sources: {} {}", place.server_id, now ? "sends the file now" : "would have this console wait too, or does not answer");
    return now;
}

// Whether the list of the chunks is believed no more, `id` not matching it either: those that did not beside another
// server are not at fault then.
bool Supplies::in_doubt(const std::string& id)
{
    const std::lock_guard g(lock);
    bool                  doubt = false;
    for (const std::string& other : lied) doubt = index.wrong(other) || doubt;
    if (!index.wrong(id) && !doubt) return false;
    for (const std::string& other : lied) chooser.forgive(other);
    lied.clear();
    return true;
}

std::expected<install::Supply, std::string> Supplies::next(const install::RelaySource::Failure* failed)
{
    std::optional<install::RelaySource::Failure> left, last;
    if (failed) left = last = *failed;
    // Two servers do not match the list they are checked by: the same one again, by its own or by none.
    if (failed && failed->why == install::Source::WRONG_BYTES && this->in_doubt(failed->id)) {
        if (const auto place = chooser.place_of(failed->id)) {
            klog::info("download", "sources: {} is read again without the list of chunks had until now", failed->id);
            if (auto again = this->open(*place)) return again;
        }
    }
    if (last && !is_set(options.stop)) {
        if (auto same = this->same_server(*last)) return std::move(*same);
        left = last;   // why, as it is known now
    }
    for (;;) {
        const auto place = chooser.next(last ? &*last : nullptr);
        if (!place) {
            klog::info("download", "sources: no server left to read from: {}", place.error());
            return std::unexpected(place.error());
        }
        if (is_set(options.stop)) return std::unexpected("cancelled");
        // Out of a line, not into another one: the place held is worth more than a new one at the end.
        if (left && download::cause_of(left->why) == download::Cause::Queued && !this->sends_now(*place)) {
            last = install::RelaySource::Failure{ place->server_id, lantern_app::IN_LINE };
            continue;
        }
        auto source = this->open(*place);
        if (source) {
            if (left && !left->doubt && left->id != place->server_id && options.moved)
                options.moved({ *place, left->id, chooser.name_of(left->id), left->why, left->wrong });
            return source;
        }
        const std::string why = source.error();
        if (is_set(options.stop)) return std::unexpected("cancelled");
        if (download::cause_of(why) == download::Cause::Maintenance) klog::info("download", "sources: {} is in maintenance", place->server_id);
        else klog::warn("download", "sources: {} could not be opened: {}", place->server_id, why);
        last = install::RelaySource::Failure{ place->server_id, why };
        if (!left) left = last;
    }
}

lantern_app::RangeStats Supplies::stats() const
{
    const std::lock_guard                  g(lock);
    std::optional<lantern_app::RangeStats> all;
    const auto                             add = [&all](const lantern_app::RangeStats& s) {
        if (all) *all += s;
        else all = s;
    };
    for (const auto& [id, s] : before) add(s);
    for (const auto& [id, r] : reading) add(r->stats());
    return all.value_or(lantern_app::RangeStats{});
}

std::vector<download::Served> Supplies::served(const install::RelaySource& relay) const
{
    const auto                    given = relay.given();   // before the lock: the relay may hold its own as it lets a source go
    std::vector<download::Served> out;
    const std::lock_guard         g(lock);
    for (const auto& one : given) {
        uint64_t mirrors = 0;
        for (const auto& [id, s] : before) mirrors += id == one.id ? s.from_mirrors : 0;
        for (const auto& [id, r] : reading) mirrors += id == one.id ? r->stats().from_mirrors : 0;
        // A chunk read whole for a part of it counts for that part.
        out.push_back({ one.id, chooser.name_of(one.id), one.bytes, one.wrong, std::min(mirrors, one.bytes) });
    }
    for (const std::string& id : lied) {
        const auto it = std::ranges::find(out, id, &download::Served::server_id);
        if (it != out.end()) it->wrong = true;
        else out.push_back({ id, chooser.name_of(id), 0, true });
    }
    return out;
}

Fetched fetch_from_any(Chooser& chooser, const std::function<Fetched(const download::Place&)>& fetch, const std::function<void()>& drop,
                       bool begun, const std::function<void(const Move&)>& moved)
{
    std::optional<install::RelaySource::Failure> failed;
    bool mixed = begun;    // the file may hold what others gave
    bool alone = false;    // what several gave did not match: one gives all of it
    for (;;) {
        const auto place = chooser.next(failed ? &*failed : nullptr);
        if (!place) return { .why = place.error() };
        if (failed && moved && failed->id != place->server_id)
            moved({ *place, failed->id, chooser.name_of(failed->id), failed->why, failed->wrong });
        Fetched got = fetch(*place);
        if (got.ok || got.stopped) return got;
        bool wrong = download::cause_of(got.why) == download::Cause::Corrupt;
        // Checked chunk by chunk: what the file holds is right, whoever gave it, and the next one goes on with it.
        const bool checked = got.why == install::Source::WRONG_BYTES;
        if (wrong && !checked && mixed) {
            klog::warn("download", "sources: what several servers gave does not match, all of it asked of one");
            drop();
            mixed = false;
            alone = true;
            got = fetch(*place);
            if (got.ok || got.stopped) return got;
            wrong = download::cause_of(got.why) == download::Cause::Corrupt;
        }
        if (!checked && (wrong || alone)) drop();
        mixed = checked || (!wrong && !alone);
        klog::debug("download", "sources: {} did not bring the file: {}", place->server_id, got.why);
        failed = install::RelaySource::Failure{ place->server_id, got.why, wrong };
    }
}

}   // namespace download_sources
