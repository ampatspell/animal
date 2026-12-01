#pragma once

#include "../../base/clock.h"
#include "../../base/device.h"
#include "../../base/runloop.h"
#include "base/cat_frames.h"
#include "base/cat_property.h"
#include <stdint.h>

typedef struct CatState *CatStateRef; // opaque: struct is only defined in cat_state.cpp

// Each level moves by one every CAT_STATE_<LEVEL>_SECONDS of wall time (at 60, all the way takes 100 minutes): food,
// water, fun and love go down, potty goes up, sleepiness goes up and down, the mess stays. Each starts at
// CAT_STATE_<LEVEL>_DEFAULT the first time and after a reset.

// Food: CAT_PROPERTY_MAX_LEVEL (full) down to 0 (starving).
#define CAT_STATE_FOOD_SECONDS 5
#define CAT_STATE_FOOD_DEFAULT 50

// Water: CAT_PROPERTY_MAX_LEVEL (quenched) down to 0 (parched).
#define CAT_STATE_WATER_SECONDS 5
#define CAT_STATE_WATER_DEFAULT 50

// Fun: CAT_PROPERTY_MAX_LEVEL (entertained) down to 0 (bored).
#define CAT_STATE_FUN_SECONDS 6
#define CAT_STATE_FUN_DEFAULT 50

// Love: CAT_PROPERTY_MAX_LEVEL (adored) down to 0 (lonely).
#define CAT_STATE_LOVE_SECONDS 8
#define CAT_STATE_LOVE_DEFAULT 50

// Potty: 0 (just been) up to CAT_PROPERTY_MAX_LEVEL (has to go). When it gets there the cat poops: potty goes back to 0
// and the mess goes up by CAT_STATE_POOP_MESS.
#define CAT_STATE_POTTY_SECONDS 4
#define CAT_STATE_POTTY_DEFAULT 0

// Mess: 0 (clean) up to CAT_PROPERTY_MAX_LEVEL (filthy). Doesn't move with time (no step): only pooping
// raises it, and cleaning (set it to 0) lowers it.
#define CAT_STATE_MESS_DEFAULT 0
#define CAT_STATE_POOP_MESS 25 // mess added by each poop: four make it filthy

// Sleepiness: a cycle (cat_property_step_cycle). Awake, it goes up from 0 (rested) one point every
// CAT_STATE_SLEEPINESS_SECONDS; at CAT_PROPERTY_MAX_LEVEL (exhausted) she falls asleep, and it goes down one point
// every CAT_STATE_SLEEPINESS_RECOVER_SECONDS; at 0 she wakes up and it goes up again (cat_state_is_asleep). At 576 and
// 288 she's awake about 16 hours and asleep about 8.
#define CAT_STATE_SLEEPINESS_SECONDS 7
#define CAT_STATE_SLEEPINESS_RECOVER_SECONDS 3
#define CAT_STATE_SLEEPINESS_DEFAULT 0

// Love lost when she's woken up early (cat_state_wake_up).
#define CAT_STATE_WAKE_UP_LOVE 20

// Mood thresholds (cat_state_get_mood), levels 0 to CAT_PROPERTY_MAX_LEVEL.
#define CAT_STATE_MOOD_SLEEPY 80 // sleepiness at or above, awake: sleepy (the cold animation)
#define CAT_STATE_MOOD_NEEDY 20  // food or water at or below: hungry / thirsty
#define CAT_STATE_MOOD_MESSY 50  // mess at or above: pooped
#define CAT_STATE_MOOD_LONELY 10 // love at or below: crying
#define CAT_STATE_MOOD_SAD 30    // love at or below: sad
#define CAT_STATE_MOOD_BORED 30  // fun at or below: bored
// Food, water, fun and love at or above, sleepiness at or below 100 - this: happy (a mess below CAT_STATE_MOOD_MESSY
// doesn't matter).
#define CAT_STATE_MOOD_CONTENT 70

