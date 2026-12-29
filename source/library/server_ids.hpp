// server_ids — what Pulka keeps by a server's id, written again under the id
// the server has in the list every Boréale app shares, when another app had
// added it first (lantern_sign_in_flow::share_servers()): the download queue,
// seen.json, the servers chosen in config.json, the kept catalogue and what
// the console gives for it. A file of a newer schema is left as it is.
//
// Migration: goes with share_servers(), from 2027-06 on. Plain C++ for the
// host tests (tests/server_ids).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace library
{

// (the id Pulka knew a server by, the one it has now).
using ServerIds = std::vector<std::pair<std::string, std::string>>;

// `data_dir`: this app's folder; `cache_dir`: its cache. Once at start-up,
// before any of those files is read.
void carry_server_ids(const std::string& data_dir, const std::string& cache_dir, const ServerIds& ids);

}   // namespace library
