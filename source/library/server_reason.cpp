// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "library/server_reason.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "download/recovery.hpp"

namespace library
{
namespace
{
using download::Cause;

// "<category>: <detail>": the category when it is one of the SDK's about a server
// (lantern::category_name; storage, memory and usage are the console's own trouble).
std::string_view category_of(std::string_view why)
{
    static constexpr std::array<std::string_view, 8> NAMES = { "protocol", "transport", "invalid_response", "limit",
                                                               "integrity", "signature", "refused", "unsupported" };
    const std::string_view name = why.substr(0, why.find(':'));
    return std::ranges::contains(NAMES, name) ? name : "";
}
}   // namespace

std::string reason_key(const std::string& why)
{
    if (why == TERMS_REFUSED) return "pulka/library/why_terms_refused";
    if (why == TERMS_HELD) return "pulka/library/why_terms_held";
    if (why == SERVICE_OFF) return "pulka/library/why_service_off";
    if (why == SAVES_CLOSED) return "pulka/library/why_saves_closed";
    if (why == SUSPENDED) return "pulka/library/why_suspended";
    if (why == "not paired") return "pulka/pairing/not_paired";
    if (why.starts_with("the server closed this console's session")) return "pulka/pairing/closed";
    if (why.ends_with("in a newer version than this one reads")) return "pulka/library/why_newer";
    if (why == "this server does not offer it") return "pulka/library/why_not_offered";
    if (in_maintenance(why)) return "pulka/library/why_maintenance";
    const std::string_view category = category_of(why);
    if (category.empty()) return "";
    if (category == "unsupported") return "pulka/library/why_not_offered";
    if (category == "transport" || category == "protocol" || category == "refused") {
        const Cause cause = download::cause_of(why);
        if (cause == Cause::Certificate || (category == "refused" && why.contains("key"))) return "pulka/library/not_trusted";
        if (cause == Cause::Server || cause == Cause::Auth) return std::string("pulka/downloads/cause/") + download::cause_name(cause);
        if (category == "transport") return NO_ANSWER;
    }
    return "pulka/library/why_unreadable";
}

}   // namespace library
