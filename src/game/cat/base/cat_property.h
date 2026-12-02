#pragma once

#include "../../../base/clock.h"
#include "../../../base/device.h"
#include "../../../base/runloop.h"
#include <stdint.h>

typedef struct CatProperty *CatPropertyRef; // opaque: struct is only defined in cat_property.cpp

// Most a level goes.
#define CAT_PROPERTY_MAX_LEVEL 100

// How a level moves with time: called for every point of time that passes (one `seconds`, or `down_seconds` while
// *down) with the level, returns the new one (0 to CAT_PROPERTY_MAX_LEVEL). It may flip *down, the way it's going,
// which is saved in flash and picks the next point's interval. Returning the same level and way means it's stuck at an
// end: the rest of the time passes without points. Any function of this shape works; these are built in.
typedef uint8_t (*CatPropertyStep)(uint8_t level, bool *down);

// Up one point, staying at CAT_PROPERTY_MAX_LEVEL; e.g. potty.
uint8_t cat_property_step_up(uint8_t level, bool *down);

// Down one point, staying at 0; e.g. food or water left.
uint8_t cat_property_step_down(uint8_t level, bool *down);

// Up one point to CAT_PROPERTY_MAX_LEVEL, then down one point (every down_seconds) to 0, then up again, and so on,
// turning round at either end; e.g. sleepiness: awake while it goes up, asleep while it goes down.
uint8_t cat_property_step_cycle(uint8_t level, bool *down);

// The level or the way it's going changed (by time passing or a setter); context is CatPropertyOptions.context.
typedef void (*CatPropertyHandler)(CatPropertyRef cat_property, void *context);

typedef struct {
  ClockRef clock; // wall time for counting; must not be NULL and must outlive the property
  // Names it in the log and in flash (NVS namespace "cat": keys "<key>" for the level, "<key>_s" for the time,
  // "<key>_d" for the way, "<key>_p" for paused). 1-13 characters, unique among the cat's properties; must not be NULL
  // and must outlive the property.
  const char *key;
  CatPropertyStep step; // how it moves with time; NULL: it doesn't, only by cat_property_set_level (e.g. the mess)
  uint32_t seconds; // seconds of wall time per point; must be > 0 with a step (under 10 lags while awake: see update)
  uint32_t down_seconds;         // seconds per point while going down (cat_property_step_cycle); 0: same as seconds
  uint8_t default_level;         // the level with nothing saved and after a reset; 0 if left out; <= MAX_LEVEL
  bool default_paused;           // paused (cat_property_set_paused) with nothing saved and after a reset
  CatPropertyHandler did_change; // may be NULL
  void *context;                 // handed to did_change
} CatPropertyOptions;

// One of the pet's levels, 0 to CAT_PROPERTY_MAX_LEVEL, moved by options.step one point every options.seconds of wall
// time, whether the board is awake, asleep or off: it's worked out from the clock (clock.h), catching up on every
// wake-up and about every 10 s while awake, a point at a time (so a cycle turns round in the middle of a long catch-up
// and the level and way come out right however long the board slept). The level, the time it was counted up to and the
// way are kept in flash: loaded by cat_property_init, saved when the level or the way changes and before deep sleep.
// The first time (nothing saved) it starts at options.default_level, going up, from now. While the clock isn't known
// nothing changes; if it went backwards (e.g. a re-upload with an older time) counting starts over from now. Returns
// NULL if clock or key is NULL, key is too long, there's a step but seconds is 0, default_level is above
// CAT_PROPERTY_MAX_LEVEL or allocation fails.
// Owned by the cat's state (cat_state.h).
CatPropertyRef cat_property_init(CatPropertyOptions options);

// Its key (CatPropertyOptions.key), e.g. for logging. NULL for NULL.
const char *cat_property_get_key(CatPropertyRef cat_property);

// The level, 0 to CAT_PROPERTY_MAX_LEVEL. 0 for NULL.
uint8_t cat_property_get_level(CatPropertyRef cat_property);

// Going down (the step's *down; only cat_property_step_cycle sets it of the built-in steps). false for NULL.
bool cat_property_is_counting_down(CatPropertyRef cat_property);

// Turns it round to go up (false) or down (true) from its current level, e.g. waking her up early; the time so far
// still counts the old way. Saves it and calls did_change. Returns false if it doesn't move with time (no step) or
// already went that way, and for NULL.
bool cat_property_set_counting_down(CatPropertyRef cat_property, bool counting_down);

// Paused: time passes without points (cat_property_set_paused). false for NULL.
bool cat_property_is_paused(CatPropertyRef cat_property);

// Pauses it (true: time passes without points, e.g. a potty with nothing to digest) or lets it count again from now
// (false); the time so far still counts the old way. Saved in flash, so it lasts through sleep and power-off. Returns
// false if unchanged, and for NULL.
bool cat_property_set_paused(CatPropertyRef cat_property, bool paused);

// Sets the level (e.g. full after eating); above CAT_PROPERTY_MAX_LEVEL is clamped to it. Saves it and calls
// did_change. No-op if unchanged, and for NULL.
void cat_property_set_level(CatPropertyRef cat_property, uint8_t level);

// Moves the level by delta (negative: down), kept within 0 to CAT_PROPERTY_MAX_LEVEL (cat_property_set_level). No-op
// for NULL.
void cat_property_adjust(CatPropertyRef cat_property, int16_t delta);

// Back to the start: options.default_level, going up, options.default_paused, counting from now, nothing saved (doesn't
// touch flash: see cat_property_erase_all). Calls did_change if the level or the way changed. No-op for NULL.
void cat_property_reset(CatPropertyRef cat_property);

// Deletes everything the cat's properties keep in flash (the whole NVS namespace "cat", including keys no property
// uses any more). Properties keep their levels in RAM and save them again on their next change or sleep: reset them
// too for a fresh start.
void cat_property_erase_all(void);

// Call on every loop while awake: about every 10 s, adds the points of the time passed. No-op for NULL.
void cat_property_update(CatPropertyRef cat_property);

// The board started or woke up (see DeviceWake): adds the points of the time it was asleep or off. No-op for NULL.
void cat_property_device_did_woke_up(CatPropertyRef cat_property, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep): saves what isn't saved yet. No-op for NULL.
void cat_property_device_will_go_to_sleep(CatPropertyRef cat_property, RunloopSleep reason);

void cat_property_deinit(CatPropertyRef cat_property);
