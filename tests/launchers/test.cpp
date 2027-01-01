// source/lantern_app/launchers.cpp: the launchers found on a card, and the
// edit of SeedSwap's dump_dirs (absent file, empty, CRLF, a key twice, already
// read, too long, no final newline, 4096-byte limit, backup, no config folder).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include <string>
#include <sys/stat.h>

#include "check.h"
#include "fs.hpp"
#include "lantern_app/launchers.hpp"
#include "temp_dir.hpp"

using namespace lantern_app;

namespace
{
std::string added(const std::string& file, const std::string& folder)
{
    const SeedSwapResult r = seedswap_add_dump_dir(file, folder);
    return r.edit == SeedSwapEdit::Added ? r.content : "<" + std::to_string((int)r.edit) + ">";
}
constexpr const char* ADDED = "<0>";

void folders()
{
    CHECK(seedswap_folder("/games/") == "/games");
    CHECK(seedswap_folder("games") == "/games");
    CHECK(seedswap_folder("sd:/games") == "/games");
    CHECK(seedswap_folder("sdmc:\\nx2-flow\\games\\") == "/nx2-flow/games");
    CHECK(seedswap_folder("/") == "");
    CHECK(seedswap_folder("") == "");
    CHECK(seedswap_folder("/a,b") == "");
    CHECK(seedswap_folder("/a\nb") == "");
    CHECK(seedswap_folder(" /a") == "");
}

void edits()
{
    // No file, an empty one: the line is the whole file.
    CHECK(added("", "/games/") == "dump_dirs=/games\n");
    // Other keys stay, the line goes at the end.
    CHECK(added("a=1\nb=2\n", "/games") == "a=1\nb=2\ndump_dirs=/games\n");
    // No newline at the end of the last line.
    CHECK(added("a=1", "/games") == "a=1\ndump_dirs=/games\n");
    // CRLF files are ended with CRLF.
    CHECK(added("a=1\r\nb=2\r\n", "/games") == "a=1\r\nb=2\r\ndump_dirs=/games\r\n");
    CHECK(added("a=1\r\nb=2", "/games") == "a=1\r\nb=2\r\ndump_dirs=/games\r\n");
    // The key is there: the folder is appended, the rest of the file as it was.
    CHECK(added("a=1\ndump_dirs=/x\nb=2\n", "/games") == "a=1\ndump_dirs=/x,/games\nb=2\n");
    CHECK(added("dump_dirs=/x\r\nb=2\r\n", "/games") == "dump_dirs=/x,/games\r\nb=2\r\n");
    CHECK(added("dump_dirs=/x", "/games") == "dump_dirs=/x,/games");
    CHECK(added("dump_dirs=\nb=2\n", "/games") == "dump_dirs=/games\nb=2\n");
    CHECK(added("dump_dirs=/x,\n", "/games") == "dump_dirs=/x,/games\n");
    // Twice: the first one is the one SeedSwap keeps.
    CHECK(added("dump_dirs=/x\ndump_dirs=/y\n", "/games") == "dump_dirs=/x,/games\ndump_dirs=/y\n");
    // A key that only ends like it is not the key; a key indented is not one either.
    CHECK(added("my_dump_dirs=/x\n", "/games") == "my_dump_dirs=/x\ndump_dirs=/games\n");
    CHECK(added(" dump_dirs=/x\n", "/games") == " dump_dirs=/x\ndump_dirs=/games\n");
    // The folder given in another spelling is the same one.
    CHECK(added("dump_dirs=/x\n", "sd:\\games\\") == "dump_dirs=/x,/games\n");
}

void covered()
{
    auto edit = [](const char* file, const char* folder) { return seedswap_add_dump_dir(file, folder).edit; };
    CHECK(edit("dump_dirs=/games\n", "/games/") == SeedSwapEdit::Covered);
    CHECK(edit("dump_dirs=/Games\n", "/games/") == SeedSwapEdit::Covered);   // the card ignores the case
    CHECK(edit("dump_dirs=/x,sd:/games/,/y\n", "/games") == SeedSwapEdit::Covered);
    CHECK(edit("dump_dirs=/x\n", "/switch/seedswap/nsp") == SeedSwapEdit::Covered);   // read whatever the file says
    CHECK(edit("", "/switch/seedswap/nsp/") == SeedSwapEdit::Covered);
    CHECK(edit("dump_dirs=/games2\n", "/games") == SeedSwapEdit::Added);
    // Only the first key counts.
    CHECK(edit("dump_dirs=/x\ndump_dirs=/games\n", "/games") == SeedSwapEdit::Added);
    CHECK(edit("", "/") == SeedSwapEdit::BadFolder);
    CHECK(edit("", "") == SeedSwapEdit::BadFolder);
}

void limits()
{
    // 4096 bytes: read as far as that, so a larger file is left alone.
    CHECK(seedswap_add_dump_dir(std::string(4097, 'x'), "/games").edit == SeedSwapEdit::TooLarge);
    // The line would end past 4096.
    const std::string near = "# " + std::string(4096 - 2 - 1, 'c') + "\n";
    CHECK(near.size() == 4096);
    CHECK(seedswap_add_dump_dir(near, "/games").edit == SeedSwapEdit::TooLarge);
    // A file of exactly 4096 bytes whose key line is edited in place and stays inside.
    // 32 folders is the most.
    std::string many = "dump_dirs=";
    for (int i = 0; i < 32; ++i) many += (i ? ",/d" : "/d") + std::to_string(i);
    many += "\n";
    CHECK(seedswap_add_dump_dir(many, "/games").edit == SeedSwapEdit::TooManyDirs);
    many = "dump_dirs=";
    for (int i = 0; i < 31; ++i) many += (i ? ",/d" : "/d") + std::to_string(i);
    CHECK(seedswap_add_dump_dir(many, "/games").edit == SeedSwapEdit::Added);
    // 1023 bytes of value at most.
    const std::string long_value = "dump_dirs=/" + std::string(1020, 'a') + "\n";
    CHECK(seedswap_add_dump_dir(long_value, "/games").edit == SeedSwapEdit::ValueTooLong);
    (void)ADDED;
}

void forms()
{
    auto is = [](const char* path, const char* format, bool split, bool folder) {
        const PlacedForm f = placed_form(path);
        return f.format == format && f.split == split && f.folder_parts == folder;
    };
    CHECK(is("/games/A [01][v0].nsp", "nsp", false, false));
    CHECK(is("/games/A [01][v0].NSZ", "nsz", false, false));
    CHECK(is("/games/A.nup.002", "nup", true, false));
    CHECK(is("/games/A.xci/00", "xci", true, true));
    CHECK(is("/games/noextension", "", false, false));
    CHECK(formats_unread(LauncherId::Nx2Flow, { "/games/a.nsp", "/games/b.nsz", "/games/c.nsz" }) == std::vector<std::string>{ "nsz" });
    CHECK(formats_unread(LauncherId::Nx2Flow, { "/games/a.nsp/00", "/games/a.nsp/01" }) == std::vector<std::string>{ "nsp" });
    CHECK(formats_unread(LauncherId::NLauncher, { "/games/a.nsp.001" }) == std::vector<std::string>{ "nsp" });
    const auto all = known_launchers();
    const auto xcz = launchers_taking(all, { "/games/a.xcz" });
    CHECK(xcz.size() == 1 && xcz[0].id == LauncherId::SeedSwap);
    CHECK(launchers_taking(all, { "/games/a.nsp" }).size() == all.size());
}

GamesResult set(const std::string& file, const char* folder = "/games/")
{
    return set_games_folder(file, folder, "/nx2-flow/games");
}

void games_line()
{
    auto changed = [](const std::string& file) {
        const GamesResult r = set(file);
        return r.edit == GamesEdit::Changed ? r.content : "<" + std::to_string((int)r.edit) + ">";
    };
    CHECK(changed("") == "games=/games\n");
    CHECK(changed("fps=on\n") == "fps=on\ngames=/games\n");
    CHECK(changed("fps=on\r\n") == "fps=on\r\ngames=/games\r\n");
    // Only that line changes: comments, order and line endings stay.
    CHECK(changed("# mine\r\nstyle=x\r\n games = /old \r\n\r\nfps=on") == "# mine\r\nstyle=x\r\ngames=/games\r\n\r\nfps=on");
    CHECK(changed("games=\n") == "games=/games\n");
    CHECK(set("").before == "/nx2-flow/games");
    CHECK(set("games=\n").before == "/nx2-flow/games");
    CHECK(set("games=sd:/Old/\n").before == "sd:/Old/");
    CHECK(set("games=/Games/\n").edit == GamesEdit::Covered);
    CHECK(set("games=sdmc:/games\n").edit == GamesEdit::Covered);
    CHECK(set("", "/nx2-flow/games").edit == GamesEdit::Covered);
    // Not understood whole: left alone.
    for (const std::string& file : { std::string("just words\n"), std::string("=x\n"), std::string("games=/a\ngames=/b\n"),
                                     std::string("\xEF\xBB\xBF" "fps=on\n"), std::string("fps=on\rgames=/a\r"),
                                     std::string("a=\0b\n", 5), "k=" + std::string(1100, 'x') + "\n" })
        CHECK(set(file).edit == GamesEdit::NotUnderstood);
    CHECK(set("k=" + std::string(1018, 'x') + "\r\n").edit == GamesEdit::Changed);
    std::string big;
    while (big.size() <= MENU_CFG_LIMIT) big += "# padding\n";
    CHECK(set(big).edit == GamesEdit::TooLarge);
    CHECK(set("", "/").edit == GamesEdit::BadFolder);
}

void games_card()
{
    TempDir           tmp("menucfg");
    const std::string root = tmp.path();
    struct stat       st;

    // No settings folder: never made.
    CHECK(menu_cfg_path(root, LauncherId::Nx2Flow) == "");
    CHECK(!games_folder_apply(root, LauncherId::Nx2Flow, "/games/").written);
    CHECK(stat((root + "/nx2-flow").c_str(), &st) != 0);
    CHECK(menu_cfg_path(root, LauncherId::Nx2BreRun) == "" && menu_cfg_path(root, LauncherId::SeedSwap) == "");
    CHECK(!launcher_reads(root, LauncherId::Nx2Flow, "/games/"));
    CHECK(launcher_reads(root, LauncherId::Nx2BreRun, "/Games/") && !launcher_reads(root, LauncherId::Nx2BreRun, "/other"));

    // No menu.cfg yet: made, with no copy to keep, and the games folder with it.
    mkdir((root + "/switch").c_str(), 0755);
    mkdir((root + "/switch/n-launcher").c_str(), 0755);
    const std::string n = root + "/switch/n-launcher/menu.cfg";
    CHECK(launcher_reads(root, LauncherId::NLauncher, "/switch/n-launcher/input"));
    auto made = games_folder_apply(root, LauncherId::NLauncher, "/games/");
    CHECK(made.written && fs::read(n) == "games=/games\n");
    CHECK(fs::content_of(n + ".pulka.bak") == "<none>");
    CHECK(stat((root + "/games").c_str(), &st) == 0 && S_ISDIR(st.st_mode));
    CHECK(launcher_reads(root, LauncherId::NLauncher, "/games/"));

    // An existing file: one copy of the first state, never written over.
    mkdir((root + "/nx2-flow").c_str(), 0755);
    const std::string flow = root + "/nx2-flow/menu.cfg";
    fs::write(flow, "fps=on\ngames=/mine\n");
    CHECK(games_folder_check(root, LauncherId::Nx2Flow, "/games").before == "/mine");
    CHECK(games_folder_apply(root, LauncherId::Nx2Flow, "/games/").written);
    CHECK(fs::read(flow) == "fps=on\ngames=/games\n");
    CHECK(fs::read(flow + ".pulka.bak") == "fps=on\ngames=/mine\n");
    CHECK(games_folder_apply(root, LauncherId::Nx2Flow, "/other").written);
    CHECK(fs::read(flow + ".pulka.bak") == "fps=on\ngames=/mine\n");
    auto again = games_folder_apply(root, LauncherId::Nx2Flow, "/other");
    CHECK(!again.written && again.edit == GamesEdit::Covered);

    // A file Pulka does not understand stays as it is, with no copy.
    fs::write(flow, "not a setting\n");
    std::remove((flow + ".pulka.bak").c_str());
    auto refused = games_folder_apply(root, LauncherId::Nx2Flow, "/games");
    CHECK(!refused.written && refused.edit == GamesEdit::NotUnderstood);
    CHECK(fs::read(flow) == "not a setting\n");
    CHECK(fs::content_of(flow + ".pulka.bak") == "<none>");
}

void card()
{
    TempDir tmp("launchers");
    const std::string root = tmp.path();
    CHECK(installed_launchers(root).empty());
    fs::write(root + "/switch/seedswap.nro", "x");
    fs::write(root + "/switch/nx2-brerun/nx2-brerun.nro", "x");
    mkdir((root + "/switch/nx2-flow").c_str(), 0755);   // the folder alone is not the launcher
    const auto found = installed_launchers(root);
    CHECK(found.size() == 2);
    if (found.size() == 2) {
        CHECK(found[0].id == LauncherId::SeedSwap);
        CHECK(found[1].id == LauncherId::Nx2BreRun);
    }

    // No SeedSwap config folder: never made.
    CHECK(seedswap_config_path(root) == "");
    auto none = seedswap_apply(root, "/games/");
    CHECK(!none.written);
    struct stat st;
    CHECK(stat((root + "/config").c_str(), &st) != 0);
    CHECK(!seedswap_reads(root, "/games"));
    CHECK(seedswap_reads(root, "/switch/seedswap/nsp"));

    // The older folder is used while the newer one is absent.
    mkdir((root + "/seedswap").c_str(), 0755);
    CHECK(seedswap_config_path(root) == root + "/seedswap/config.ini");
    // The config folder, no file yet: the file is made, with no copy to keep.
    mkdir((root + "/config").c_str(), 0755);
    mkdir((root + "/config/seedswap").c_str(), 0755);
    const std::string ini = root + "/config/seedswap/config.ini";
    CHECK(seedswap_config_path(root) == ini);
    auto first = seedswap_apply(root, "/games/");
    CHECK(first.written && first.edit == SeedSwapEdit::Added);
    CHECK(fs::read(ini) == "dump_dirs=/games\n");
    CHECK(fs::content_of(ini + ".pulka.bak") == "<none>");
    CHECK(seedswap_reads(root, "/games"));
    // Done twice: nothing more to write.
    auto again = seedswap_apply(root, "/games/");
    CHECK(!again.written && again.edit == SeedSwapEdit::Covered);

    // An existing file: its copy is made once, the other lines stay.
    fs::write(ini, "a=1\r\ndump_dirs=/x\r\nb=2\r\n");
    auto second = seedswap_apply(root, "/nx2-flow/games");
    CHECK(second.written);
    CHECK(fs::read(ini) == "a=1\r\ndump_dirs=/x,/nx2-flow/games\r\nb=2\r\n");
    CHECK(fs::read(ini + ".pulka.bak") == "a=1\r\ndump_dirs=/x\r\nb=2\r\n");
    auto third = seedswap_apply(root, "/more");
    CHECK(third.written);
    CHECK(fs::read(ini + ".pulka.bak") == "a=1\r\ndump_dirs=/x\r\nb=2\r\n");   // the first copy stays

    // Too large: untouched, no copy.
    const std::string big = "# " + std::string(5000, 'z') + "\n";
    fs::write(ini, big);
    std::remove((ini + ".pulka.bak").c_str());
    auto large = seedswap_apply(root, "/games");
    CHECK(!large.written && large.edit == SeedSwapEdit::TooLarge);
    CHECK(fs::read(ini) == big);
    CHECK(fs::content_of(ini + ".pulka.bak") == "<none>");
}

void readers()
{
    CHECK(launcher_takes(LauncherId::Nx2Flow, "nsp", true, false) && !launcher_takes(LauncherId::Nx2Flow, "nsp", true, true));
    CHECK(!launcher_takes(LauncherId::Nx2Flow, "nsz", false, false) && !launcher_takes(LauncherId::Nx2BreRun, "xcz", false, false));
    CHECK(launcher_takes(LauncherId::NLauncher, "nup", true, true) && !launcher_takes(LauncherId::NLauncher, "nup", true, false));
    CHECK(launcher_takes(LauncherId::NLauncher, "nsz", false, false));
    CHECK(launcher_takes(LauncherId::SeedSwap, "xcz", true, true) && launcher_takes(LauncherId::Nx2BreRun, "xci", true, false));

    const auto                  all = known_launchers();
    const std::vector<Launcher> flow{ all[1] }, n{ all[2] }, both{ all[1], all[2] };
    CHECK(!parts_choice({}, "auto").folder && !parts_choice({}, "auto").ask);
    CHECK(!parts_choice(flow, "auto").folder && parts_choice(n, "auto").folder);
    CHECK(parts_choice(both, "auto").ask);
    CHECK(parts_choice(both, "n-launcher").folder && !parts_choice(both, "n-launcher").ask);
    CHECK(!parts_choice(n, "nx2-flow").folder);
}
}   // namespace

int main()
{
    readers();
    folders();
    edits();
    covered();
    limits();
    forms();
    games_line();
    games_card();
    card();
    return CHECK_DONE("launchers");
}