// What the state tells its owner; context is CatStateOptions.context. Any member may be NULL.
typedef struct {
  // A level changed (by time passing, a poop, cat_property_set_level or a reset).
  void (*did_change)(CatStateRef cat_state, void *context);
  // The potty got full and the cat pooped: the potty is back to 0 and the mess is up by CAT_STATE_POOP_MESS (did_change
  // has been called for both). At most once per update or wake-up.
  void (*did_poop)(CatStateRef cat_state, void *context);
  // She fell asleep: sleepiness reached CAT_PROPERTY_MAX_LEVEL and turned round (cat_state_is_asleep is now true).
  void (*did_fall_asleep)(CatStateRef cat_state, void *context);
  // She woke up: sleepiness got back to 0 and turned round, or cat_state_wake_up woke her early (cat_state_is_asleep is
  // now false; also after a reset while she slept).
  void (*did_woke_up)(CatStateRef cat_state, void *context);
} CatStateHandlers;

typedef struct {
  ClockRef clock;            // wall time for counting the levels; must not be NULL and must outlive the state
  CatStateHandlers handlers; // any member may be NULL
  void *context;             // handed to every handler
} CatStateOptions;

// The pet's state: its food, water, fun, love, potty, mess and sleepiness, each a level 0 to CAT_PROPERTY_MAX_LEVEL
// that moves with wall time (cat_property.h: counted through sleep and power-off, kept in flash): food, water, fun and
// love run out, potty and sleepiness build up; a full potty makes a poop, which adds to the mess. Owned by the cat
// (cat.h). Returns NULL if clock is NULL or allocation fails.
CatStateRef cat_state_init(CatStateOptions options);

// Debug: erases everything the levels keep in flash (cat_property_erase_all) and sets each back to its
// CAT_STATE_<LEVEL>_DEFAULT, counting from now. Calls did_change if a level changed. No-op for NULL.
void cat_state_reset(CatStateRef cat_state);

// The levels: read and set them with cat_property_get_level / cat_property_set_level (e.g. food to
// CAT_PROPERTY_MAX_LEVEL after eating), or show them (stats_item.h). Owned by the state, valid until cat_state_deinit.
// NULL for NULL.
CatPropertyRef cat_state_get_food(CatStateRef cat_state);
CatPropertyRef cat_state_get_water(CatStateRef cat_state);
CatPropertyRef cat_state_get_fun(CatStateRef cat_state);
CatPropertyRef cat_state_get_love(CatStateRef cat_state);
CatPropertyRef cat_state_get_potty(CatStateRef cat_state);
CatPropertyRef cat_state_get_mess(CatStateRef cat_state);
CatPropertyRef cat_state_get_sleepiness(CatStateRef cat_state);

// Asleep: sleepiness is on its way down (falls asleep at CAT_PROPERTY_MAX_LEVEL, wakes up at 0). false for NULL.
bool cat_state_is_asleep(CatStateRef cat_state);

// Wakes her up early: sleepiness turns round to go up from where it is (she's still a bit tired), and love drops by
// CAT_STATE_WAKE_UP_LOVE. Returns false (and changes nothing) if she isn't asleep, and for NULL.
bool cat_state_wake_up(CatStateRef cat_state);

// The animation that shows how the cat feels, from her most pressing need down (thresholds above): sleeping (asleep),
// cold (sleepy), hungry, thirsty, pooped, crying, sad, bored, happy when every need is well met (a mess too small to
// show as pooped doesn't count), otherwise idle. CAT_ANIMATION_IDLE for NULL.
CatAnimation cat_state_get_mood(CatStateRef cat_state);

// Passed on from cat_update: on every loop while awake, also while the menu is shown. Passes it on to the levels
// (about every 10 s they add the points of the time passed), then poops if the potty is full (calls did_poop), and logs
// all levels on one line if any changed. No-op for NULL.
void cat_state_update(CatStateRef cat_state);

// The board started or woke up (see DeviceWake); passed on from cat_device_did_woke_up. The levels add the points of
// the time it was asleep or off, then it poops if the potty is full (once, however long it was; calls
// did_poop), and logs all levels on one line. No-op for NULL.
void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from cat_device_will_go_to_sleep. The levels save what
// isn't saved yet. No-op for NULL.
void cat_state_device_will_go_to_sleep(CatStateRef cat_state, RunloopSleep reason);

void cat_state_deinit(CatStateRef cat_state);
