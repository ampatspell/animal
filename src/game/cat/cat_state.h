#pragma once

#include "../../base/clock.h"
#include "../../base/device.h"
#include "../../base/runloop.h"
#include "base/cat_property.h"
#include <stdint.h>

typedef struct CatState *CatStateRef; // opaque: struct is only defined in cat_state.cpp

// Each level moves by one every CAT_STATE_<LEVEL>_SECONDS of wall time (at 60, all the way takes 100 minutes): food and
// water go down, sleep goes up. Each starts at CAT_STATE_<LEVEL>_DEFAULT the first time and after a reset.

// Food: CAT_PROPERTY_MAX_LEVEL (full) down to 0 (starving).
#define CAT_STATE_FOOD_SECONDS 5
#define CAT_STATE_FOOD_DEFAULT 50

// Water: CAT_PROPERTY_MAX_LEVEL (quenched) down to 0 (parched).
#define CAT_STATE_WATER_SECONDS 5
#define CAT_STATE_WATER_DEFAULT 50

// Sleep: 0 (rested) up to CAT_PROPERTY_MAX_LEVEL (exhausted).
#define CAT_STATE_SLEEP_SECONDS 7
#define CAT_STATE_SLEEP_DEFAULT 90

// A level changed (by time passing or a setter); context is CatStateOptions.context.
typedef void (*CatStateHandler)(CatStateRef cat_state, void *context);

typedef struct {
  ClockRef clock;             // wall time for counting the levels; must not be NULL and must outlive the state
  CatStateHandler did_change; // may be NULL
  void *context;              // handed to did_change
} CatStateOptions;

// The pet's state: its food, water and sleep, each a level 0 to CAT_PROPERTY_MAX_LEVEL that moves with wall time
// (cat_property.h: counted through sleep and power-off, kept in flash): food and water run out, sleepiness builds up.
// Owned by the cat (cat.h). Returns NULL if clock is NULL or allocation fails.
CatStateRef cat_state_init(CatStateOptions options);

// How fed the cat is, CAT_PROPERTY_MAX_LEVEL (full) to 0 (starving). 0 for NULL.
uint8_t cat_state_get_food_level(CatStateRef cat_state);

// Sets how fed the cat is (e.g. CAT_PROPERTY_MAX_LEVEL after eating); above CAT_PROPERTY_MAX_LEVEL is clamped to it.
// Saves it and calls did_change. No-op if unchanged, and for NULL.
void cat_state_set_food_level(CatStateRef cat_state, uint8_t level);

// How much water the cat has had, CAT_PROPERTY_MAX_LEVEL (quenched) to 0 (parched). 0 for NULL.
uint8_t cat_state_get_water_level(CatStateRef cat_state);

// Sets how much water the cat has had (e.g. CAT_PROPERTY_MAX_LEVEL after drinking); above CAT_PROPERTY_MAX_LEVEL is
// clamped to it. Saves it and calls did_change. No-op if unchanged, and for NULL.
void cat_state_set_water_level(CatStateRef cat_state, uint8_t level);

// How sleepy the cat is, 0 (rested) to CAT_PROPERTY_MAX_LEVEL (exhausted). 0 for NULL.
uint8_t cat_state_get_sleep_level(CatStateRef cat_state);

// Sets how sleepy the cat is (e.g. 0 after a nap); above CAT_PROPERTY_MAX_LEVEL is clamped to it. Saves it and calls
// did_change. No-op if unchanged, and for NULL.
void cat_state_set_sleep_level(CatStateRef cat_state, uint8_t level);

// Debug: erases everything the levels keep in flash (cat_property_erase_all) and sets each back to its
// CAT_STATE_<LEVEL>_DEFAULT, counting from now. Calls did_change if a level changed. No-op for NULL.
void cat_state_reset(CatStateRef cat_state);

// The levels themselves, e.g. for showing them (stats_item.h); owned by the state, valid until cat_state_deinit. NULL
// for NULL.
CatPropertyRef cat_state_get_food(CatStateRef cat_state);
CatPropertyRef cat_state_get_water(CatStateRef cat_state);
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
