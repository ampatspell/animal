#include "cat_property.h"
#include "../../../base/util.h"
#include <Preferences.h>

#define CAT_PROPERTY_CHECK_MS 10000 // how often cat_property_update reads the clock (an I2C read of the RTC)
#define CAT_PROPERTY_MAX_KEY 13     // NVS keys are at most 15 characters, and the time's and way's keys add "_s", "_d"

#define PREFS_NAMESPACE "cat"

struct CatProperty {
  ClockRef clock;
  const char *key;
  char seconds_key[CAT_PROPERTY_MAX_KEY + 3]; // "<key>_s"
  char down_key[CAT_PROPERTY_MAX_KEY + 3];    // "<key>_d"
  char paused_key[CAT_PROPERTY_MAX_KEY + 3];  // "<key>_p"
  CatPropertyStep step;                       // NULL: doesn't move with time
  uint32_t interval;                          // seconds per point going up
  uint32_t down_interval;                     // seconds per point going down
  CatPropertyHandler did_change;
  void *context;
  uint8_t default_level; // with nothing saved and after a reset
  bool default_paused;   // with nothing saved and after a reset
  bool paused;           // time passes without points (cat_property_set_paused)
  uint8_t level;         // 0 to CAT_PROPERTY_MAX_LEVEL
  bool counting_down;    // the way it's going (the step's *down)
  uint32_t seconds;      // clock seconds the level is counted up to; 0: not started
  uint32_t checked_ms;   // millis() of the last clock read in cat_property_update
  bool needs_save;       // changed since the last save
};

uint8_t cat_property_step_up(uint8_t level, bool *down) {
  return level < CAT_PROPERTY_MAX_LEVEL ? level + 1 : level;
}

uint8_t cat_property_step_down(uint8_t level, bool *down) {
  return level > 0 ? level - 1 : level;
}

uint8_t cat_property_step_cycle(uint8_t level, bool *down) {
  if (*down) {
    level = level > 0 ? level - 1 : 0;
    *down = level > 0; // turns round at 0
  } else {
    level = level < CAT_PROPERTY_MAX_LEVEL ? level + 1 : CAT_PROPERTY_MAX_LEVEL;
    *down = level == CAT_PROPERTY_MAX_LEVEL; // turns round at the top
  }
  return level;
}

static void prv_load(CatPropertyRef cat_property) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, true)) {
    return; // nothing saved yet (the namespace doesn't exist until the first save)
  }
  cat_property->level = MIN(prefs.getUChar(cat_property->key, cat_property->default_level), CAT_PROPERTY_MAX_LEVEL);
  cat_property->seconds = prefs.getULong(cat_property->seconds_key, 0);
  cat_property->counting_down = prefs.getUChar(cat_property->down_key, 0) != 0;
  cat_property->paused = prefs.getUChar(cat_property->paused_key, cat_property->default_paused ? 1 : 0) != 0;
  prefs.end();
}

static void prv_save(CatPropertyRef cat_property) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, false)) {
    LOG_ERROR("CatProperty %s: can't open preferences", cat_property->key);
    return;
  }
  prefs.putUChar(cat_property->key, cat_property->level);
  prefs.putULong(cat_property->seconds_key, cat_property->seconds);
  prefs.putUChar(cat_property->down_key, cat_property->counting_down ? 1 : 0);
  prefs.putUChar(cat_property->paused_key, cat_property->paused ? 1 : 0);
  prefs.end();
  cat_property->needs_save = false;
}

// Takes the new time, level and way: logs and saves if the level or the way changed (a time that only moved is saved
// before sleep) and then calls did_change.
static void prv_apply(CatPropertyRef cat_property, uint32_t seconds, uint8_t level, bool down) {
  bool changed = level != cat_property->level;
  bool turned = down != cat_property->counting_down;
  if (seconds != cat_property->seconds) {
    cat_property->seconds = seconds;
    cat_property->needs_save = true;
  }
  if (!changed && !turned) {
    return;
  }
  cat_property->level = level;
  cat_property->counting_down = down;
  if (turned) {
    LOG_INFO("Cat %s turned round, now going %s", cat_property->key, down ? "down" : "up");
  }
  prv_save(cat_property);
  if (cat_property->did_change) {
    cat_property->did_change(cat_property, cat_property->context);
  }
}

// Moves the level with the step, one point for every interval passed since cat_property->seconds; the leftover seconds
// count towards the next one.
static void prv_count(CatPropertyRef cat_property) {
  if (!cat_property->step) {
    return;
  }
  uint32_t now = clock_get_seconds(cat_property->clock);
  if (now == 0) {
    return; // time unknown
  }
  if (cat_property->seconds == 0 || now < cat_property->seconds) { // first run, or the clock went backwards
    cat_property->seconds = now;
    cat_property->needs_save = true;
    return;
  }
  if (cat_property->paused) { // time passes without points: counting picks up from now when it's unpaused
    if (cat_property->seconds != now) {
      cat_property->seconds = now;
      cat_property->needs_save = true;
    }
    return;
  }
  uint32_t seconds = cat_property->seconds;
  uint8_t level = cat_property->level;
  bool down = cat_property->counting_down;
  for (;;) {
    uint32_t interval = down ? cat_property->down_interval : cat_property->interval;
    if (now - seconds < interval) {
      break; // less than a point left
    }
    bool was_down = down;
    uint8_t next = MIN(cat_property->step(level, &down), CAT_PROPERTY_MAX_LEVEL);
    if (next == level && down == was_down) { // stuck at an end: the rest of the time passes without points
      seconds += (now - seconds) / interval * interval;
      break;
    }
    seconds += interval;
    level = next;
  }
  prv_apply(cat_property, seconds, level, down);
}

