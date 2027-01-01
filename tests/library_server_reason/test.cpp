// library/server_reason.cpp: what the client writes down of a server it could not read, as words
// everyone reads.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#include "check.h"
#include "library/server_reason.hpp"

using library::reason_key;

int main()
{
    // No answer, whatever the transport says of it
    CHECK(reason_key("transport: simulated: no connection") == library::NO_ANSWER);
    CHECK(reason_key("transport: Could not resolve host: shelf.example") == library::NO_ANSWER);
    CHECK(reason_key("transport: Timeout was reached") == library::NO_ANSWER);
    CHECK(reason_key("transport") == library::NO_ANSWER);
    // Its key is not the one trusted
    CHECK(reason_key("transport: SSL certificate problem: self-signed certificate") == "pulka/library/not_trusted");
    CHECK(reason_key("refused: simulated: the server's key is not the one pinned") == "pulka/library/not_trusted");
    // In maintenance, whatever its operator wrote
    CHECK(reason_key("maintenance: a larger disk, no connection until then") == "pulka/library/why_maintenance");
    CHECK(library::in_maintenance("maintenance: a larger disk"));
    CHECK(!library::in_maintenance("transport: maintenance: none"));
    CHECK(!library::in_maintenance(""));
    // It answered, and refused or could not
    CHECK(reason_key("protocol: HTTP 503") == "pulka/downloads/cause/server");
    CHECK(reason_key("protocol: HTTP 403") == "pulka/downloads/cause/auth");
    CHECK(reason_key("the server closed this console's session: sign in again") == "pulka/pairing/closed");
    CHECK(reason_key("not paired") == "pulka/pairing/not_paired");
    // Nothing a player can read in it
    CHECK(reason_key("invalid_response: apps.items[3].id is missing") == "pulka/library/why_unreadable");
    CHECK(reason_key("invalid_response: connection is not a member") == "pulka/library/why_unreadable");
    CHECK(reason_key("limit: the document is too large") == "pulka/library/why_unreadable");
    CHECK(reason_key("the server lists its apps in a newer version than this one reads") == "pulka/library/why_newer");
    CHECK(reason_key("the account is in a newer version than this one reads") == "pulka/library/why_newer");
    CHECK(reason_key("this server does not offer it") == "pulka/library/why_not_offered");
    // What a server requires is not agreed to: the kit's own words for one no longer called, and Pulka's for one that holds it.
    CHECK(reason_key(library::TERMS_REFUSED) == "pulka/library/why_terms_refused");
    CHECK(reason_key(library::TERMS_HELD) == "pulka/library/why_terms_held");
    CHECK(library::terms_owed(library::TERMS_HELD) && library::terms_owed(library::TERMS_REFUSED) && !library::terms_owed("transport: timeout"));
    // A required service turned off is no refused agreement: the kit's words again.
    CHECK(reason_key(library::SERVICE_OFF) == "pulka/library/why_service_off" && !library::terms_owed(library::SERVICE_OFF));
    CHECK(reason_key(library::SAVES_CLOSED) == "pulka/library/why_saves_closed");
    CHECK(reason_key(library::SUSPENDED) == "pulka/library/why_suspended");
    // Not the client's: left as they are
    CHECK(reason_key("").empty());
    CHECK(reason_key("Not signed in").empty());
    CHECK(reason_key("storage: the SD card is full").empty());
    CHECK(reason_key("La sauvegarde n'a pas pu \u00eatre lue : connection").empty());
    return CHECK_DONE("library_server_reason");
}
