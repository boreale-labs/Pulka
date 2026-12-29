// sim_demo::start(): the demo's answers in place of the network on the
// desktop, and on a first start its server, its first games on the
// simulated console, its wishlist and its title database
// (source/sim/sim_demo.hpp).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <cstdio>
#include <dirent.h>
#include <functional>
#include <string>
#include <utility>
#include <sys/stat.h>

#include "core/sim_env.h"
#include "lantern_app/peers.hpp"
#include "lantern_kit/platform.hpp"
#include "lantern_kit/servers.hpp"
#include "sim/sim_lantern.hpp"
#include "sim/sim_lantern_second.hpp"
#include "sim/sim_server_saves.hpp"
#include "sim/sim_demo.hpp"
#include "titledb/store.hpp"
#include "util/http.hpp"
#include "util/paths.hpp"

namespace sim_demo
{
namespace
{
// The demo's library servers, as the user would set them up.
std::vector<lantern_kit::Server> servers()
{
    lantern_kit::Server s;
    s.id = "de0de0de0de0de00";
    s.name = "Demo shelf";
    s.lan_url = DEMO_ORIGIN;
    if (sim_lantern::signed_in_at_start()) s.uid = sim_lantern::DEMO_UID;   // see sim_lantern
    std::vector<lantern_kit::Server> out{ s };
    if (sim_lantern::second::there() && !sim_lantern::second::companion()) {
        s.id = "de0de0de0de0de02";
        s.name = "Friends' shelf";
        s.lan_url = SECOND_ORIGIN;
        s.uid = sim_lantern::second::UID;
        out.push_back(std::move(s));
    }
    return out;
}

// sys-patch on the simulated SD card, as a console that installs games has
// (library/boreale-kit/source/util/patches.cpp reads it).
void sys_patch()
{
    const std::string sd = paths::sd_root(), contents = sd + "/atmosphere/contents/420000000000000B",
                      log = sd + "/config/sys-patch";
    for (const std::string& d : { sd + "/atmosphere", sd + "/atmosphere/contents", contents, contents + "/flags",
                                  sd + "/config", log })
        ::mkdir(d.c_str(), 0755);
    (void)paths::atomic_write(contents + "/exefs.nsp", "");
    (void)paths::atomic_write(contents + "/flags/boot2.flag", "");
    (void)paths::atomic_write(log + "/log.ini", "[stats]\nversion=1.5.7\nfw_version=23.0.1\nis_emummc=0\n"
                                                "[fs]\nnoncasigchk_new=Patched (sys-patch)\n"
                                                "[ldr]\nnoacidsigchk=Patched (sys-patch)\n[es]\nes2=Patched (sys-patch)\n");
}

// Every file under `from` to `to`, in the same folders.
void copy_tree(const std::string& from, const std::string& to)
{
    ::mkdir(to.c_str(), 0755);
    DIR* d = ::opendir(from.c_str());
    if (!d) return;
    while (const dirent* e = ::readdir(d)) {
        const std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        struct stat st;
        std::string bytes;
        if (::stat((from + "/" + name).c_str(), &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) copy_tree(from + "/" + name, to + "/" + name);
        else if (paths::read_file(from + "/" + name, bytes)) (void)paths::atomic_write(to + "/" + name, bytes);
    }
    ::closedir(d);
}

// The demo's first games: their content meta records (meta/), their names
// and icons (control/); the data folder's own files (data/: the wishlist).
void seed_console()
{
    const std::string console = paths::data_dir() + "/sim_console";
    ::mkdir(console.c_str(), 0755);
    const std::pair<const char*, std::string> parts[] = { { "/meta", console + "/meta" },
                                                          { "/control", console + "/control" },
                                                          { "/data", paths::data_dir() } };
    for (const auto& [part, to] : parts) {
        const std::string from = dir() + "/console" + part;
        ::mkdir(to.c_str(), 0755);
        DIR* d = ::opendir(from.c_str());
        if (!d) continue;
        while (const dirent* e = ::readdir(d)) {
            const std::string name = e->d_name;
            std::string       bytes;
            if (name[0] != '.' && paths::read_file(from + "/" + name, bytes)) (void)paths::atomic_write(to + "/" + name, bytes);
        }
        ::closedir(d);
    }
    // Homebrew installed already (data/homebrew.json says so): its copy on the
    // SD card, older than the server's, so updating it reads its chunks.
    {
        const std::string id = "org.example.lamplight", sd = paths::sd_root(), at = "/switch/" + id;
        std::string       bytes;
        if (paths::read_file(dir() + "/console/old/" + id + ".nro", bytes)) {
            ::mkdir((sd + "/switch").c_str(), 0755);
            ::mkdir((sd + at).c_str(), 0755);
            (void)paths::atomic_write(sd + at + "/" + id + ".nro", bytes);
        }
    }
    // The homebrew of its sources (tools/web_demo_sources.py), and what was put there by hand
    copy_tree(dir() + "/console/sd", paths::sd_root());
    // The title database's source the demo answers (TITLEDB_URL, one of the
    // default sources), fetched as Connections › Game information would: the
    // coming games' names and dates, from the first screen.
    titledb::Net net;
    net.save = [](const std::string& url, const std::string& path, uint64_t max,
                  const std::function<void(uint64_t, uint64_t)>& progress, std::string* why) {
        const auto done = http::download(url, path, (size_t)max, 30, progress, 0, nullptr);
        if (!done && why) *why = done.error().error;
        return done.has_value();
    };
    std::string why;
    if (titledb::update(TITLEDB_URL, titledb::source_dir(paths::data_dir() + "/titledb", TITLEDB_URL), net,
                        [](uint64_t, uint64_t) {}, &why) == titledb::Outcome::Failed)
        std::fprintf(stderr, "demo: no title database (%s)\n", why.c_str());
}
}   // namespace

void start()
{
    if (dir().empty()) return;
    lantern_kit::set_sim({ sim_lantern::transport, sim_lantern::store, nullptr });
    lantern_app::set_sim_peers(sim_lantern::peers);
#ifndef __EMSCRIPTEN__
    static const http::StandIn answers{ serves,  get,           post,    redirect, download, range,
                                        resource_size, request, call, peer_certificate };
    http::set_stand_in(&answers);
#endif
    if (sim_env_flag("PULKA_SIM_NO_DEMO")) return;
#ifndef __EMSCRIPTEN__
    // (The web page sets it itself, unless its URL says signed=.)
    if (!sim_env("PULKA_SIM_SIGNED")) sim_env_set("PULKA_SIM_SIGNED", "1");
#endif
    struct stat st;
    if (::stat(lantern_kit::servers_file().c_str(), &st) == 0) return;
    // An earlier build's own list: it is shared at this start (main.cpp).
    if (::stat((paths::data_dir() + "/servers.json").c_str(), &st) == 0) return;
    std::string why;
    ::mkdir(paths::data_dir().c_str(), 0755);
    if (!lantern_kit::save_servers(servers(), &why)) std::fprintf(stderr, "demo: no server (%s)\n", why.c_str());
    sys_patch();
    seed_console();
    sim_server_saves::seed_console();
}

}   // namespace sim_demo
