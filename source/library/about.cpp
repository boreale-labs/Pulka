// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/about.hpp"

namespace library
{

About about_of(const Told& nlib, const Sheet& sheet, const info_order::Prefs& prefs)
{
    using info_order::Source;
    const bool  nlib_first = info_order::before(info_order::Kind::Text, Source::Nlib, Source::Server, prefs);
    const Told  none;
    const Sheet nothing;
    const Told&  own = prefs.nlib ? nlib : none;
    const Sheet& served = prefs.server ? sheet : nothing;

    About out;
    const auto take = [nlib_first](auto& to, bool& from_server, const auto& mine, const auto& theirs) {
        from_server = !theirs.empty() && (mine.empty() || !nlib_first);
        to = from_server ? theirs : mine;
    };
    take(out.intro, out.intro_served, own.intro, served.summary);
    take(out.description, out.description_served, own.description, served.description);
    take(out.screenshots, out.screenshots_served, own.screenshots, served.screenshots);
    if (!out.intro_served && !out.intro.empty() && served.summary != out.intro && served.credit("summary")) out.summary = served.summary;
    return out;
}

}   // namespace library
