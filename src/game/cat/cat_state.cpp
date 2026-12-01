#include "cat_state.h"
#include "../../base/util.h"

struct CatState {
  CatPropertyRef food;  // owned by the state
  CatPropertyRef water; // owned by the state
  CatPropertyRef sleep; // owned by the state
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

  cat_state->food = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "food",
      .seconds = CAT_STATE_FOOD_SECONDS,
      .default_level = CAT_STATE_FOOD_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_DOWN,
  });
  GUARD_INIT(cat_state->food, cat_state_deinit, cat_state);

  cat_state->water = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "water",
      .seconds = CAT_STATE_WATER_SECONDS,
      .default_level = CAT_STATE_WATER_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_DOWN,
  });
  GUARD_INIT(cat_state->water, cat_state_deinit, cat_state);

  cat_state->sleep = prv_property_init(CatStatePropertyOptions{
      .cat_state = cat_state,
      .clock = options.clock,
      .key = "sleep",
      .seconds = CAT_STATE_SLEEP_SECONDS,
      .default_level = CAT_STATE_SLEEP_DEFAULT,
      .direction = CAT_PROPERTY_COUNT_UP,
  });
  GUARD_INIT(cat_state->sleep, cat_state_deinit, cat_state);

  return cat_state;
}

uint8_t cat_state_get_food_level(CatStateRef cat_state) {
  if (!cat_state) {
    return 0;
  }
  return cat_property_get_level(cat_state->food);
}

void cat_state_set_food_level(CatStateRef cat_state, uint8_t level) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(cat_state->food, level);
}

uint8_t cat_state_get_water_level(CatStateRef cat_state) {
  if (!cat_state) {
    return 0;
  }
  return cat_property_get_level(cat_state->water);
}

void cat_state_set_water_level(CatStateRef cat_state, uint8_t level) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(cat_state->water, level);
}

uint8_t cat_state_get_sleep_level(CatStateRef cat_state) {
  if (!cat_state) {
    return 0;
  }
  return cat_property_get_level(cat_state->sleep);
}

void cat_state_set_sleep_level(CatStateRef cat_state, uint8_t level) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(cat_state->sleep, level);
}

void cat_state_reset(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_erase_all();
  cat_property_reset(cat_state->food);
  cat_property_reset(cat_state->water);
  cat_property_reset(cat_state->sleep);
}

CatPropertyRef cat_state_get_food(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->food;
}

CatPropertyRef cat_state_get_water(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->water;
}

CatPropertyRef cat_state_get_sleep(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->sleep;
}

void cat_state_update(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_update(cat_state->food);
  cat_property_update(cat_state->water);
  cat_property_update(cat_state->sleep);
}

void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake) {
  if (!cat_state) {
    return;
  }
  cat_property_device_did_woke_up(cat_state->food, wake);
  cat_property_device_did_woke_up(cat_state->water, wake);
  cat_property_device_did_woke_up(cat_state->sleep, wake);
}

void cat_state_device_will_go_to_sleep(CatStateRef cat_state, RunloopSleep reason) {
  if (!cat_state) {
    return;
  }
  cat_property_device_will_go_to_sleep(cat_state->food, reason);
  cat_property_device_will_go_to_sleep(cat_state->water, reason);
  cat_property_device_will_go_to_sleep(cat_state->sleep, reason);
}

void cat_state_deinit(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_deinit(cat_state->sleep);
  cat_property_deinit(cat_state->water);
  cat_property_deinit(cat_state->food);
  free(cat_state);
}
