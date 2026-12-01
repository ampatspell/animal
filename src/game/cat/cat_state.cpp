#include "cat_state.h"
#include "../../base/util.h"

// Index of each level in CatState.properties.
typedef enum {
  CAT_STATE_FOOD,
  CAT_STATE_WATER,
  CAT_STATE_FUN,
  CAT_STATE_LOVE,
  CAT_STATE_SLEEP,
  CAT_STATE_COUNT,
} CatStateLevel;

struct CatState {
  CatPropertyRef properties[CAT_STATE_COUNT]; // one per CatStateLevel; owned by the state
  CatStateHandler did_change;
  void *context;
};

// From any property: a level changed.
static void prv_property_did_change(CatPropertyRef cat_property, void *context) {
  CatStateRef cat_state = (CatStateRef)context;
  if (cat_state->did_change) {
    cat_state->did_change(cat_state, cat_state->context);
  }
}

// What prv_property_init needs for one level.
typedef struct {
  CatStateRef cat_state;          // the owner; its did_change is called when the level changes
  ClockRef clock;                 // wall time for counting
  const char *key;                // name in the log and in flash (CatPropertyOptions.key)
  uint32_t seconds;               // seconds of wall time per point
  uint8_t default_level;          // the level with nothing saved and after a reset
  CatPropertyDirection direction; // which way time moves it
} CatStatePropertyOptions;

static CatPropertyRef prv_property_init(CatStatePropertyOptions options) {
  return cat_property_init(CatPropertyOptions{
      .clock = options.clock,
      .key = options.key,
      .seconds = options.seconds,
      .default_level = options.default_level,
      .direction = options.direction,
      .did_change = prv_property_did_change,
      .context = options.cat_state,
  });
}

CatStateRef cat_state_init(CatStateOptions options) {
  GUARD_OPTIONS(options.clock, "CatState needs a clock");
  ALLOC_REF(CatStateRef, cat_state);
  cat_state->did_change = options.did_change;
  cat_state->context = options.context;

  cat_state->properties[CAT_STATE_FOOD] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "food",
      .seconds = CAT_STATE_FOOD_SECONDS,
      .default_level = CAT_STATE_FOOD_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_DOWN,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_FOOD], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_WATER] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "water",
      .seconds = CAT_STATE_WATER_SECONDS,
      .default_level = CAT_STATE_WATER_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_DOWN,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_WATER], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_FUN] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "fun",
      .seconds = CAT_STATE_FUN_SECONDS,
      .default_level = CAT_STATE_FUN_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_DOWN,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_FUN], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_LOVE] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "love",
      .seconds = CAT_STATE_LOVE_SECONDS,
      .default_level = CAT_STATE_LOVE_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_DOWN,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_LOVE], cat_state_deinit, cat_state);

  cat_state->properties[CAT_STATE_SLEEP] = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "sleep",
      .seconds = CAT_STATE_SLEEP_SECONDS,
      .default_level = CAT_STATE_SLEEP_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_UP,
  });
  GUARD_INIT(cat_state->properties[CAT_STATE_SLEEP], cat_state_deinit, cat_state);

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

CatPropertyRef cat_state_get_sleep(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->properties[CAT_STATE_SLEEP];
}

void cat_state_update(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  for (uint8_t i = 0; i < CAT_STATE_COUNT; i++) {
    cat_property_update(cat_state->properties[i]);
  }
}

void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake) {
  if (!cat_state) {
    return;
  }
  for (uint8_t i = 0; i < CAT_STATE_COUNT; i++) {
    cat_property_device_did_woke_up(cat_state->properties[i], wake);
  }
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
