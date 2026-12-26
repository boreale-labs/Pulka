// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/peer_flow.hpp"

#include <atomic>
#include <chrono>
#include <ctime>
#include <memory>
#include <mutex>
#include <thread>

#include <aurore.hpp>
#include <aurore/cadran/ui/cadran_kit.hpp>
#include <lantern/tls.hpp>

#include "action/give_flow.hpp"
#include "action/library_flow.hpp"
#include "lantern_app/peer_book.hpp"
#include "lantern_app/peers.hpp"
#include "lantern_app/peer_service.hpp"
#include "lantern_kit/system.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/free_comm.hpp"
#include "util/from_playshelf.hpp"
#include "util/klog.hpp"
#include "util/paths.hpp"
#include "util/secret_box.hpp"

using namespace aurore::literals;

namespace peer_flow
{

namespace
{
std::mutex                                    s_lock;
lantern_app::PeerBook                         s_book;
bool                                          s_loaded = false;
lantern_kit::SystemClock                      s_clock;
lantern_kit::SystemRandom                     s_random;
std::shared_ptr<lantern_app::PeerTls>         s_tls;   // kept while the server is rebuilt around another book
std::unique_ptr<lantern_app::PeerResponder>   s_responder;
std::unique_ptr<lantern_app::PeerServer>      s_server;
bool                                          s_linked = false;   // a direct link is up (action/direct_flow)

std::string book_file() { return paths::data_dir() + "/peers.json"; }

void load_locked()
{
    if (s_loaded) return;
    s_loaded = true;
    s_book.load(book_file());
    klog::debug("peer", "book loaded from {}: {} servers known, {} files held, newer build: {}", book_file(),
                s_book.servers().size(), s_book.held().size(), s_book.newer);
}

bool save_locked()
{
    if (s_book.newer) {
        klog::warn("peer", "peers.json is from a newer build, not written");
        return false;
    }
    if (!s_book.save(book_file())) {
        aurore::Logger::warning("peers.json could not be written");
        klog::warn("peer", "peers.json could not be written");
        return false;
    }
    klog::verbose("peer", "peers.json saved ({} files held, {} peers pinned)", s_book.held().size(), s_book.pins().size());
    return true;
}

bool new_uid_locked()
{
    uint8_t bytes[16] = {};
    if (!s_random.fill(std::span<uint8_t>(bytes, 16))) {
        klog::warn("peer", "no random bytes for a new identity, sharing not started");
        return false;
    }
    klog::info("peer", "new peer identity made");
    s_book.set_uid(lantern_app::uuid_from(bytes));
    return true;
}

// The certificate this console serves with, from the key of the book (sealed
// for this console). A key it cannot open is another console's, on a card that
// moved: this one is then someone else, with a uid and a key of its own. The
// identity kept is only given up for one that is saved.
bool open_tls_locked()
{
    if (s_tls) return true;
    const std::string uid = s_book.uid(), kept = s_book.tls_key();
    const auto        keep = [&uid, &kept]() {
        s_book.set_uid(uid);
        s_book.set_tls_key(kept);
        s_tls.reset();
        return false;
    };
    if (!kept.empty()) {
        auto key = secret_box::open(kept);
        if (!key) key = from_playshelf::open(kept);   // the card had no room to seal it again (goes with from_playshelf)
        if (key) s_tls = lantern_app::PeerTls::open(*key, s_random);
        if (s_tls) return true;
        klog::warn("peer", "the key kept is not this console's, making another identity");
        if (!new_uid_locked()) return false;
    }
    const std::string key = lantern_app::PeerTls::new_key(s_random);
    const auto        sealed = key.empty() ? std::nullopt : secret_box::seal(key);
    if (!sealed) {
        klog::warn("peer", "no key could be made or sealed, sharing not started");
        return keep();
    }
    s_tls = lantern_app::PeerTls::open(key, s_random);
    if (!s_tls) return keep();
    s_book.set_tls_key(*sealed);
    // A key that could not be kept would be another at the next start, and every console that pinned it would be warned.
    return save_locked() || keep();
}

void stop_locked()
{
    if (s_server || s_responder) klog::info("peer", "sharing stopped");
    s_server.reset();
    s_responder.reset();
    give_flow::stop();   // what checked the permits, once the gate that asked it is gone
}

// The server runs on the book as it is now, or not at all.
void rebuild_locked()
{
    stop_locked();
    // It listens for its files, for the games it gives (action/give_flow), or for both.
    const bool files = config::get().share_files, games = config::get().give_games != give_flow::Nobody;
    if ((!files && !games) || s_book.newer) {
        klog::debug("peer", "sharing off (share_files={}, give_games={}, newer book={})", files, config::get().give_games, s_book.newer);
        return;
    }
    if (s_book.uid().empty()) {
        if (!new_uid_locked()) return;
        save_locked();
    }
    // Never in the clear where HTTPS is to be had: the others would be told this console is not what it was.
    if (lantern_app::PeerTls::available() && !open_tls_locked()) return;
    s_responder = std::make_unique<lantern_app::PeerResponder>(s_book, paths::sd_root(), "Pulka", s_clock, s_tls);
    s_responder->set_enabled(true);
    s_responder->set_allowed(free_comm::allowed);
    s_responder->set_files(files);
    s_responder->set_links(s_linked);
    if (lantern::OfflineHolder* holder = games ? give_flow::start(s_book.uid(), s_tls ? std::optional(s_tls->spki()) : std::nullopt) : nullptr) {
        s_responder->set_given(give_flow::shelf(), holder);
        s_responder->set_may_give(give_flow::may_give);
    } else if (!files) {
        klog::debug("peer", "sharing off: no game can be given now, and no file is shared");
        s_responder.reset();
        return;
    }
    s_server = std::make_unique<lantern_app::PeerServer>(*s_responder, lantern::discovery_port, lantern_app::PEER_PORT);
    const std::string why = s_server->start();
    if (!why.empty()) {
        aurore::Logger::warning("sharing files: {}", why);
        klog::warn("peer", "sharing could not start: {}", why);
        stop_locked();
    } else {
        klog::info("peer", "sharing started ({} files held, {} servers known, https {})", s_book.held().size(), s_book.servers().size(),
                   s_tls != nullptr);
    }
}

class BookPins final : public lantern_app::PeerPins
{
  public:
    std::optional<lantern::PeerPin> find(const std::string& uid) override
    {
        const std::lock_guard<std::mutex> guard(s_lock);
        load_locked();
        const auto it = s_book.pins().find(uid);
        return it == s_book.pins().end() ? std::nullopt : std::optional<lantern::PeerPin>(it->second.pin);
    }
    bool keep(const std::string& uid, const lantern::PeerPin& pin, const std::string& name) override
    {
        const std::lock_guard<std::mutex> guard(s_lock);
        load_locked();
        const lantern_app::PeerBook before = s_book;
        if (s_book.pin(uid, { pin, name, (int64_t)std::time(nullptr) }) && save_locked()) {
            klog::info("peer", "a console was pinned ({} in all)", s_book.pins().size());
            return true;
        }
        s_book = before;
        return false;
    }
    void forget(const std::string& uid) override { peer_flow::forget(uid); }
};

// One fingerprint of the question, what it is over it.
aurore::View* fingerprint_view(const std::string& what, const std::string& text, float size, const char* color)
{
    auto* box = new aurore::Box(aurore::Axis::COLUMN);
    box->setAlignItems(aurore::AlignItems::CENTER);
    auto* label = new aurore::Label();
    label->setText(what);
    label->setFontSize(18);
    label->setThemeColor("textColor", "cadran/text3");
    label->setMarginBottom(8);
    box->addView(label);
    box->addView(cadran::kit::display(text, size, color));
    return box;
}

std::string question_text(const lantern_app::PeerQuestion& q)
{
    const std::string who = q.name.empty() ? q.host : q.name + " (" + q.host + ")";
    const char*       key = "pulka/peers/unprotected";
    switch (q.state) {
        case lantern::PeerState::known:
        case lantern::PeerState::first_sight: key = "pulka/peers/first_sight"; break;
        case lantern::PeerState::unpinnable: key = "pulka/peers/unpinnable"; break;
        case lantern::PeerState::changed: key = "pulka/peers/changed"; break;
        case lantern::PeerState::downgraded: key = "pulka/peers/downgraded"; break;
        case lantern::PeerState::unprotected: break;
    }
    std::string text = "pulka/peers/ask"_i18n + "\n\n" + aurore::getStr(key, who);
    if (!q.can_pin) text += " " + "pulka/peers/no_uid"_i18n;
    if (q.shown) text += "\n\n" + "pulka/peers/compare"_i18n;
    return text + "\n\n" + "pulka/peers/fallback"_i18n;
}

// On the UI thread. `answer` is written once, by the button chosen.
void show_question(const lantern_app::PeerQuestion& q, const std::shared_ptr<std::atomic<int>>& answer)
{
    const auto say = [answer](lantern::PeerChoice c) { return [answer, c]() { *answer = (int)c; }; };
    aurore::Dialog* dialog = nullptr;
    if (q.shown || q.pinned) {
        auto* below = new aurore::Box(aurore::Axis::COLUMN);
        below->setAlignItems(aurore::AlignItems::CENTER);
        if (q.shown)
            below->addView(fingerprint_view("pulka/peers/key_now"_i18n, fingerprint(*q.shown), 36, "cadran/text"));
        if (q.pinned) {
            aurore::View* before = fingerprint_view("pulka/peers/key_before"_i18n, fingerprint(*q.pinned), 26, "cadran/text2");
            before->setMarginTop(14);
            below->addView(before);
        }
        dialog = ui::dialog(question_text(q), below);
    } else {
        dialog = ui::dialog(question_text(q));
    }
    // The first has the focus: a press too many refuses.
    dialog->addButton("pulka/peers/refuse"_i18n, say(lantern::PeerChoice::refuse));
    dialog->addButton("pulka/peers/once"_i18n, say(lantern::PeerChoice::trust_once));
    if (q.can_pin) dialog->addButton("pulka/peers/pin"_i18n, say(lantern::PeerChoice::pin));
    ui::on_cancel(dialog, say(lantern::PeerChoice::refuse));
    dialog->open();
}
}   // namespace

std::string fingerprint(const lantern::Digest& spki)
{
    const auto text = lantern::short_form(spki);
    return std::string(text.data(), text.size());
}

bool sharing()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    return s_server != nullptr;
}

