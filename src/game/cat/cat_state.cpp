#include "cat_state.h"
#include "../../base/util.h"

// Index of each level in CatState.properties.
typedef enum {
  CAT_STATE_FOOD,
  CAT_STATE_WATER,
  CAT_STATE_FUN,
  CAT_STATE_LOVE,
  CAT_STATE_POTTY,
  CAT_STATE_MESS,
  CAT_STATE_SLEEPINESS,
  CAT_STATE_COUNT,
} CatStateLevel;

struct CatState {
  CatPropertyRef properties[CAT_STATE_COUNT]; // one per CatStateLevel; owned by the state
  CatStateHandlers handlers;
  void *context;
  bool asleep;    // what did_fall_asleep / did_woke_up last said (or what was loaded)
  bool needs_log; // a level changed since the last log line
};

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
  LOG_INFO("%s (%s)", line, cat_state->asleep ? "asleep" : "awake");
  cat_state->needs_log = false;
}

// From any property: a level changed.
static void prv_property_did_change(CatPropertyRef cat_property, void *context) {
  CatStateRef cat_state = (CatStateRef)context;
  cat_state->needs_log = true;
  if (cat_state->handlers.did_change) {
    cat_state->handlers.did_change(cat_state, cat_state->context);
  }
  if (cat_property != cat_state->properties[CAT_STATE_SLEEPINESS]) {
    return;
  }
  bool asleep = cat_property_is_counting_down(cat_property);
  if (asleep == cat_state->asleep) {
    return;
  }
  cat_state->asleep = asleep;
  LOG_INFO("Cat %s", asleep ? "fell asleep" : "woke up");
  void (*handler)(CatStateRef, void *) = asleep ? cat_state->handlers.did_fall_asleep : cat_state->handlers.did_woke_up;
  if (handler) {
    handler(cat_state, cat_state->context);
  }
}

// What prv_property_init needs for one level.
typedef struct {
  CatStateRef cat_state; // the owner; its did_change is called when the level changes
  ClockRef clock;        // wall time for counting
  const char *key;       // name in the log and in flash (CatPropertyOptions.key)
  uint32_t seconds;      // seconds of wall time per point
  uint8_t default_level; // the level with nothing saved and after a reset
  CatPropertyStep step;  // how time moves it (cat_property.h); NULL: it doesn't
  uint32_t down_seconds; // seconds per point while going down; 0: same as seconds
} CatStatePropertyOptions;

static CatPropertyRef prv_property_init(CatStatePropertyOptions options) {
  return cat_property_init(CatPropertyOptions{
      .clock = options.clock,
      .key = options.key,
      .step = options.step,
      .seconds = options.seconds,
      .down_seconds = options.down_seconds,
      .default_level = options.default_level,
      .did_change = prv_property_did_change,
      .context = options.cat_state,
  });
}

// A full potty makes a poop: the potty goes back to 0 and the mess goes up.
static void prv_poop_if_needed(CatStateRef cat_state) {
  CatPropertyRef potty = cat_state->properties[CAT_STATE_POTTY];
  if (cat_property_get_level(potty) < CAT_PROPERTY_MAX_LEVEL) {
    return;
  }
  CatPropertyRef mess = cat_state->properties[CAT_STATE_MESS];
  LOG_INFO("Cat pooped");
  {
    cat_property_set_level(potty, 0);
  }
  {
    uint8_t value = (uint8_t)MIN(cat_property_get_level(mess) + CAT_STATE_POOP_MESS, CAT_PROPERTY_MAX_LEVEL);
    cat_property_set_level(mess, value);
  }
  if (cat_state->handlers.did_poop) {
    cat_state->handlers.did_poop(cat_state, cat_state->context);
  }
}

