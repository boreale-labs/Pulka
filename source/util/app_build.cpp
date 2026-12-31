// Copyright (C) 2026 JigSawFr, (C) 2026 Taylor.  GPLv3-or-later (see LICENSE).
#include "util/app_build.hpp"

namespace app_build
{
std::string text(bool release, const std::string& version, const std::string& leads_to, int pr,
                 const std::string& commit, size_t max_size)
{
    const std::string plus = commit.empty() ? "" : "+" + commit;
    if (release) {
        if (version.size() + plus.size() < max_size) return version + plus;
        return version.size() < max_size ? version : "";
    }
    const std::string base = (leads_to.empty() ? version : leads_to) + "-dev";
    const std::string dot  = pr > 0 ? "." + std::to_string(pr) : "";
    for (const std::string& candidate : {base + dot + plus, base + plus, base})
        if (candidate.size() < max_size) return candidate;
    return version.size() < max_size ? version : "";
}
}
