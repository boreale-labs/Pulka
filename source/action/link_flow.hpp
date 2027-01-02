// link_flow — Pulka's side of the Boréale remote link: while the agent
// that holds the console's broker connection runs (the PlayGuard agent's
// `bl:link` service, boreale-link's bl_relay_nx), Pulka hands it its
// `state` document (link/link_state) to publish under
// boreale/<id>/pulka/, and takes back the orders for its module (the
// pause and resume buttons). Without an agent nothing is published: Pulka opens no
// connection of its own yet.
//
// Everything runs on the UI thread, one turn a second: the session is opened
// when the agent answers (looked for again every 15 s), the document rebuilt
// every 5 s and when an order was applied, and sent when it changed. A call
// that fails because the agent went away ends the session; Pulka looks
// for the agent again. A retained order is cleared on the broker once taken,
// so a reconnection does not replay it.
//
// An order received from a broker on the Internet without TLS is confirmed on
// the console before it is carried out (BL_RELAY_FEATURE_CONFIRMS).
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

namespace link_flow
{

// Starts the turns (once, when the main screen is up).
void start();

// While the agent is being installed, updated or stopped, Pulka leaves it
// alone: its session closes and none opens until `hold(false)`
// (boreale-kit's agent_manage_flow). The turns look for the agent again
// right away when it ends, whether it came back or not.
void hold(bool on);

// Pulka quits: the session is given back to the agent. The next homebrew runs
// in the same process, so one left open stays so, and the agent refuses
// Pulka's own next start (`already-open`).
void stop();

// The broker is reached without TLS through an agent that asks before no order:
// one from before BL_RELAY_FEATURE_CONFIRMS, to update. False with no session.
bool agent_old();

}   // namespace link_flow