std::string identity()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    return s_server && s_tls ? fingerprint(s_tls->spki()) : std::string();
}

lantern_app::PeerPins& pins()
{
    static BookPins s_pins;
    return s_pins;
}

lantern::PeerChoice ask(const lantern_app::PeerQuestion& question)
{
    auto answer = std::make_shared<std::atomic<int>>(-1);
    aurore::sync([question, answer]() { show_question(question, answer); });
    while (*answer < 0 && !ui::quitting()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    if (*answer < 0) {
        klog::debug("peer", "the app quits before an answer: refused");
        return lantern::PeerChoice::refuse;
    }
    return (lantern::PeerChoice)answer->load();
}

std::string uid()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    return s_book.uid();
}

std::map<std::string, lantern_app::PinnedPeer> pinned()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    return s_book.pins();
}

bool forget(const std::string& uid)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    const lantern_app::PeerBook before = s_book;
    if (s_book.unpin(uid) && save_locked()) {
        klog::info("peer", "a pinned console was forgotten ({} left)", s_book.pins().size());
        return true;
    }
    s_book = before;
    return false;
}

void apply()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    klog::debug("peer", "apply: share_files={}", config::get().share_files);
    load_locked();
    rebuild_locked();
}

void set_link(bool up)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    if (s_linked == up) return;
    s_linked = up;
    if (!s_responder) return;
    s_responder->set_links(up);
    // Its sockets were opened on the network the console just left, or on the link it just closed: opened again, and
    // what checks the permits is left as it is.
    s_server.reset();
    s_server = std::make_unique<lantern_app::PeerServer>(*s_responder, lantern::discovery_port, lantern_app::PEER_PORT);
    if (const std::string why = s_server->start(); !why.empty()) {
        klog::warn("peer", "sharing could not start on the {}: {}", up ? "link" : "network", why);
        s_server.reset();
    }
}

