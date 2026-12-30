// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "download/recovery.hpp"
#include "library/server_reason.hpp"

#include <algorithm>
#include <cctype>

#include "util/klog.hpp"

namespace download
{
namespace
{
std::string lower(std::string s)
{
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

// "HTTP 404" → 404; 0 for none.
int http_status(const std::string& why)
{
    const size_t at = why.find("HTTP ");
    if (at == std::string::npos) return 0;
    int status = 0;
    for (size_t i = at + 5; i < why.size() && i < at + 8 && std::isdigit((unsigned char)why[i]); i++)
        status = status * 10 + (why[i] - '0');
    return status >= 100 && status <= 599 ? status : 0;
}

// "https://host:port/path/" → "https://host:port/path".
std::string trimmed(std::string base)
{
    while (!base.empty() && base.back() == '/') base.pop_back();
    return base;
}

// The scheme, host and port of an address.
std::string origin(const std::string& url)
{
    const size_t scheme = url.find("://");
    if (scheme == std::string::npos) return "";
    const size_t path = url.find('/', scheme + 3);
    return lower(path == std::string::npos ? url : url.substr(0, path));
}
}   // namespace

const char* const SERVER_GONE = "the library server was removed";

static Cause classify(const std::string& why, bool unsigned_content);

Cause cause_of(const std::string& why, bool unsigned_content)
{
    const Cause c = classify(why, unsigned_content);
    klog::verbose("download", "failure classified as {} (http status {})", cause_name(c), http_status(why));
    return c;
}

static Cause classify(const std::string& why, bool unsigned_content)
{
    if (unsigned_content) return Cause::Unsigned;
    if (why == SERVER_GONE) return Cause::ServerGone;
    if (why.starts_with("maintenance:")) return Cause::Maintenance;   // lantern_kit::plain(); then its operator's words, whatever they are
    if (why.starts_with("queued:")) return Cause::Queued;
    if (library::terms_owed(why)) return Cause::Terms;
    if (why.starts_with("away:")) return Cause::Away;
    const std::string w = lower(why);
    if (w.contains("not enough free space")) return Cause::NoSpace;
    const int status = http_status(why);
    if (status == 401 || status == 403 || status == 407) return Cause::Auth;
    if (status == 404 || status == 410) return Cause::Gone;
    if (status == 429 || status >= 500) return Cause::Server;
    if (w.contains("pinned public key") || w.contains("certificate") || w.contains("ssl")) return Cause::Certificate;
    if (w.starts_with("integrity") || w.contains("sha-256 differs") || w.contains("came out shorter") || w.contains("does not decompress") ||
        w.contains("more decompressed data") || w.contains("cut short") || w.contains("differs from what the content meta"))
        return Cause::Corrupt;
    static const char* const NETWORK[] = { "resolve", "connect", "timed out", "timeout", "too slow", "reset",
                                           "recv failure", "send failure", "empty reply", "transfer closed",
                                           "connection", "network", "unreachable", "range came out short" };
    for (const char* n : NETWORK)
        if (w.contains(n)) return Cause::Network;
    return Cause::Other;
}

const char* cause_name(Cause c)
{
    switch (c) {
    case Cause::Maintenance: return "maintenance";
    case Cause::Queued: return "queued";
    case Cause::Away: return "away";
    case Cause::Network: return "network";
    case Cause::Server: return "server";
    case Cause::Auth: return "auth";
    case Cause::Gone: return "gone";
    case Cause::Certificate: return "certificate";
    case Cause::NoSpace: return "no_space";
    case Cause::Corrupt: return "corrupt";
    case Cause::Unsigned: return "unsigned";
    case Cause::ServerGone: return "server_gone";
    case Cause::Terms: return "terms";
    case Cause::Other: break;
    }
    return "other";
}

std::optional<int> retry_delay(Cause c, int attempts)
{
    static const int DELAYS[RETRIES] = { 10, 30, 120 };
    if (attempts < 0) attempts = 0;
    if (!no_answer(c)) {
        klog::verbose("download", "retry: none for a {} failure", cause_name(c));
        return std::nullopt;
    }
    if (attempts >= RETRIES) {
        klog::debug("download", "retry: {} attempts made, giving up", attempts);
        return std::nullopt;
    }
    klog::debug("download", "retry: attempt {} of {} in {} s ({} failure)", attempts + 1, RETRIES, DELAYS[attempts], cause_name(c));
    return std::optional<int>(DELAYS[attempts]);
}

std::vector<Remedy> remedies(Cause c, const Situation& s)
{
    std::vector<Remedy> out;
    switch (c) {
    case Cause::Maintenance:
    case Cause::Queued:
    case Cause::Terms:
    case Cause::Away:
    case Cause::Network:
    case Cause::Server:
        out.push_back(Remedy::Retry);
        if (s.server_known && s.other_address) out.push_back(Remedy::OtherAddress);
        break;
    case Cause::Auth:
    case Cause::Certificate:
        if (s.server_known) out.push_back(Remedy::EditServer);
        out.push_back(Remedy::Retry);
        break;
    case Cause::Gone:
        if (s.server_known) out.push_back(Remedy::FindAgain);
        out.push_back(Remedy::Retry);
        break;
    case Cause::Unsigned:
        out.push_back(Remedy::InstallAnyway);
        break;
    case Cause::ServerGone:
        break;
    case Cause::NoSpace:
        out.push_back(Remedy::Retry);
        if (s.on_sd) out.push_back(Remedy::InternalMemory);
        break;
    case Cause::Corrupt:
    case Cause::Other:
        out.push_back(Remedy::Retry);
        break;
    }
    return out;
}

std::string rebase(const std::string& url, const std::string& from, const std::string& to)
{
    const std::string f = trimmed(from), t = trimmed(to);
    if (f.empty() || t.empty() || origin(f).empty() || origin(t).empty()) {
        klog::debug("download", "rebase: an address is empty or has no origin");
        return "";
    }
    // Under the address with its path: the rest kept.
    if (lower(url.substr(0, f.size())) == lower(f) && (url.size() == f.size() || url[f.size()] == '/')) {
        klog::verbose("download", "rebase: under the old address, path kept");
        return t + url.substr(f.size());
    }
    // Else the same host, another path: its origin swapped.
    const std::string o = origin(url);
    if (o.empty() || o != origin(f)) {
        klog::debug("download", "rebase: the address is not on the old origin");
        return "";
    }
    klog::verbose("download", "rebase: same origin, origin swapped");
    return origin(t) + url.substr(o.size());
}

bool installed_already(const Job& job, const std::map<uint64_t, uint32_t>& installed)
{
    if (!job.title_id || job.force || job.place) return false;   // a placed package is not on the console's list
    const auto it = installed.find(job.title_id);
    if (it == installed.end()) return false;
    const bool done = !job.version || it->second >= *job.version;
    klog::debug("download", "installed already? {:016X}: installed v{}, wanted {} -> {}", job.title_id, it->second,
                job.version ? (long long)*job.version : -1LL, done);
    return done;
}

long find_again(const Job& job, const std::vector<library::Item>& items)
{
    if (!job.title_id) {
        klog::debug("download", "find again: the job has no title id");
        return -1;
    }
    long by_name = -1;
    for (size_t i = 0; i < items.size(); i++) {
        const library::Item& it = items[i];
        if (it.title_id != job.title_id || it.url.empty()) continue;
        if (job.version && it.has_version && it.version == *job.version) {
            klog::debug("download", "find again: {:016X} v{} found at item {}", job.title_id, it.version, i);
            return (long)i;
        }
        if (!job.version && by_name < 0) by_name = (long)i;
    }
    klog::debug("download", "find again: {:016X} {} among {} items", job.title_id, by_name >= 0 ? "found without a version" : "not found",
                items.size());
    return by_name;
}

}   // namespace download
