#include "cat_state.h"
#include "../../base/util.h"

struct CatState {
  CatPropertyRef hungry; // owned by the state
  CatPropertyRef sleep;  // owned by the state
  CatStateHandler did_change;
  void *context;
};

// From either property: a level changed.
static void prv_property_did_change(CatPropertyRef cat_property, void *context) {
  CatStateRef cat_state = (CatStateRef)context;
  if (cat_state->did_change) {
    cat_state->did_change(cat_state, cat_state->context);
  }
}

CatStateRef cat_state_init(CatStateOptions options) {
  GUARD_OPTIONS(options.clock, "CatState needs a clock");
  ALLOC_REF(CatStateRef, cat_state);
  cat_state->did_change = options.did_change;
  cat_state->context = options.context;

  cat_state->hungry = cat_property_init(CatPropertyOptions{
      .clock = options.clock,
      .key = "hungry",
      .seconds = CAT_STATE_HUNGRY_SECONDS,
      .default_level = 50,
      .did_change = prv_property_did_change,
      .context = cat_state,
  });
  GUARD_INIT(cat_state->hungry, cat_state_deinit, cat_state);

  cat_state->sleep = cat_property_init(CatPropertyOptions{
      .clock = options.clock,
      .key = "sleep",
      .seconds = CAT_STATE_SLEEP_SECONDS,
      .default_level = 90,
      .did_change = prv_property_did_change,
      .context = cat_state,
  });
  GUARD_INIT(cat_state->sleep, cat_state_deinit, cat_state);

  return cat_state;
}

uint8_t cat_state_get_hungry_level(CatStateRef cat_state) {
  if (!cat_state) {
    return 0;
  }
  return cat_property_get_level(cat_state->hungry);
}

void cat_state_set_hungry_level(CatStateRef cat_state, uint8_t level) {
  if (!cat_state) {
    return;
  }
  cat_property_set_level(cat_state->hungry, level);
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
  cat_property_reset(cat_state->hungry);
  cat_property_reset(cat_state->sleep);
}

CatPropertyRef cat_state_get_hungry(CatStateRef cat_state) {
  if (!cat_state) {
    return NULL;
  }
  return cat_state->hungry;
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
  cat_property_update(cat_state->hungry);
  cat_property_update(cat_state->sleep);
}

void cat_state_device_did_woke_up(CatStateRef cat_state, DeviceWake wake) {
  if (!cat_state) {
    return;
  }
  cat_property_device_did_woke_up(cat_state->hungry, wake);
  cat_property_device_did_woke_up(cat_state->sleep, wake);
}

void cat_state_device_will_go_to_sleep(CatStateRef cat_state, RunloopSleep reason) {
  if (!cat_state) {
    return;
  }
  cat_property_device_will_go_to_sleep(cat_state->hungry, reason);
  cat_property_device_will_go_to_sleep(cat_state->sleep, reason);
}

void cat_state_deinit(CatStateRef cat_state) {
  if (!cat_state) {
    return;
  }
  cat_property_deinit(cat_state->sleep);
  cat_property_deinit(cat_state->hungry);
  free(cat_state);
}
