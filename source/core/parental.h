// core/parental — the console's "communicating with others" restriction, read,
// and its PIN screen, for the changes PlayGuard's code guards
// (action/parent_code). Pulka never changes a parental control or lifts a
// restriction (that is the console's own, or PlayGuard's).
// pctl on the Switch, PULKA_SIM_COMM and PULKA_SIM_PIN on the desktop
// (sim/sim_parental.cpp). The restriction's callers go through util/free_comm,
// which decides.
// Copyright (C) 2026 JigSawFr.  GPLv3-or-later (see LICENSE).
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool     setting_ok;    // the setting was read ...
    bool     restricted;    // ... and it restricts communicating with others
    bool     lifted_ok;     // whether the PIN lifted the restrictions was read ...
    bool     lifted;        // ... and it did, for now
    uint32_t rc;            // the first call that failed, 0 when none did
} CoreFreeComm;

// Opens its own session and closes it before it returns: pctl:a takes a
// single one, and the system's PIN screen needs it.
void core_free_comm_read(CoreFreeComm *out);

typedef enum {
    CorePin_None,       // the console has no parental-control PIN: nothing to ask
    CorePin_Entered,    // typed in the system's PIN screen
    CorePin_Refused,    // the screen cancelled
    CorePin_Failed,     // it could not be asked: `rc` says why
} CorePin;

// Opens the system's own PIN screen: Pulka never sees the digits. UI thread.
CorePin core_parental_ask_pin(uint32_t *rc);

#ifdef __cplusplus
}
#endif
