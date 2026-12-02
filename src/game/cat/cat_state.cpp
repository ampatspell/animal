#include "cat_state.h"
#include "../../base/util.h"

// Each level moves by one every <LEVEL>_SECONDS of wall time (at 60, all the way takes 100 minutes): food,
// water, fun and love go down, potty goes up, sleepiness goes up and down, the mess stays. Each starts at
// <LEVEL>_DEFAULT the first time and after a reset.

// Food: CAT_PROPERTY_MAX_LEVEL (full) down to 0 (starving).
#define FOOD_SECONDS 5
#define FOOD_DEFAULT 100

// Water: CAT_PROPERTY_MAX_LEVEL (quenched) down to 0 (parched).
#define WATER_SECONDS 5
#define WATER_DEFAULT 100

// Fun: CAT_PROPERTY_MAX_LEVEL (entertained) down to 0 (bored).
#define FUN_SECONDS 6
#define FUN_DEFAULT 100

// Love: CAT_PROPERTY_MAX_LEVEL (adored) down to 0 (lonely).
#define LOVE_SECONDS 8
#define LOVE_DEFAULT 100

// Potty: 0 (just been) up to CAT_PROPERTY_MAX_LEVEL (has to go), but only while she's digesting: it's paused
// (cat_property_set_paused) until she eats or drinks, then rises with time. When it gets there the cat poops: potty
// goes back to 0, pauses until her next meal or drink, and the mess goes up by POOP_MESS.
#define POTTY_SECONDS 4
#define POTTY_DEFAULT 0

// Mess: 0 (clean) up to CAT_PROPERTY_MAX_LEVEL (filthy). Doesn't move with time (no step): only pooping raises it, and
// cleaning up (cat_state_clean) lowers it.
#define MESS_DEFAULT 0
#define POOP_MESS 25 // mess added by each poop: four make it filthy

// Sleepiness: a cycle (cat_property_step_cycle). Awake, it goes up from 0 (rested) one point every
// SLEEPINESS_SECONDS; at CAT_PROPERTY_MAX_LEVEL (exhausted) she falls asleep, and it goes down one point
// every SLEEPINESS_RECOVER_SECONDS; at 0 she wakes up and it goes up again (cat_state_is_asleep). At 576 and
// 288 she's awake about 16 hours and asleep about 8.
#define SLEEPINESS_SECONDS 7
#define SLEEPINESS_RECOVER_SECONDS 3
#define SLEEPINESS_DEFAULT 0

// What the care actions do on the side, in level points (the main level is filled or emptied).
#define WAKE_UP_LOVE 20   // love lost when she's woken up early (cat_state_wake_up)
#define EAT_THIRST 5      // water eating takes away: it makes her a bit thirsty
#define EAT_POTTY 20      // potty eating adds: she needs to poop sooner
#define DRINK_POTTY 15    // potty drinking adds: she needs to poop sooner
#define PLAY_HUNGER 12    // food playing takes away: it makes her a bit hungry
#define PLAY_THIRST 16    // water playing takes away: it makes her a bit thirsty
#define PLAY_SLEEPINESS 5 // sleepiness playing adds (while she's awake): it tires her

// Mood thresholds (cat_state_get_mood), levels 0 to CAT_PROPERTY_MAX_LEVEL.
#define MOOD_SLEEPY 80 // sleepiness at or above, awake: sleepy
#define MOOD_NEEDY 20  // food or water at or below: hungry / thirsty
#define MOOD_MESSY 50  // mess at or above: pooped
#define MOOD_LONELY 10 // love at or below: crying
#define MOOD_SAD 30    // love at or below: sad
#define MOOD_BORED 30  // fun at or below: bored
// Food, water, fun and love at or above, sleepiness at or below 100 - this: happy (a mess below MOOD_MESSY
// doesn't matter).
#define MOOD_CONTENT 70

// How each level is made (cat_property.h), in CatStateLevel order.
typedef struct {
  const char *key;       // name in the log and in flash (CatPropertyOptions.key)
  CatPropertyStep step;  // how time moves it; NULL: it doesn't
  uint32_t seconds;      // seconds of wall time per point
  uint32_t down_seconds; // seconds per point while going down; 0: same as seconds
  uint8_t default_level; // the level with nothing saved and after a reset
  bool default_paused;   // starts paused (nothing saved, after a reset): time passes without points
} CatStateLevelSpec;

static const CatStateLevelSpec s_levels[CAT_STATE_COUNT] = {
    {"food", cat_property_step_down, FOOD_SECONDS, 0, FOOD_DEFAULT},
    {"water", cat_property_step_down, WATER_SECONDS, 0, WATER_DEFAULT},
    {"fun", cat_property_step_down, FUN_SECONDS, 0, FUN_DEFAULT},
    {"love", cat_property_step_down, LOVE_SECONDS, 0, LOVE_DEFAULT},
    {"potty", cat_property_step_up, POTTY_SECONDS, 0, POTTY_DEFAULT, true}, // nothing to digest
    {"mess", NULL, 0, 0, MESS_DEFAULT},
    {"sleepiness", cat_property_step_cycle, SLEEPINESS_SECONDS, SLEEPINESS_RECOVER_SECONDS, SLEEPINESS_DEFAULT},
};

