#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"
#include <stdint.h>

typedef struct CatState *CatStateRef; // opaque: struct is only defined in cat_state.cpp

// The pet's state. Empty for now. Owned by the cat (cat.h). Returns NULL if allocation fails.
CatStateRef cat_state_init(void);

// Passed on from cat_update, before the cat layer's. Nothing to do yet. No-op for NULL.
void cat_state_update(CatStateRef cat_state);

// The board started or woke up (see DeviceWake); passed on from cat_device_did_woke_up. Nothing to do yet. No-op for
// NULL.
void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from cat_device_will_go_to_sleep. Nothing to do yet.
// No-op for NULL.
void cat_state_device_will_go_to_sleep(CatStateRef cat_state, RunloopSleep reason);

void cat_state_deinit(CatStateRef cat_state);
