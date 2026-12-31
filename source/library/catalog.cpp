// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/catalog.hpp"

#include <algorithm>
#include <cstdio>
#include <cctype>
#include <cstdlib>

namespace library
{

std::string display_text(const std::string& s, size_t max)
{
    // Each character decoded: an invalid sequence (a stray continuation
    // byte, an overlong form, a surrogate, past U+10FFFF, cut short) becomes
    // U+FFFD, a control character a space; the text stops before the
    // character that would pass `max` bytes.
    std::string out;
    size_t      i = 0;
    while (i < s.size()) {
        const unsigned char c = (unsigned char)s[i];
        size_t              n = c < 0x80 ? 1 : c >= 0xc2 && c <= 0xdf ? 2 : c >= 0xe0 && c <= 0xef ? 3 : c >= 0xf0 && c <= 0xf4 ? 4 : 0;
        bool                ok = n > 0 && i + n <= s.size();
        uint32_t            cp = n == 1 ? c : n == 2 ? c & 0x1f : n == 3 ? c & 0x0f : c & 0x07;
        for (size_t k = 1; ok && k < n; k++) {
            const unsigned char cc = (unsigned char)s[i + k];
            if ((cc & 0xc0) != 0x80) ok = false;
            cp = cp << 6 | (cc & 0x3f);
        }
        if (ok && ((n == 3 && (cp < 0x800 || (cp >= 0xd800 && cp <= 0xdfff))) || (n == 4 && (cp < 0x10000 || cp > 0x10ffff))))
            ok = false;
        std::string ch;
        if (!ok) {
            ch = "\xef\xbf\xbd";
            n = 1;
        } else if (cp < 32 || cp == 127) {
            ch = " ";
        } else {
            ch = s.substr(i, n);
        }
        if (out.size() + ch.size() > max) break;
        out += ch;
        i += n;
    }
    return out;
}

std::string display_lines(const std::string& s, size_t max)
{
    std::string out;
    size_t      at = 0;
    while (at < s.size() && out.size() < max) {
        const size_t end = std::min(s.find('\n', at), s.size());
        const size_t text = end > at && s[end - 1] == '\r' ? end - 1 : end;   // a web form ends its lines with \r\n
        const std::string line = display_text(s.substr(at, text - at), max - out.size());
        out += line;
        if (end < s.size() && out.size() < max) out += '\n';
        at = end + 1;
    }
    return out;
}

std::string resolve(const std::string& base, const std::string& ref)
{
    auto https = [](const std::string& u) { return u.size() > 8 && u.starts_with("https://") ? u : std::string(); };
    if (ref.empty()) return "";
    // From a server reached in http://, its own files only: an http:// address of
    // another origin is dropped, as any is when the server is reached in https://.
    const bool        plain = base.starts_with("http://");
    const size_t      start = plain ? 7 : 8;
    const size_t      host_end = base.size() > start ? base.find_first_of("/?#", start) : std::string::npos;
    const std::string origin = base.substr(0, host_end);
    auto own = [&](const std::string& u) {
        return plain && origin.size() > start && u.starts_with(origin) &&
                       (u.size() == origin.size() || u[origin.size()] == '/' || u[origin.size()] == '?' || u[origin.size()] == '#')
                   ? u
                   : std::string();
    };
    // Any scheme of its own: https, or http on the server's own origin.
    const size_t colon = ref.find(':');
    const size_t slash = ref.find('/');
    if (colon != std::string::npos && (slash == std::string::npos || colon < slash)) {
        std::string scheme = ref.substr(0, colon);
        std::transform(scheme.begin(), scheme.end(), scheme.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        if (scheme == "https") return https("https" + ref.substr(colon));
        return scheme == "http" ? own("http" + ref.substr(colon)) : "";
    }
    if (!plain && !base.starts_with("https://")) return "";
    if (origin.size() <= start) return "";
    if (ref.starts_with("//")) return plain ? own("http:" + ref) : https("https:" + ref);
    std::string path;
    if (ref[0] == '/') {
        path = ref;
    } else {
        std::string base_path = host_end == std::string::npos ? "/" : base.substr(host_end);
        const size_t q = base_path.find_first_of("?#");
        if (q != std::string::npos) base_path.resize(q);
        if (base_path.empty() || base_path[0] != '/') base_path = "/" + base_path;
        path = base_path.substr(0, base_path.find_last_of('/') + 1) + ref;
    }
    // "." and ".." of the path (its query left as it is).
    std::string query;
    const size_t q = path.find_first_of("?#");
    if (q != std::string::npos) {
        query = path.substr(q);
        path.resize(q);
    }
    std::vector<std::string> parts;
    size_t                   at = 1;
    while (at <= path.size()) {
        const size_t next = path.find('/', at);
        const std::string seg = path.substr(at, next == std::string::npos ? std::string::npos : next - at);
        if (seg == "..") {
            if (!parts.empty()) parts.pop_back();
        } else if (seg != ".") {
            parts.push_back(seg);
        }
        if (next == std::string::npos) break;
        at = next + 1;
    }
    std::string out = origin;
    for (const std::string& p : parts)
        out += "/" + p;
    if (parts.empty()) out += "/";
    return plain ? own(out + query) : https(out + query);
}

namespace
{
constexpr uint64_t EDITION_PART = 0x1fff, EDITION_PAST = 0x800, EDITION_SHIFT = 0x03ull << 56;
}

bool is_edition(uint64_t title_id)
{
    const uint64_t low = title_id & EDITION_PART;
    return (title_id >> 56) == 0x04 && low != 0 && low < EDITION_PAST;
}

bool switch2_title(uint64_t title_id)
{
    return (title_id >> 56) == 0x04;
}

namespace
{
bool s_installs = true;
}

void set_console_installs(bool installs) { s_installs = installs; }

bool console_installs() { return s_installs; }

bool Item::placed() const
{
    return format == "nup" || (!s_installs && for_launcher);
}

// A `nup` is the Switch 2 launchers' format.
bool Item::switch2_only() const
{
    return format == "nup" || switch2_title(title_id);
}

uint64_t first_edition_of(uint64_t game)
{
    return game + EDITION_SHIFT + 1;
}

uint64_t last_edition_of(uint64_t game)
{
    return game + EDITION_SHIFT + EDITION_PAST - 1;
}

Kind kind_of(uint64_t title_id)
{
    if (!title_id) return Kind::Unknown;
    if (is_edition(title_id)) return Kind::Base;
    if ((title_id >> 12) & 1) return Kind::Dlc;
    if ((title_id & 0xfff) == 0x800) return Kind::Update;
    if ((title_id & 0xfff) == 0) return Kind::Base;
    return Kind::Unknown;
}

uint64_t base_of(uint64_t title_id)
{
    if (is_edition(title_id)) return (title_id & ~EDITION_PART) - EDITION_SHIFT;
    switch (kind_of(title_id)) {
    case Kind::Update: return title_id & ~0xfffull;
    case Kind::Dlc: return (title_id & ~0xfffull) ^ 0x1000;
    default: return title_id;
    }
}

const Credit* Sheet::credit(std::string_view about) const
{
    for (const Credit& c : this->credits)
        if (c.about == about) return &c;
    return nullptr;
}

std::string license_words(const std::string& id)
{
    if (!id.starts_with("CC-")) return id;
    std::string out = id;
    out[2] = ' ';
    if (const size_t version = out.rfind('-'); version != std::string::npos && version + 1 < out.size() && out[version + 1] >= '0' && out[version + 1] <= '9')
        out[version] = ' ';
    return out;
}

std::string short_address(const std::string& url)
{
    std::string out = url;
    if (out.starts_with("https://")) out.erase(0, 8);   // an http:// one is shown whole
    if (out.starts_with("www.")) out.erase(0, 4);
    if (out.ends_with("/")) out.pop_back();
    return out;
}

std::string credit_words(const Credit& credit)
{
    std::string out = credit.source;
    if (!credit.license.empty()) out += " \u00B7 " + license_words(credit.license);
    if (!credit.url.empty()) out += " \u00B7 " + short_address(credit.url);
    return out;
}

void merge_sheet(Sheet& into, const Sheet& from)
{
    // A field's credits come with it, never another server's.
    const auto credit = [&](std::string_view about) {
        for (const Credit& c : from.credits)
            if (c.about == about && into.credits.size() < MAX_CREDITS && std::ranges::find(into.credits, c) == into.credits.end())
                into.credits.push_back(c);
    };
    const auto take = [&](auto& mine, const auto& theirs, std::string_view about) {
        if (!mine.empty() || theirs.empty()) return;
        mine = theirs;
        if (!about.empty()) credit(about);
    };
    take(into.banner_url, from.banner_url, "banner");
    take(into.summary, from.summary, "summary");
    take(into.description, from.description, "description");
    take(into.screenshots, from.screenshots, "screenshots");
    take(into.scores, from.scores, "scores");
    take(into.similar, from.similar, "");
    take(into.also_on, from.also_on, "");
    if (!into.popularity) into.popularity = from.popularity;
    credit("icon");   // the icon shown may be either server's
}

int64_t posix_time(const std::string& iso)
{
    int y, mo, d, h, mi, s;
    if (std::sscanf(iso.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &s) != 6 || mo < 1 || mo > 12 || d < 1 || d > 31)
        return 0;
    // Days since 1970-01-01 of the proleptic Gregorian date (Hinnant's algorithm).
    y -= mo <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const int64_t yoe = y - era * 400;
    const int64_t doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return ((era * 146097 + doe - 719468) * 24 + h) * 3600 + mi * 60 + s;
}

}   // namespace library
