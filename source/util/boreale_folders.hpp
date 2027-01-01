// boreale_folders — Pulka's files follow it from sd:/config/pulka/ to
// sd:/config/boreale/pulka/ (boreale-kit's util/app_rename::relocate(), and
// util/app_nro for the .nro). What is left to the app: the full paths it kept
// under the earlier folder, and the shared agent while PlayGuard has not moved
// its own files yet. No console call: host-tested (tests/boreale_folders).
//
// Goes with the first release after Pulka 1.0.0 (workbench plans/pulka/suivi.md).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <cstddef>
#include <string>

namespace boreale_folders
{

// The files of `data_dir` that name `from` (the folder before) in full name
// `data_dir` instead: the settings (the theme chosen), the other JSON files at
// its root and the user's theme files. Returns the files rewritten; one that
// cannot be written is left as it is, and said.
size_t rewrite_paths(const std::string& data_dir, const std::string& from);

// Whether PlayGuard still has in `from` what the new agent reads in `to`
// (boreale-link's agent_home, the same files): the agent then holds its rules
// back until PlayGuard is opened, so Pulka does not change it meanwhile.
bool agent_waits(const std::string& from, const std::string& to);

}   // namespace boreale_folders
