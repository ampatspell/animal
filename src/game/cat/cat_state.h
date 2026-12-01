#pragma once

#include "../../base/clock.h"
#include "../../base/device.h"
#include "../../base/runloop.h"
#include "base/cat_property.h"
#include <stdint.h>

typedef struct CatState *CatStateRef; // opaque: struct is only defined in cat_state.cpp

// Seconds of wall time per hungry point: at 60, full (0) to starving (CAT_PROPERTY_MAX_LEVEL) takes 100 minutes.
#define CAT_STATE_HUNGRY_SECONDS 5

// Seconds of wall time per sleep point: at 180, rested (0) to exhausted (CAT_PROPERTY_MAX_LEVEL) takes 5 hours.
#define CAT_STATE_SLEEP_SECONDS 7

// A level changed (by time passing or a setter); context is CatStateOptions.context.
typedef void (*CatStateHandler)(CatStateRef cat_state, void *context);

typedef struct {
  ClockRef clock;             // wall time for counting the levels; must not be NULL and must outlive the state
  CatStateHandler did_change; // may be NULL
  void *context;              // handed to did_change
} CatStateOptions;

// The pet's state: how hungry and how sleepy it is, each a level 0 to CAT_PROPERTY_MAX_LEVEL that goes up with wall
// time (cat_property.h: every CAT_STATE_HUNGRY_SECONDS / CAT_STATE_SLEEP_SECONDS, counted through sleep and power-off,
// kept in flash). Owned by the cat (cat.h). Returns NULL if clock is NULL or allocation fails.
CatStateRef cat_state_init(CatStateOptions options);

// How hungry the cat is, 0 (full) to CAT_PROPERTY_MAX_LEVEL (starving). 0 for NULL.
uint8_t cat_state_get_hungry_level(CatStateRef cat_state);

// Sets how hungry the cat is (e.g. 0 after eating); above CAT_PROPERTY_MAX_LEVEL is clamped to it. Saves it and calls
// did_change. No-op if unchanged, and for NULL.
void cat_state_set_hungry_level(CatStateRef cat_state, uint8_t level);

// How sleepy the cat is, 0 (rested) to CAT_PROPERTY_MAX_LEVEL (exhausted). 0 for NULL.
uint8_t cat_state_get_sleep_level(CatStateRef cat_state);

// Sets how sleepy the cat is (e.g. 0 after a nap); above CAT_PROPERTY_MAX_LEVEL is clamped to it. Saves it and calls
// did_change. No-op if unchanged, and for NULL.
void cat_state_set_sleep_level(CatStateRef cat_state, uint8_t level);

// Debug: erases everything the levels keep in flash (cat_property_erase_all) and sets both back to their default (0),
// counting from now. Calls did_change if a level changed. No-op for NULL.
void cat_state_reset(CatStateRef cat_state);

// The levels themselves, e.g. for showing them (stats_item.h); owned by the state, valid until cat_state_deinit. NULL
// for NULL.
CatPropertyRef cat_state_get_hungry(CatStateRef cat_state);
CatPropertyRef cat_state_get_sleep(CatStateRef cat_state);

// Passed on from cat_update: on every loop while awake, also while the menu is shown. Passes it on to the levels
// (about every 10 s they add the points of the time passed). No-op for NULL.
void cat_state_update(CatStateRef cat_state);

// The board started or woke up (see DeviceWake); passed on from cat_device_did_woke_up. The levels add the points of
// the time it was asleep or off. No-op for NULL.
void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from cat_device_will_go_to_sleep. The levels save what
// isn't saved yet. No-op for NULL.
void cat_state_device_will_go_to_sleep(CatStateRef cat_state, RunloopSleep reason);

void cat_state_deinit(CatStateRef cat_state);