struct CatState {
  CatPropertyRef properties[CAT_STATE_COUNT]; // one per CatStateLevel; owned by the state
  CatStateHandlers handlers;
  void *context;
  bool was_asleep; // as last reported (did_fall_asleep / did_woke_up) or loaded: only to spot the change
  bool needs_log;  // a level changed since the last log line
};

static CatPropertyRef prv_property(CatStateRef cat_state, CatStateLevel level) {
  return cat_state->properties[level];
}

// Logs every level on one line, e.g. "Cat food 80, water 45, fun 30, love 50, potty 20, mess 0, sleepiness 12
// (awake)".
static void prv_log(CatStateRef cat_state) {
  char line[160];
  size_t length = snprintf(line, sizeof(line), "Cat");
  for (uint8_t i = 0; i < CAT_STATE_COUNT && length < sizeof(line); i++) {
    CatPropertyRef property = cat_state->properties[i];
    length += snprintf(line + length, sizeof(line) - length, "%s %s %d", i > 0 ? "," : "",
                       cat_property_get_key(property), cat_property_get_level(property));
  }
  LOG_INFO("%s (%s)", line, cat_state_is_asleep(cat_state) ? "asleep" : "awake");
  cat_state->needs_log = false;
}

// From any property: a level (or sleepiness's way) changed.
static void prv_property_did_change(CatPropertyRef cat_property, void *context) {
  CatStateRef cat_state = (CatStateRef)context;
  cat_state->needs_log = true;
  if (cat_state->handlers.did_change) {
    cat_state->handlers.did_change(cat_state, cat_state->context);
  }
  bool asleep = cat_state_is_asleep(cat_state);
  if (asleep == cat_state->was_asleep) {
    return;
  }
  cat_state->was_asleep = asleep;
  LOG_INFO("Cat %s", asleep ? "fell asleep" : "woke up");
  void (*handler)(CatStateRef, void *) = asleep ? cat_state->handlers.did_fall_asleep : cat_state->handlers.did_woke_up;
  if (handler) {
    handler(cat_state, cat_state->context);
  }
}

// A full potty makes a poop: the potty goes back to 0 and the mess goes up.
static void prv_poop_if_needed(CatStateRef cat_state) {
  if (cat_state_get_level(cat_state, CAT_STATE_POTTY) < CAT_PROPERTY_MAX_LEVEL) {
    return;
  }
  LOG_INFO("Cat pooped");
  cat_property_set_level(prv_property(cat_state, CAT_STATE_POTTY), 0);
  cat_property_set_paused(prv_property(cat_state, CAT_STATE_POTTY), true); // empty: waits for her next meal
  cat_property_adjust(prv_property(cat_state, CAT_STATE_MESS), POOP_MESS);
  if (cat_state->handlers.did_poop) {
    cat_state->handlers.did_poop(cat_state, cat_state->context);
  }
}

CatStateRef cat_state_init(CatStateOptions options) {
  GUARD_OPTIONS(options.clock, "CatState needs a clock");
  ALLOC_REF(CatStateRef, cat_state);
  cat_state->handlers = options.handlers;
  cat_state->context = options.context;

  for (uint8_t i = 0; i < CAT_STATE_COUNT; i++) {
    const CatStateLevelSpec *spec = &s_levels[i];
    cat_state->properties[i] = cat_property_init(CatPropertyOptions{
        .clock = options.clock,
        .key = spec->key,
        .step = spec->step,
        .seconds = spec->seconds,
        .down_seconds = spec->down_seconds,
        .default_level = spec->default_level,
        .default_paused = spec->default_paused,
        .did_change = prv_property_did_change,
        .context = cat_state,
    });
    GUARD_INIT(cat_state->properties[i], cat_state_deinit, cat_state);
  }

  cat_state->was_asleep = cat_state_is_asleep(cat_state); // as loaded
  return cat_state;
}

void cat_state_reset(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_erase_all();
  for (uint8_t i = 0; i < CAT_STATE_COUNT; i++) {
    cat_property_reset(cat_state->properties[i]);
  }
}

CatPropertyRef cat_state_get_property(CatStateRef cat_state, CatStateLevel level) {
  if (!cat_state || (unsigned)level >= CAT_STATE_COUNT) {
    return NULL;
  }
  return cat_state->properties[level];
}

uint8_t cat_state_get_level(CatStateRef cat_state, CatStateLevel level) {
  return cat_property_get_level(cat_state_get_property(cat_state, level));
}

bool cat_state_is_asleep(CatStateRef cat_state) {
  return cat_property_is_counting_down(cat_state_get_property(cat_state, CAT_STATE_SLEEPINESS));
}

bool cat_state_wake_up(CatStateRef cat_state) {
  if (!cat_state || !cat_property_set_counting_down(prv_property(cat_state, CAT_STATE_SLEEPINESS), false)) {
    return false;
  }
  cat_property_adjust(prv_property(cat_state, CAT_STATE_LOVE), -WAKE_UP_LOVE);
  LOG_INFO("Cat woken up early");
  return true;
}

