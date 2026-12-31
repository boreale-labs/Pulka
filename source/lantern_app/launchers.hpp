// The launchers installed on the SD card that run a NUP package placed by
// Pulka (nup_place.hpp), and the one change Pulka may make for one of
// them: SeedSwap's `dump_dirs` setting. The paths and the file format were
// read from the launchers' own sources and README files (2026-12-21); nothing
// else of theirs is written (nx2-flow, N Launcher and NX2 BreRun keep their
// folder setting in files whose format is not documented).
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

// Whether the launcher reads `folder` (from the card's root) without the user
// choosing it in the launcher: NX2 BreRun scans /Games and /nx2-flow/games,
// nx2-flow reads /nx2-flow/games until told otherwise; N Launcher asks for
// its folder in its own menu; SeedSwap is a case of its own (below).
bool launcher_reads(LauncherId id, std::string_view folder);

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

// ---- SeedSwap: dump_dirs ------------------------------------------------

// SeedSwap reads this many bytes of config.ini, no more, and a value of at most
// MAX_VALUE bytes holding at most MAX_DIRS folders.
constexpr size_t SEEDSWAP_READ_LIMIT = 4096;
constexpr size_t SEEDSWAP_MAX_VALUE = 1023;
constexpr size_t SEEDSWAP_MAX_DIRS = 32;

// A folder as SeedSwap's `dump_dirs` keeps it: a leading "sd:" or "sdmc:"
// dropped, "\" read as "/", the trailing "/" dropped, "/" in front; "" when
// there is nothing left, or a character a list cannot hold (a comma, a
// control character).
std::string seedswap_folder(std::string_view folder);

enum class SeedSwapEdit
{
    Added,        // `content` is the file with the folder in dump_dirs
    Covered,      // SeedSwap already reads the folder: nothing to change
    TooLarge,     // the file (or the result) goes past what SeedSwap reads
    ValueTooLong, // the value would pass 1023 bytes
    TooManyDirs,  // the value would pass 32 folders
    BadFolder,    // nothing usable in `folder`
};

struct SeedSwapResult
{
    SeedSwapEdit edit = SeedSwapEdit::BadFolder;
    std::string  content;   // the new file, when Added
};

// `file` (config.ini as it is) with `folder` added to dump_dirs. Pure: the
// other lines, their order and their line endings stay as they are; the first
// dump_dirs line is the one SeedSwap keeps, so it is the one that changes; no
// such line: one is added at the end, ended as the file's lines are.
SeedSwapResult seedswap_add_dump_dir(std::string_view file, std::string_view folder);

// Where SeedSwap's config.ini is, from the SD root: SD:/config/seedswap/ when
// that folder exists, else the older SD:/seedswap/; "" when neither does (the
// folder is never made). The file itself may not be there yet.
std::string seedswap_config_path(const std::string& sd_root);

// Whether SeedSwap, as configured on this card, already reads `folder`
// (from the card's root, "/games/"). Missing file: only its built-in folders.
bool seedswap_reads(const std::string& sd_root, const std::string& folder);

struct SeedSwapApplied
{
    SeedSwapEdit edit = SeedSwapEdit::BadFolder;
    bool         written = false;
    std::string  why;   // English, for a log, when nothing was written for a reason that is not "covered"
};

// Adds `folder` to the config.ini in use: a copy "config.ini.pulka.bak"
// first (once, never over an earlier copy), then the file written through a
// temporary and renamed. Nothing is written when SeedSwap has no config
// folder, when the edit is refused, or when it is not needed.
SeedSwapApplied seedswap_apply(const std::string& sd_root, const std::string& folder);

}   // namespace lantern_app