CatPropertyRef cat_property_init(CatPropertyOptions options) {
  GUARD_OPTIONS(options.clock && options.key && strlen(options.key) >= 1 &&
                    strlen(options.key) <= CAT_PROPERTY_MAX_KEY && (options.seconds > 0 || !options.step) &&
                    options.default_level <= CAT_PROPERTY_MAX_LEVEL,
                "CatProperty needs a clock, a key of 1-%d characters, seconds > 0 with a step and default_level <= %d",
                CAT_PROPERTY_MAX_KEY, CAT_PROPERTY_MAX_LEVEL);
  ALLOC_REF(CatPropertyRef, cat_property);
  cat_property->clock = options.clock;
  cat_property->key = options.key;
  snprintf(cat_property->seconds_key, sizeof(cat_property->seconds_key), "%s_s", options.key);
  snprintf(cat_property->down_key, sizeof(cat_property->down_key), "%s_d", options.key);
  snprintf(cat_property->paused_key, sizeof(cat_property->paused_key), "%s_p", options.key);
  cat_property->step = options.step;
  cat_property->interval = options.seconds;
  cat_property->down_interval = options.down_seconds > 0 ? options.down_seconds : options.seconds;
  cat_property->did_change = options.did_change;
  cat_property->context = options.context;
  cat_property->default_level = options.default_level;
  cat_property->default_paused = options.default_paused;
  cat_property->paused = options.default_paused; // kept if nothing is saved
  cat_property->level = options.default_level;   // kept if nothing is saved
  prv_load(cat_property);
  return cat_property;
}

const char *cat_property_get_key(CatPropertyRef cat_property) {
  if (!cat_property) {
    return NULL;
  }
  return cat_property->key;
}

uint8_t cat_property_get_level(CatPropertyRef cat_property) {
  if (!cat_property) {
    return 0;
  }
  return cat_property->level;
}

bool cat_property_is_counting_down(CatPropertyRef cat_property) {
  return cat_property && cat_property->counting_down;
}

bool cat_property_set_counting_down(CatPropertyRef cat_property, bool counting_down) {
  if (!cat_property || !cat_property->step || cat_property->counting_down == counting_down) {
    return false;
  }
  prv_count(cat_property); // the time so far still counts the old way
  prv_apply(cat_property, cat_property->seconds, cat_property->level, counting_down);
  return true;
}

bool cat_property_is_paused(CatPropertyRef cat_property) {
  return cat_property && cat_property->paused;
}

bool cat_property_set_paused(CatPropertyRef cat_property, bool paused) {
  if (!cat_property || cat_property->paused == paused) {
    return false;
  }
  prv_count(cat_property); // the time so far still counts the old way
  cat_property->paused = paused;
  LOG_INFO("Cat %s %s", cat_property->key, paused ? "paused" : "counting again");
  prv_save(cat_property);
  return true;
}

void cat_property_set_level(CatPropertyRef cat_property, uint8_t level) {
  if (!cat_property) {
    return;
  }
  prv_apply(cat_property, cat_property->seconds, MIN(level, CAT_PROPERTY_MAX_LEVEL), cat_property->counting_down);
}

void cat_property_adjust(CatPropertyRef cat_property, int16_t delta) {
  if (!cat_property) {
    return;
  }
  int16_t level = (int16_t)cat_property->level + delta;
  cat_property_set_level(cat_property, (uint8_t)CLAMP(level, 0, CAT_PROPERTY_MAX_LEVEL));
}

void cat_property_reset(CatPropertyRef cat_property) {
  if (!cat_property) {
    return;
  }
  uint8_t level = cat_property->level;
  bool down = cat_property->counting_down;
  cat_property->seconds = 0; // the next count starts from now
  cat_property->level = cat_property->default_level;
  cat_property->counting_down = false;
  cat_property->paused = cat_property->default_paused;
  cat_property->needs_save = false;
  LOG_INFO("Cat %s reset", cat_property->key);
  prv_count(cat_property);
  if ((level != cat_property->level || down != cat_property->counting_down) && cat_property->did_change) {
    cat_property->did_change(cat_property, cat_property->context);
  }
}

void cat_property_erase_all(void) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, false)) {
    LOG_ERROR("CatProperty: can't open preferences");
    return;
  }
  bool ok = prefs.clear();
  prefs.end();
  LOG_INFO("Cat properties %s from flash", ok ? "erased" : "NOT erased");
}

void cat_property_update(CatPropertyRef cat_property) {
  if (!cat_property) {
    return;
  }
  uint32_t now_ms = millis();
  if (now_ms - cat_property->checked_ms < CAT_PROPERTY_CHECK_MS) {
    return;
  }
  cat_property->checked_ms = now_ms;
  prv_count(cat_property);
}

void cat_property_device_did_woke_up(CatPropertyRef cat_property, DeviceWake wake) {
  if (!cat_property) {
    return;
  }
  cat_property->checked_ms = millis();
  prv_count(cat_property);
}

void cat_property_device_will_go_to_sleep(CatPropertyRef cat_property, RunloopSleep reason) {
  if (!cat_property) {
    return;
  }
  if (cat_property->needs_save) {
    prv_save(cat_property);
  }
}

void cat_property_deinit(CatPropertyRef cat_property) {
  if (!cat_property) {
    return;
  }
  free(cat_property);
}