CatStateRef cat_state_init(CatStateOptions options) {
  GUARD_OPTIONS(options.clock, "CatState needs a clock");
  ALLOC_REF(CatStateRef, cat_state);
  cat_state->handlers = options.handlers;
  cat_state->context = options.context;

  cat_state->properties[CAT_STATE_FOOD] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "food",
      .seconds = CAT_STATE_FOOD_SECONDS,
      .default_level = CAT_STATE_FOOD_DEFAULT,
      .step = cat_property_step_down,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_FOOD], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_WATER] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "water",
      .seconds = CAT_STATE_WATER_SECONDS,
      .default_level = CAT_STATE_WATER_DEFAULT,
      .step = cat_property_step_down,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_WATER], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_FUN] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "fun",
      .seconds = CAT_STATE_FUN_SECONDS,
      .default_level = CAT_STATE_FUN_DEFAULT,
      .step = cat_property_step_down,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_FUN], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_LOVE] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "love",
      .seconds = CAT_STATE_LOVE_SECONDS,
      .default_level = CAT_STATE_LOVE_DEFAULT,
      .step = cat_property_step_down,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_LOVE], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_SLEEPINESS] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "sleepiness",
      .seconds = CAT_STATE_SLEEPINESS_SECONDS,
      .default_level = CAT_STATE_SLEEPINESS_DEFAULT,
      .step = cat_property_step_cycle,
      .down_seconds = CAT_STATE_SLEEPINESS_RECOVER_SECONDS,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_SLEEPINESS], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_POTTY] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "potty",
      .seconds = CAT_STATE_POTTY_SECONDS,
      .default_level = CAT_STATE_POTTY_DEFAULT,
      .step = cat_property_step_up,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_POTTY], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_MESS] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "mess",
      .default_level = CAT_STATE_MESS_DEFAULT,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_MESS], cat_state_deinit, cat_state);

  cat_state->asleep = cat_property_is_counting_down(cat_state->properties[CAT_STATE_SLEEPINESS]); // as loaded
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

CatPropertyRef cat_state_get_food(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_FOOD];
}

CatPropertyRef cat_state_get_water(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_WATER];
}

CatPropertyRef cat_state_get_fun(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_FUN];
}

CatPropertyRef cat_state_get_love(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_LOVE];
}

CatPropertyRef cat_state_get_potty(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_POTTY];
}

CatPropertyRef cat_state_get_mess(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_MESS];
}

CatPropertyRef cat_state_get_sleepiness(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_SLEEPINESS];
}

bool cat_state_is_asleep(CatStateRef cat_state) {
  return cat_state && cat_property_is_counting_down(cat_state->properties[CAT_STATE_SLEEPINESS]);
}

bool cat_state_wake_up(CatStateRef cat_state) {
  if (!cat_state || !cat_property_set_counting_down(cat_state->properties[CAT_STATE_SLEEPINESS], false)) {
    return false;
  }
  CatPropertyRef love = cat_state->properties[CAT_STATE_LOVE];
  uint8_t level = cat_property_get_level(love);
  cat_property_set_level(love, level > CAT_STATE_WAKE_UP_LOVE ? level - CAT_STATE_WAKE_UP_LOVE : 0);
  LOG_INFO("Cat woken up early");
  return true;
}

CatAnimation cat_state_get_mood(CatStateRef cat_state) {
  if (!cat_state) {
    return CAT_ANIMATION_IDLE;
  }
  uint8_t food = cat_property_get_level(cat_state->properties[CAT_STATE_FOOD]);
  uint8_t water = cat_property_get_level(cat_state->properties[CAT_STATE_WATER]);
  uint8_t fun = cat_property_get_level(cat_state->properties[CAT_STATE_FUN]);
  uint8_t love = cat_property_get_level(cat_state->properties[CAT_STATE_LOVE]);
  uint8_t mess = cat_property_get_level(cat_state->properties[CAT_STATE_MESS]);
  uint8_t sleepiness = cat_property_get_level(cat_state->properties[CAT_STATE_SLEEPINESS]);
  if (cat_property_is_counting_down(cat_state->properties[CAT_STATE_SLEEPINESS])) {
    return CAT_ANIMATION_SLEEPING;
  }
  if (sleepiness >= CAT_STATE_MOOD_SLEEPY) {
    return CAT_ANIMATION_COLD; // sleepy: curled up and shivery, about to drop off
  }
  if (food <= CAT_STATE_MOOD_NEEDY) {
    return CAT_ANIMATION_HUNGRY;
  }
  if (water <= CAT_STATE_MOOD_NEEDY) {
    return CAT_ANIMATION_THIRSTY;
  }
  if (mess >= CAT_STATE_MOOD_MESSY) {
    return CAT_ANIMATION_POOPED;
  }
  if (love <= CAT_STATE_MOOD_LONELY) {
    return CAT_ANIMATION_CRYING;
  }
  if (love <= CAT_STATE_MOOD_SAD) {
    return CAT_ANIMATION_SAD;
  }
  if (fun <= CAT_STATE_MOOD_BORED) {
    return CAT_ANIMATION_BORED;
  }
  if (food >= CAT_STATE_MOOD_CONTENT && water >= CAT_STATE_MOOD_CONTENT && fun >= CAT_STATE_MOOD_CONTENT &&
      love >= CAT_STATE_MOOD_CONTENT && sleepiness <= CAT_PROPERTY_MAX_LEVEL - CAT_STATE_MOOD_CONTENT) {
    return CAT_ANIMATION_HAPPY; // a mess too small to show (below CAT_STATE_MOOD_MESSY) doesn't spoil it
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