void permit_changed()
{
    if (config::get().give_games == give_flow::Nobody) return;
    const std::lock_guard<std::mutex> guard(s_lock);
    if (give_flow::giving() == give_flow::offered()) return;
    klog::debug("peer", "a server's permit changed what this console may give");
    load_locked();
    rebuild_locked();
}

void shutdown()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    klog::debug("peer", "shutdown");
    stop_locked();
}

void note_server(const std::string& server_uid, const std::string& key_hex)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    const auto it = s_book.servers().find(server_uid);
    if (it != s_book.servers().end() && it->second == key_hex) {
        klog::verbose("peer", "note_server: key already known");
        return;
    }
    klog::debug("peer", "note_server: {} key, {} servers known", it == s_book.servers().end() ? "new" : "changed",
                s_book.servers().size());
    s_book.set_server(server_uid, key_hex);
    save_locked();
    if (s_server) rebuild_locked();
}

void hold(const std::string& sha256_hex, uint64_t size, const std::string& sd_path)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    klog::debug("peer", "hold: {} ({} bytes), sha256 {}", sd_path, size, sha256_hex);
    s_book.hold({sha256_hex, size, sd_path});
    save_locked();
    if (s_server) rebuild_locked();
}

size_t held_count()
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    return s_book.held().size();
}

void count_nearby(std::function<void(size_t)> done)
{
    if (!free_comm::allowed()) {
        klog::debug("peer", "count_nearby: refused by the parental controls, nobody asked");
        done(0);
        return;
    }
    std::string uid;
    for (const lantern_kit::Server& sv : lantern_kit::load_servers())
        if (!sv.uid.empty()) {
            uid = sv.uid;
            break;
        }
    if (uid.empty()) {
        klog::debug("peer", "count_nearby: no paired server, 0");
        done(0);
        return;
    }
    ui::in_background("peers nearby", [uid, done]() {
        const size_t n = lantern_app::peers_of(uid).size();
        klog::debug("peer", "count_nearby: {} peers", n);
        aurore::sync([n, done]() { done(n); });
    });
}

void release(const std::vector<std::string>& sd_paths)
{
    const std::lock_guard<std::mutex> guard(s_lock);
    load_locked();
    const size_t before = s_book.held().size();
    for (const std::string& p : sd_paths) s_book.release(p);
    if (s_book.held().size() == before) {
        klog::debug("peer", "release: {} path(s), none was held", sd_paths.size());
        return;
    }
    klog::debug("peer", "release: {} path(s), {} -> {} files held", sd_paths.size(), before, s_book.held().size());
    save_locked();
    if (s_server) rebuild_locked();
}

}   // namespace peer_flow
