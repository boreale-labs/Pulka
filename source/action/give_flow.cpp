// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/give_flow.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <mutex>
#include <thread>

#include <aurore.hpp>

#include "install/console_core.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "lantern_kit/session.hpp"
#include "lantern_kit/system.hpp"
#include "util/services.hpp"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"

using namespace aurore::literals;

namespace give_flow
{

namespace
{
using Clock = std::chrono::steady_clock;
constexpr std::chrono::seconds FOLLOW_EVERY{5};
constexpr std::chrono::hours   CARD_EVERY{24};
constexpr std::chrono::minutes CARD_AGAIN{10};   // after a try that had no answer

std::string folder() { return paths::data_dir() + "/given"; }
std::string kept_file(const std::string& server_id) { return folder() + "/holder-" + server_id + ".txt"; }

// The first server this console is signed in to that lets its consoles give games, by the permit kept of it.
struct Chosen
{
    lantern_kit::Server                        server;
    std::shared_ptr<const lantern::KeptPermit> permit;
};
std::optional<Chosen> chosen()
{
    const auto now = (std::int64_t)std::time(nullptr);
    for (lantern_kit::Server& s : lantern_kit::load_servers()) {
        if (s.uid.empty()) continue;
        // Mirrors and consoles nearby turned off on its page, or a server left alone: nothing is given for it.
        if (!services::on(s.uid, services::Extra::MIRRORS) || lantern_kit::stays_away(s.uid)) continue;
        const auto permit = lantern_app::known_permit(s.id);
        if (permit && permit->peers && permit->good(now) && std::string_view(permit->uid) == s.uid) return Chosen{std::move(s), permit};
    }
    return std::nullopt;
}

// What the holder asks of the app, and the card: one client for both, made again when the server stops answering.
class Home final : public lantern::OfflineHome
{
  public:
    Home(lantern_kit::Server server_, std::string peer_uid_, lantern::Digest spki_)
        : server(std::move(server_)), peer_uid(std::move(peer_uid_)), spki(spki_)
    {
    }

    lantern::WithdrawnAnswer ask_withdrawn() override
    {
        const std::lock_guard hold(this->lock);
        lantern::Client*      client = this->client_locked();
        if (!client) return lantern::WithdrawnAnswer{};
        lantern::WithdrawnAnswer answer = client->ask_withdrawn();
        klog::verbose("peer", "give: the server was asked what it withdrew: {}", answer.status ? std::to_string(*answer.status) : "no answer");
        if (!answer.status) this->connected.reset();
        return answer;
    }

    void keep(std::string_view kept) override
    {
        if (kept.empty()) return;   // of a newer version: not written over
        std::string why;
        if (!paths::ensure_dir(folder()) || !paths::atomic_write(kept_file(this->server.id), std::string(kept), &why))
            klog::warn("peer", "give: what the holder knows could not be kept ({})", why);
    }

    // This console's card, asked of its server. True: given to `holder`. `refused`: the server lets no console give,
    // or knows this identity as another console's: it gives nothing from then on (L-27.5-9).
    bool card(lantern::OfflineHolder& holder, bool& refused)
    {
        const std::lock_guard hold(this->lock);
        lantern::Client*      client = this->client_locked();
        if (!client) return false;
        const auto got = client->share_card(this->peer_uid, this->spki);
        if (!got) {
            refused = got.error().status() == 403 || got.error().status() == 409;
            klog::warn("peer", "give: no card from the server: {}{}", lantern_kit::describe(got.error()), refused ? ", this console gives no game" : "");
            if (!refused) this->connected.reset();
            return false;
        }
        holder.set_card(*got);
        klog::info("peer", "give: the server gave this console its card");
        return true;
    }

  private:
    lantern::Client* client_locked()
    {
        if (this->connected && this->connected->client) return &*this->connected->client;
        this->connected.emplace(lantern_kit::connect(this->server, this->platform.env(), this->platform.store()));
        if (this->connected->status != lantern_kit::Status::Ok || !this->connected->client) {
            klog::debug("peer", "give: the server is not to be reached now: {}", this->connected->why);
            this->connected.reset();
            return nullptr;
        }
        return &*this->connected->client;
    }