void cat_state_feed(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(prv_property(cat_state, CAT_STATE_FOOD), CAT_PROPERTY_MAX_LEVEL);
  cat_property_adjust(prv_property(cat_state, CAT_STATE_WATER), -EAT_THIRST);
  cat_property_adjust(prv_property(cat_state, CAT_STATE_POTTY), EAT_POTTY);
  cat_property_set_paused(prv_property(cat_state, CAT_STATE_POTTY), false); // something to digest
}

void cat_state_give_water(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(prv_property(cat_state, CAT_STATE_WATER), CAT_PROPERTY_MAX_LEVEL);
  cat_property_adjust(prv_property(cat_state, CAT_STATE_POTTY), DRINK_POTTY);
  cat_property_set_paused(prv_property(cat_state, CAT_STATE_POTTY), false); // something to digest
}

void cat_state_play(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(prv_property(cat_state, CAT_STATE_FUN), CAT_PROPERTY_MAX_LEVEL);
  cat_property_adjust(prv_property(cat_state, CAT_STATE_FOOD), -PLAY_HUNGER);
  cat_property_adjust(prv_property(cat_state, CAT_STATE_WATER), -PLAY_THIRST);
  if (!cat_state_is_asleep(cat_state)) { // tires her only while she's awake
    cat_property_adjust(prv_property(cat_state, CAT_STATE_SLEEPINESS), PLAY_SLEEPINESS);
  }
}

void cat_state_pet(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(prv_property(cat_state, CAT_STATE_LOVE), CAT_PROPERTY_MAX_LEVEL);
}

void cat_state_clean(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(prv_property(cat_state, CAT_STATE_MESS), 0);
}

CatAnimation cat_state_get_mood(CatStateRef cat_state) {
  if (!cat_state) {
    return CAT_ANIMATION_IDLE;
  }
  if (cat_state_is_asleep(cat_state)) {
    return CAT_ANIMATION_SLEEPING;
  }
  uint8_t food = cat_state_get_level(cat_state, CAT_STATE_FOOD);
  uint8_t water = cat_state_get_level(cat_state, CAT_STATE_WATER);
  uint8_t fun = cat_state_get_level(cat_state, CAT_STATE_FUN);
  uint8_t love = cat_state_get_level(cat_state, CAT_STATE_LOVE);
  uint8_t mess = cat_state_get_level(cat_state, CAT_STATE_MESS);
  uint8_t sleepiness = cat_state_get_level(cat_state, CAT_STATE_SLEEPINESS);
  if (water <= MOOD_NEEDY) { // thirst before hunger: she needs water more urgently
    return CAT_ANIMATION_THIRSTY;
  }
  if (food <= MOOD_NEEDY) {
    return CAT_ANIMATION_HUNGRY;
  }
  if (mess >= MOOD_MESSY) {
    return CAT_ANIMATION_POOPED;
  }
  if (love <= MOOD_LONELY) {
    return CAT_ANIMATION_CRYING;
  }
  if (love <= MOOD_SAD) {
    return CAT_ANIMATION_SAD;
  }
  if (fun <= MOOD_BORED) {
    return CAT_ANIMATION_BORED;
  }
  if (sleepiness >= MOOD_SLEEPY) {
    return CAT_ANIMATION_SLEEPY; // drowsy and a bit shivery, about to drop off
  }
  if (food >= MOOD_CONTENT && water >= MOOD_CONTENT && fun >= MOOD_CONTENT && love >= MOOD_CONTENT &&
      sleepiness <= CAT_PROPERTY_MAX_LEVEL - MOOD_CONTENT) {
    return CAT_ANIMATION_HAPPY; // a mess too small to show (below MOOD_MESSY) doesn't spoil it
  }
  return CAT_ANIMATION_IDLE;
}

void cat_state_update(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  for (uint8_t i = 0; i < CAT_STATE_COUNT; i++) {
    cat_property_update(cat_state->properties[i]);
  }
  prv_poop_if_needed(cat_state);
  if (cat_state->needs_log) { // also catches changes from care actions since the last update
    prv_log(cat_state);
  }
}

void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake) {
  if (!cat_state) {
    return;
  }
  for (uint8_t i = 0; i < CAT_STATE_COUNT; i++) {
    cat_property_device_did_woke_up(cat_state->properties[i], wake);
  }
  prv_poop_if_needed(cat_state);
  prv_log(cat_state); // every wake-up, changed or not
}

void cat_state_device_will_go_to_sleep(CatStateRef cat_state, RunloopSleep reason) {
  if (!cat_state) {
    return;
  }
  for (uint8_t i = 0; i < CAT_STATE_COUNT; i++) {
    cat_property_device_will_go_to_sleep(cat_state->properties[i], reason);
  }
}

void cat_state_deinit(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  for (int8_t i = CAT_STATE_COUNT - 1; i >= 0; i--) { // reverse order of init
    cat_property_deinit(cat_state->properties[i]);
  }
  free(cat_state);
}
