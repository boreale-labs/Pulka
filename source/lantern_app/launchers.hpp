// The launchers installed on the SD card that run a package placed by
// Pulka (nup_place.hpp), and the one change Pulka may make for one of
// them, after the user agreed: the folder it reads games from (the `dump_dirs`
// of SeedSwap and KaiHEN Game Installer, the `games=` line of nx2-flow's and N Launcher's menu.cfg).
// The paths and file formats were read from the launchers' own sources
// (nx2-flow e4f12c1, N Launcher 675e2d1, 2026-12-31;
// KaiHEN Game Installer f8a7427, 2027-01-01); nothing else of theirs
// is written, and a file Pulka does not understand whole is left as it is.
// NX2 BreRun has no folder setting.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace lantern_app
{

enum class LauncherId
{
    SeedSwap,
    Kgi,   // KaiHEN Game Installer, a fork of SeedSwap
    Nx2Flow,
    NLauncher,
    Nx2BreRun,
};

struct Launcher
{
    LauncherId  id;
    const char* key;    // stable name for logs and settings
    const char* name;   // as the launcher calls itself
    const char* nro;    // from the SD card root
};

// Every launcher Pulka knows, whether installed or not.
const std::vector<Launcher>& known_launchers();

// The ones whose .nro is on the card under `sd_root`, in the order of known_launchers().
std::vector<Launcher> installed_launchers(const std::string& sd_root);

// Whether the launcher, as set on this card, reads `folder` (from the
// card's root): NX2 BreRun scans /Games and /nx2-flow/games; nx2-flow and N
// Launcher the one folder their menu.cfg names, else their own; SeedSwap and
// KaiHEN Game Installer as dump_dirs_reads says.
bool launcher_reads(const std::string& sd_root, LauncherId id, std::string_view folder);

// ---- what each reads -----------------------------------------------------

// Whether the launcher reads a package of `format` ("nup", "nsp", "nsz",
// "xci", "xcz"), and, when it is written in parts, that form of them: numbered
// `.001` files, or a folder holding `00`, `01`... (read in their sources,
// 2026-12-31; none tried on a console).
bool launcher_takes(LauncherId id, std::string_view format, bool split, bool folder_parts);

// The values of the preference that says whose parts to write.
inline constexpr const char* PARTS_FOR[] = { "auto", "nx2-flow", "n-launcher" };

struct PartsChoice
{
    bool folder = false;   // the parts as a folder (L-A.1-4)
    bool ask = false;      // nx2-flow and N Launcher are both there and nothing was chosen
};

// nx2-flow reads numbered parts only, N Launcher a folder only; the others
// read both. `chosen`: one of PARTS_FOR.
PartsChoice parts_choice(const std::vector<Launcher>& installed, std::string_view chosen);

// How a placed file is written, told by its path: "game.nsp", a numbered part
// "game.nsp.001", or a part "game.nsp/00" of a folder.
struct PlacedForm
{
    std::string format;   // "nsp", "nup"... in lower case, "" when none
    bool        split = false;
    bool        folder_parts = false;
};

PlacedForm placed_form(std::string_view path);

// The formats of `files` (paths as placed) the launcher does not read, or not
// in that form of parts, each once, in lower case. Empty: it reads them all.
std::vector<std::string> formats_unread(LauncherId id, const std::vector<std::string>& files);

// The launchers of `installed` that read all of `files`.
std::vector<Launcher> launchers_taking(const std::vector<Launcher>& installed, const std::vector<std::string>& files);

// ---- nx2-flow and N Launcher: games= in menu.cfg -------------------------

// A menu.cfg past this, or with a line their reader would cut (1024 bytes with
// its end), is left alone.
constexpr size_t MENU_CFG_LIMIT = 65536;
constexpr size_t MENU_CFG_MAX_LINE = 1023;

enum class GamesEdit
{
    Changed,         // `content` is the file with games= set to the folder
    Covered,         // the launcher already reads the folder
    NotUnderstood,   // a line that is neither a comment nor key=value, two games=, a BOM, a byte no text holds...
    TooLarge,        // past MENU_CFG_LIMIT
    BadFolder,       // nothing usable in `folder`
};

struct GamesResult
{
    GamesEdit   edit = GamesEdit::BadFolder;
    std::string content;   // the new file, when Changed
    std::string before;    // the folder the launcher reads now (its own when the file names none)
};

// `file` (menu.cfg as it is, "" when there is none) with games= set to
// `folder`; `own` is the launcher's folder when the file names none. Pure: the
// other lines, their order and their line endings stay as they are.
GamesResult set_games_folder(std::string_view file, std::string_view folder, std::string_view own);

// Where the launcher's menu.cfg is, from the SD root; "" when its folder is
// not there (it is never made). The file itself may not be there yet. "" for
// a launcher that has no such setting.
std::string menu_cfg_path(const std::string& sd_root, LauncherId id);

// The folder the launcher reads when menu.cfg names none; "" without one.
std::string_view own_games_folder(LauncherId id);

// What setting `folder` would do to the launcher's menu.cfg on this card.
// Nothing is written.
GamesResult games_folder_check(const std::string& sd_root, LauncherId id, std::string_view folder);

struct GamesApplied
{
    GamesEdit   edit = GamesEdit::BadFolder;
    bool        written = false;
    std::string why;   // English, for a log, when nothing was written for a reason that is not "covered"
};

// Sets games= to `folder`: a copy "menu.cfg.pulka.bak" first (once, never over
// an earlier copy), the folder made when it is not there (N Launcher ignores a
// folder that does not exist), then the file written through a temporary and
// renamed. No file is moved or deleted.
GamesApplied games_folder_apply(const std::string& sd_root, LauncherId id, const std::string& folder);

// ---- SeedSwap and KaiHEN Game Installer: dump_dirs -----------------------
// The second reads its config.ini as the first does (the same code), from its
// own folder; the limits below are both's.

// They read this many bytes of config.ini, no more, and a value of at most
// MAX_VALUE bytes holding at most MAX_DIRS folders.
constexpr size_t DUMP_DIRS_READ_LIMIT = 4096;
constexpr size_t DUMP_DIRS_MAX_VALUE = 1023;
constexpr size_t DUMP_DIRS_MAX_DIRS = 32;

// A folder as `dump_dirs` keeps it: a leading "sd:" or "sdmc:"
// dropped, "\" read as "/", the trailing "/" dropped, "/" in front; "" when
// there is nothing left, or a character a list cannot hold (a comma, a
// control character).
std::string card_folder(std::string_view folder);

enum class DumpDirsEdit
{
    Added,        // `content` is the file with the folder in dump_dirs
    Covered,      // the launcher already reads the folder: nothing to change
    TooLarge,     // the file (or the result) goes past what is read
    ValueTooLong, // the value would pass 1023 bytes
    TooManyDirs,  // the value would pass 32 folders
    BadFolder,    // nothing usable in `folder`
};

struct DumpDirsResult
{
    DumpDirsEdit edit = DumpDirsEdit::BadFolder;
    std::string  content;   // the new file, when Added
};

// `file` (config.ini as it is) with `folder` added to dump_dirs. Pure: the
// other lines, their order and their line endings stay as they are; the first
// dump_dirs line is the one the launcher keeps, so it is the one that changes; no
// such line: one is added at the end, ended as the file's lines are.
DumpDirsResult add_dump_dir(LauncherId id, std::string_view file, std::string_view folder);

// Where the launcher's config.ini is, from the SD root, when its folder is
// there (it is never made): SD:/config/seedswap/, else the older SD:/seedswap/;
// SD:/config/kgi/ for KaiHEN Game Installer. "" otherwise, and for a launcher
// without such a setting. The file itself may not be there yet.
std::string dump_dirs_config_path(const std::string& sd_root, LauncherId id);

// Whether the launcher, as configured on this card, already reads `folder`
// (from the card's root, "/games/"). Missing file: only its built-in folder.
bool dump_dirs_reads(const std::string& sd_root, LauncherId id, const std::string& folder);

struct DumpDirsApplied
{
    DumpDirsEdit edit = DumpDirsEdit::BadFolder;
    bool         written = false;
    std::string  why;   // English, for a log, when nothing was written for a reason that is not "covered"
};

// Adds `folder` to the config.ini in use: a copy "config.ini.pulka.bak"
// first (once, never over an earlier copy), then the file written through a
// temporary and renamed. Nothing is written when the launcher has no config
// folder, when the edit is refused, or when it is not needed.
DumpDirsApplied dump_dirs_apply(const std::string& sd_root, LauncherId id, const std::string& folder);

}   // namespace lantern_app
