// server_reason — why a server could not be read or did not do what was asked, from what
// the client wrote down (lantern_kit::plain: English, "transport: …"), as the key of words
// everyone reads. What it wrote stays in the journal.
//
// Plain C++ for the host tests (tests/library_server_reason).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <string>

namespace library
{

// The server did not answer: the one the player can do something about.
inline constexpr const char* NO_ANSWER = "pulka/library/why_no_answer";

// Not failures: what the server requires of this app is not agreed to (SPEC.md § 5.10).
// The first is the kit's own words for a server it no longer calls (Connected::why).
inline constexpr const char* TERMS_REFUSED = "what this server requires was refused";
inline constexpr const char* TERMS_HELD = "agreement: the server requires more than was agreed to";
// A service it requires was turned off: nothing failed either (the kit's words, as above).
inline constexpr const char* SERVICE_OFF = "a service this server requires was turned off";
// The server takes no new saves (SPEC.md § 5.12); those it has stay.
inline constexpr const char* SAVES_CLOSED = "the server takes no new saves";
inline bool terms_owed(const std::string& why) { return why == TERMS_REFUSED || why == TERMS_HELD; }

// The kit's words for an access the server suspended (lantern_kit/session, sign_in).
inline constexpr const char* SUSPENDED = "the server suspended this console's access";

// The i18n key that says it, "" when `why` is none of the client's own: words already chosen
// for the screen, or an error nothing better can be said of.
std::string reason_key(const std::string& why);

// Its server is in maintenance: nothing failed, it is asked again when that is over.
inline bool in_maintenance(const std::string& why) { return why.starts_with("maintenance:"); }

}   // namespace library
