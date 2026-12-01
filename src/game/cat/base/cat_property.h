#pragma once

#include "../../../base/clock.h"
#include "../../../base/device.h"
#include "../../../base/runloop.h"
#include <stdint.h>

typedef struct CatProperty *CatPropertyRef; // opaque: struct is only defined in cat_property.cpp

// Most a level goes.
#define CAT_PROPERTY_MAX_LEVEL 100

// Which way the level moves with time.
typedef enum {
  CAT_PROPERTY_COUNT_UP,   // towards CAT_PROPERTY_MAX_LEVEL, e.g. sleepiness
  CAT_PROPERTY_COUNT_DOWN, // towards 0, e.g. food or water left
  CAT_PROPERTY_FIXED,      // doesn't move with time, only by cat_property_set_level, e.g. the mess
} CatPropertyDirection;

// The level changed (by time passing or cat_property_set_level); context is CatPropertyOptions.context.
typedef void (*CatPropertyHandler)(CatPropertyRef cat_property, void *context);

typedef struct {
  ClockRef clock; // wall time for counting; must not be NULL and must outlive the property
  // Names it in the log and in flash (NVS namespace "cat": keys "<key>" for the level, "<key>_s" for the time). 1-13
  // characters, unique among the cat's properties; must not be NULL and must outlive the property.
  const char *key;
  // Seconds of wall time per point; must be > 0 (under 10 lags while awake: see update), except for
  // CAT_PROPERTY_FIXED, which ignores it.
  uint32_t seconds;
  uint8_t default_level;          // the level with nothing saved and after a reset; 0 if left out; <= MAX_LEVEL
  CatPropertyDirection direction; // which way time moves it; CAT_PROPERTY_COUNT_UP if left out
  CatPropertyHandler did_change;  // may be NULL
  void *context;                  // handed to did_change
} CatPropertyOptions;

// One of the pet's levels, 0 to CAT_PROPERTY_MAX_LEVEL, that moves by one every options.seconds of wall time,
// whether the board is awake, asleep or off: it's worked out from the clock (clock.h), catching up on every wake-up and
// about every 10 s while awake: up to CAT_PROPERTY_MAX_LEVEL or down to 0 (options.direction), then stays there. The
// level and the time it was counted up to are kept in flash: loaded by cat_property_init, saved when the level changes
// and before deep sleep. The first time (nothing saved) it starts at options.default_level from now. While the clock
// isn't known nothing changes; if it went backwards (e.g. a re-upload with an older time) counting starts over from
// now. Returns NULL if clock or key is NULL, key is too long, seconds is 0, default_level is above
// CAT_PROPERTY_MAX_LEVEL or allocation fails.
CatPropertyRef cat_property_init(CatPropertyOptions options);

// The level, 0 to CAT_PROPERTY_MAX_LEVEL. 0 for NULL.
uint8_t cat_property_get_level(CatPropertyRef cat_property);

// Sets the level (e.g. full after eating); above CAT_PROPERTY_MAX_LEVEL is clamped to it. Saves it and calls
// did_change. No-op if unchanged, and for NULL.
void cat_property_set_level(CatPropertyRef cat_property, uint8_t level);

// Back to the start: options.default_level, counting from now, nothing saved (doesn't touch flash: see
// cat_property_erase_all). Calls did_change if the level changed. No-op for NULL.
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
