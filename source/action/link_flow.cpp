// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/link_flow.hpp"

#include <aurore.hpp>
#include <ctime>
#include <string>
#include <vector>
#include <string_view>

#include "action/download_flow.hpp"
#include "app.hpp"
#include "ui/ui.hpp"
#include "bl_link_conf.h"
#include "bl_relay_nx.h"
#include "core/games.h"
#include "util/config.hpp"
#include "util/klog.hpp"
#include "action/link_conf_logic.hpp"
#include "util/paths.hpp"
#include "link/link_state.hpp"

namespace link_flow
{

namespace
{
constexpr int LOOK_EVERY = 15;   // seconds between two looks for the agent
constexpr int BUILD_EVERY = 5;   // seconds between two builds of the document

bool        s_started = false;
bool        s_open = false;        // a session with the agent
uint32_t    s_features = 0;        // BL_RELAY_FEATURE_* the agent of the session offers
bool        s_asking = false;      // an order waits for an answer on the screen: no other is taken
bool        s_held = false;        // an install, an update or a stop of the agent goes on: no session
int         s_idle = LOOK_EVERY;   // seconds since the last look (the first turn looks)
int         s_since_build = BUILD_EVERY;
std::string s_sent;                // the document the agent has

link_state::Watch        s_watch;    // what the queue looked like at the last look, to tell what happened since
std::vector<std::string> s_events;   // events built and not yet taken by the agent (oldest first)
constexpr size_t         EVENTS_KEPT = 8;   // beyond this, the oldest is dropped: an old event is worth less than none

void gone_if_closed()
{
    if (s_open && !bl_relay_connected()) {
        s_open = false;
        s_sent.clear();
        s_events.clear();
        s_idle = 0;
        aurore::Logger::info("link: the agent went away");
        klog::warn("link", "relay no longer connected, session closed, looking again in {} s", LOOK_EVERY);
    }
}

void look_for_agent()
{
    if (s_held || !config::get().link_publish || !bl_relay_available()) {
        klog::verbose("link", "look: skipped (held={}, publish={}, relay available={})", s_held, config::get().link_publish,
                      bl_relay_available());
        return;
    }
    BlRelayOpenReply reply;
    uint32_t         rc = 0;
    const bool       opened = bl_relay_open_app(link_state::MODULE, app::build(BL_RELAY_VERSION_MAX).c_str(), nullptr,
                                                BL_RELAY_FEATURE_ORDERS | BL_RELAY_FEATURE_RETAINED | BL_RELAY_FEATURE_CONFIRMS,
                                                &reply, &rc);
    if (!opened) {
        klog::debug("link", "look: no session (reason {}, rc 0x{:08X})", (int)reply.reason, rc);
        return;
    }
    s_features = reply.features;
    s_open = true;
    s_sent.clear();             // the agent has nothing of ours yet
    s_watch = {};               // what happened before the session is not told: the first look only learns
    s_events.clear();
    s_since_build = BUILD_EVERY;
    aurore::Logger::info("link: publishing through the agent");
    klog::info("link", "session open with the agent (rc 0x{:08X})", rc);
    klog::debug("link", "the agent offers features 0x{:X}", s_features);
    if (agent_old()) klog::warn("link", "the broker has no TLS and this agent asks before no order: to be updated");
}

void send_state()
{
    // The SD card's, asked of ns: the install services' storage is open during
    // an install only, and may be the console's memory.
    u64        total_bytes = 0, free_bytes = 0;
    const bool free_known = core_sd_space(&total_bytes, &free_bytes);
    const auto live = download_flow::live();
    const auto doc = link_state::state_json(
        link_state::summarize(download_flow::jobs(), live.done, live.total, free_known, free_bytes,
                               app::build(BL_RELAY_VERSION_MAX)));
    if (doc.empty() || doc == s_sent) {
        klog::verbose("link", "state: nothing new ({} bytes)", doc.size());
        return;
    }
    const int prc = bl_relay_publish("state", doc.data(), doc.size(), true);
    klog::debug("link", "state published: {} bytes, free space {}, rc {}", doc.size(), free_known ? "known" : "unknown", prc);
    if (prc == 0) s_sent = doc;
    else klog::warn("link", "state publish failed (rc {}), kept for the next build", prc);
    gone_if_closed();
}

// Tells what the queue did since the last look (a download finished or failed, the queue emptied). Events are
// not retained on the broker: one the agent cannot take now is tried again at the next turn.
void send_events()
{
    for (const link_state::Event& e : link_state::watch_events(s_watch, download_flow::jobs())) {
        const std::string doc = link_state::event_json(e, static_cast<int64_t>(std::time(nullptr)));
        if (doc.empty()) {
            klog::error("link", "event {} does not fit its document, dropped", e.type);
            continue;
        }
        klog::info("link", "event: {} (pending {})", e.type, e.pending);
        klog::verbose("link", "event document: {}", doc);
        if (s_events.size() >= EVENTS_KEPT) {
            klog::warn("link", "{} events waiting for the agent, the oldest dropped", s_events.size());
            s_events.erase(s_events.begin());
        }
        s_events.push_back(doc);
    }
    while (s_open && !s_events.empty()) {
        const std::string& doc = s_events.front();
        const uint32_t     rc = bl_relay_publish("event", doc.data(), doc.size(), false);
        if (rc != 0) {
            klog::warn("link", "event publish failed (rc {}), {} kept for the next turn", rc, s_events.size());
            break;
        }
        klog::debug("link", "event published: {} bytes, {} left", doc.size(), s_events.size() - 1);
        s_events.erase(s_events.begin());
    }
    gone_if_closed();
}

void carry_out(link_state::Order order)
{
    const bool pause = order == link_state::Order::PauseDownloads;
    if (pause) {
        download_flow::pause_all();
        aurore::Logger::info("link: downloads paused from Home Assistant");
    } else {
        download_flow::resume_all();
        aurore::Logger::info("link: downloads resumed from Home Assistant");
    }
    s_since_build = BUILD_EVERY;   // say so soon
    klog::info("link", "order: {} all downloads", pause ? "pause" : "resume");
}

// An order from a broker on the Internet without TLS: anyone on the way could
// have written it, so the person says.
void ask_order(link_state::Order order)
{
    const bool pause = order == link_state::Order::PauseDownloads;
    s_asking = true;
    klog::info("link", "order from a public broker without TLS: asked on the console ({})", pause ? "pause" : "resume");
    ui::confirm(
        pause ? aurore::getStr("pulka/link/confirm_pause") : aurore::getStr("pulka/link/confirm_resume"),
        pause ? aurore::getStr("pulka/link/pause") : aurore::getStr("pulka/link/resume"),
        [order]() {
            s_asking = false;
            carry_out(order);
        },
        []() {
            s_asking = false;
            klog::info("link", "order refused on the console");
        });
}

void take_orders()
{
    for (int n = 0; n < 4 && s_open && !s_asking; n++) {
        BlRelayInOrder in;
        bool           got = false;
        const int orc = bl_relay_pop_order(&in, &got);
        if (orc != 0 || !got) {
            if (orc != 0) klog::debug("link", "order pop failed (rc {})", orc);
            break;
        }
        const std::string sub = in.sub;
        klog::debug("link", "order '{}' received ({} bytes, retained={})", sub, in.payload_len, in.retained);
        const std::string_view payload(static_cast<const char*>(in.payload), in.payload_len);
        const link_state::Order order = link_state::parse_order(sub, payload);
        if (order == link_state::Order::None) klog::verbose("link", "order '{}' not known, ignored", sub);
        else if (in.confirm) ask_order(order);
        else carry_out(order);
        // Taken: the retained order is cleared on the broker, or a reconnection would bring it back.
        if (in.retained && bl_relay_publish(sub.c_str(), "", 0, true) != 0) {
            klog::warn("link", "retained order '{}' could not be cleared on the broker", sub);
            break;
        }
    }
    gone_if_closed();
}

void tick()
{
    if (s_open && (s_held || !config::get().link_publish)) {   // switched off in Preferences, or held: leave the agent
        bl_relay_close();
        s_open = false;
        s_sent.clear();
        s_events.clear();
        s_idle = 0;
        klog::debug("link", "session closed (held={}, publish={})", s_held, config::get().link_publish);
        if (s_held) aurore::Logger::info("link: leaving the agent alone");
        else aurore::Logger::info("link: not publishing any more");
    }
    if (!s_open) {
        if (++s_idle >= LOOK_EVERY) {
            s_idle = 0;
            look_for_agent();
        }
    } else {
        take_orders();
        if (s_open) send_events();
        if (s_open && ++s_since_build >= BUILD_EVERY) {
            s_since_build = 0;
            send_state();
        }
    }
    aurore::delay(1000, []() { tick(); });
}
}   // namespace

void hold(bool on)
{
    klog::info("link", "hold {} (was {}, session {})", on ? "on" : "off", s_held ? "on" : "off", s_open ? "open" : "closed");
    s_held = on;
    if (on && s_open) {   // at once: the agent is about to leave
        bl_relay_close();
        s_open = false;
        s_sent.clear();
        s_events.clear();
    }
    if (!on) s_idle = LOOK_EVERY;   // look for the agent at the next turn
}

void stop()
{
    s_held = true;   // no turn opens another one
    if (!s_open) return;
    bl_relay_close();
    s_open = false;
    klog::debug("link", "session closed: Pulka quits");
}

bool agent_old()
{
    if (!s_open || (s_features & BL_RELAY_FEATURE_CONFIRMS)) return false;
    const BlLinkConf c = link_conf_logic::load(paths::sd_root()).conf;
    return c.enabled && !c.tls && c.host[0];
}

void start()
{
    if (s_started) return;
    s_started = true;
    klog::info("link", "started: publish={}, look every {} s, build every {} s", config::get().link_publish, LOOK_EVERY,
               BUILD_EVERY);
    aurore::delay(1000, []() { tick(); });
}

}   // namespace link_flow