    std::mutex                           lock;
    lantern_kit::Server                  server;
    std::string                          peer_uid;
    lantern::Digest                      spki;
    lantern_kit::Platform                platform;
    std::optional<lantern_kit::Connected> connected;
};

struct Running
{
    std::unique_ptr<Home>                   home;
    std::unique_ptr<lantern::OfflineHolder> holder;
    std::string                             account, kept;   // what the holder's options view
    std::thread                             thread;
    std::mutex                              wake_lock;
    std::condition_variable                 wake;
    std::atomic<bool>                       stop{false};
    std::atomic<bool>                       refused{false};
};

std::mutex                               s_lock;
std::shared_ptr<lantern_app::GivenShelf> s_shelf;
std::unique_ptr<Running>                 s_running;
lantern_kit::SystemClock                 s_clock;
std::atomic<bool>                        s_battery_said{false};

// Until `r.stop`: the holder follows its server, and has its card of the day.
void follow(Running& r)
{
    Clock::time_point card_at = Clock::now();
    while (!r.stop) {
        if (!r.holder->follow()) klog::verbose("peer", "give: the holder may not serve now");
        if (!r.stop && !r.refused && Clock::now() >= card_at) {
            bool refused = false;
            const bool had = r.home->card(*r.holder, refused);
            card_at = Clock::now() + (had ? std::chrono::duration_cast<Clock::duration>(CARD_EVERY) : std::chrono::duration_cast<Clock::duration>(CARD_AGAIN));
            if (refused) {
                r.refused = true;
                r.holder->set_enabled(false);
            }
        }
        std::unique_lock wait(r.wake_lock);
        r.wake.wait_for(wait, FOLLOW_EVERY, [&r]() { return r.stop.load(); });
    }
    klog::debug("peer", "give: the holder's thread ends");
}
}   // namespace

bool battery_allows(int level, bool charging) { return charging || level < 0 || level >= BATTERY_LEAST; }

std::shared_ptr<lantern_app::GivenShelf> shelf()
{
    const std::lock_guard hold(s_lock);
    if (!s_shelf)
        s_shelf = std::make_shared<lantern_app::GivenShelf>(lantern_app::GivenGames(folder()), [](bool internal) -> std::shared_ptr<install::Console> {
            auto console = std::make_shared<install::CoreConsole>(internal ? CoreStorage_Nand : CoreStorage_Sd);
            if (!console->ok()) {
                klog::debug("peer", "give: the console's storage did not open: {}", console->error());
                return nullptr;
            }
            return console;
        });
    return s_shelf;
}

void note(const download::Job& job, install::HeadsSource& source, const install::Package& package, install::Console& console,
          const std::optional<lantern::ChunkIndex>& index)
{
    if (job.sha256.size() != 64) {
        klog::verbose("peer", "give: a package whose server lists no SHA-256 has no map");
        return;
    }
    const auto began = Clock::now();
    auto given = install::note_given(source.size(), [&source](uint64_t at, uint8_t* to, size_t n) { return source.recall(at, to, n); }, package, console);
    if (!given) {
        klog::info("peer", "give: this game will not be given: {}", given.error());
        return;
    }
    lantern_app::GivenGame game;
    game.sha256 = job.sha256;
    game.internal = job.internal;
    game.given = std::move(*given);
    // The list of its chunks as its server gives it, byte for byte: what another console checks it by.
    if (index && job.chunks && job.chunks->usable()) {
        const auto text = lantern::write_chunk_index(*index);
        const auto digest = lantern::to_hex(lantern::Sha256::of(std::string_view(text.data(), text.size())));
        if (text.size() == job.chunks->size && std::string_view(digest.data(), digest.size()) == job.chunks->sha256) game.index.assign(text.data(), text.size());
        else klog::debug("peer", "give: the list of chunks written again is not the server's, none kept");
    }
    const bool kept = lantern_app::GivenGames(folder()).keep(game);
    if (kept) shelf()->changed();
    klog::info("peer", "give: map of {} {} in {} ms ({} bytes kept beside its contents)", job.name, kept ? "kept" : "not kept",
               std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began).count(), game.given.kept.size());
}

lantern::OfflineHolder* start(const std::string& peer_uid, const std::optional<lantern::Digest>& spki)
{
    const int whom = config::get().give_games;
    if (whom == Nobody) return nullptr;
    if (!spki || peer_uid.empty()) {
        klog::info("peer", "give: no game is given without HTTPS and an identity");
        return nullptr;
    }
    const auto of = chosen();
    if (!of) {
        klog::info("peer", "give: no server this console is signed in to lets its consoles give games");
        return nullptr;
    }
    auto r = std::make_unique<Running>();
    r->home = std::make_unique<Home>(of->server, peer_uid, *spki);
    r->account = std::string(of->permit->claims.account());
    paths::read_file(kept_file(of->server.id), r->kept);
    lantern::OfflineHolderOptions options;
    options.server = of->permit->server();
    options.spki = *spki;
    options.account = r->account;
    options.everyone = whom == Everyone;
    options.kept = r->kept;
    r->holder = std::make_unique<lantern::OfflineHolder>(options, *r->home, s_clock);
    r->thread = std::thread([running = r.get()]() { follow(*running); });
    klog::info("peer", "give: games given to {} of the server {}", options.everyone ? "every console" : "this account's consoles", of->server.id);
    const std::lock_guard hold(s_lock);
    s_running = std::move(r);
    return s_running->holder.get();
}

void stop()
{
    std::unique_ptr<Running> r;
    {
        const std::lock_guard hold(s_lock);
        r = std::move(s_running);
    }
    if (!r) return;
    r->stop = true;
    r->wake.notify_all();
    if (r->thread.joinable()) r->thread.join();
    klog::info("peer", "give: no game is given any more");
}

bool may_give()
{
    auto* platform = aurore::Application::getPlatform();
    const bool may = !platform || battery_allows(platform->getBatteryLevel(), platform->isBatteryCharging());
    if (!may && !s_battery_said.exchange(true)) klog::info("peer", "give: the battery is low and the console not charging, nothing is given");
    if (may) s_battery_said = false;
    return may;
}

bool giving()
{
    const std::lock_guard hold(s_lock);
    return s_running != nullptr;
}

bool offered() { return chosen().has_value(); }

std::string says()
{
    const int whom = config::get().give_games;
    if (whom == Nobody) return "";
    {
        const std::lock_guard hold(s_lock);
        if (!s_running) return offered() ? "pulka/give/not_now"_i18n : "pulka/without/not_offered"_i18n;
        if (s_running->refused) return "pulka/give/refused"_i18n;
    }
    if (!may_give()) return "pulka/give/battery"_i18n;
    return aurore::getStr("pulka/give/games", shelf()->count());
}

}   // namespace give_flow
