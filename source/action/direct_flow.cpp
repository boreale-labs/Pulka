// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "action/direct_flow.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include <aurore.hpp>

#include "action/download_flow.hpp"
#include "action/give_flow.hpp"
#include "action/library_flow.hpp"
#include "action/peer_flow.hpp"
#include "activity/direct_link_activity.hpp"
#include "download/recovery.hpp"
#include "lantern_app/kept_catalogue.hpp"
#include "lantern_app/peers.hpp"
#include "lantern_app/without_server.hpp"
#include "lantern_kit/servers.hpp"
#include "ui/ui.hpp"
#include "util/config.hpp"
#include "util/direct_link.hpp"
#include "util/klog.hpp"

using namespace aurore::literals;

namespace direct_flow
{

namespace
{
std::vector<std::string> s_paused;   // the downloads this link paused, to run again

bool waiting(const download::Job& j)
{
    return j.state == download::State::Waiting || j.state == download::State::Running || j.retry_at > 0;
}

// The downloads that stopped because nobody could be reached: worth running again where somebody can.
bool unreached(const download::Job& j)
{
    if (j.state != download::State::Failed) return false;
    const download::Cause c = download::cause_of(j.error);
    return c == download::Cause::Away || c == download::Cause::Network;
}

// What is still to come, whatever its state.
size_t to_come()
{
    return (size_t)std::ranges::count_if(download_flow::jobs(), [](const download::Job& j) { return j.state != download::State::Done; });
}

void pause_downloads()
{
    std::vector<std::string> ids;
    for (const download::Job& j : download_flow::jobs())
        if (waiting(j)) ids.push_back(j.id);
    for (const std::string& id : ids) {
        download_flow::pause(id);
        if (!std::ranges::contains(s_paused, id)) s_paused.push_back(id);
    }
    klog::info("direct_link", "{} download(s) paused for the link", ids.size());
}

void resume_downloads(bool unreached_too)
{
    std::vector<std::string> ids = s_paused;
    if (unreached_too)
        for (const download::Job& j : download_flow::jobs())
            if (unreached(j)) ids.push_back(j.id);
    for (const std::string& id : ids) download_flow::resume(id);
    klog::info("direct_link", "{} download(s) run again", ids.size());
}

void leave_link()
{
    lantern_app::set_link({});
    peer_flow::set_link(false);
}

std::string address_of(uint32_t ip)
{
    char text[16];
    std::snprintf(text, sizeof text, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 0xFF, (ip >> 8) & 0xFF, ip & 0xFF);
    return text;
}

// Whether this console can give now; false once it said why not.
bool ready_to_give()
{
    const char* why = config::get().give_games == give_flow::Nobody ? "pulka/direct/give_first"
                      : !give_flow::offered()                       ? "pulka/direct/give_not_offered"
                      : !peer_flow::sharing() || !give_flow::giving() ? "pulka/direct/give_failed"
                      : give_flow::shelf()->count() == 0            ? "pulka/direct/give_nothing"
                                                                    : nullptr;
    if (!why) return true;
    klog::info("direct_link", "cannot give now: {}", why);
    ui::info(aurore::getStr(why));
    return false;
}

bool ready_to_take()
{
    const auto now = (std::int64_t)std::time(nullptr);
    bool       may = false;
    for (const lantern_kit::Server& s : lantern_kit::load_servers()) {
        const auto permit = lantern_app::known_permit(s.id);
        may = may || (permit && permit->peers && permit->good(now));
    }
    const char* why = !may ? "pulka/direct/take_not_offered" : to_come() == 0 ? "pulka/direct/take_nothing" : nullptr;
    if (!why) return true;
    klog::info("direct_link", "nothing to take now: {}", why);
    ui::info(aurore::getStr(why));
    return false;
}

std::string doing(direct_link::Role role)
{
    if (role == direct_link::Role::Open) return aurore::getStr("pulka/direct/giving", give_flow::shelf()->count());
    const size_t left = to_come();
    if (!left) return "pulka/direct/received"_i18n;
    const download_flow::Live live = download_flow::live();
    if (live.total) return aurore::getStr("pulka/direct/receiving_at", left, (int)(live.done * 100 / live.total));
    return aurore::getStr("pulka/direct/receiving", left);
}
}   // namespace

void apply() { direct_link::set_allowed(config::get().direct_link); }

void open()
{
    apply();
    DirectLinkActivity::Service service;
    service.name = lantern_kit::load_device_name();
    service.give = { "upload", "pulka/direct/give_title"_i18n, "pulka/direct/give_text"_i18n, ready_to_give };
    service.take = { "download", "pulka/direct/take_title"_i18n, "pulka/direct/take_text"_i18n, ready_to_take };
    service.opening = [](direct_link::Role) {
        s_paused.clear();
        pause_downloads();
    };
    service.linked = [](direct_link::Role role, const direct_link::Status& status) {
        peer_flow::set_link(true);
        if (role != direct_link::Role::Join) return;
        lantern_app::set_link([host = address_of(status.other)](const std::string& uid) { return lantern_app::peers_at(uid, host); });
        resume_downloads(true);
    };
    service.dropped = []() {
        leave_link();
        pause_downloads();
    };
    service.ended = []() {
        leave_link();
        resume_downloads(false);
        s_paused.clear();
    };
    service.doing = doing;
    DirectLinkActivity::show(std::move(service));
}

void shutdown()
{
    direct_link::shutdown();
}

}   // namespace direct_flow
