#include "cat_property.h"
#include "../../../base/util.h"
#include <Preferences.h>

#define CAT_PROPERTY_CHECK_MS 10000 // how often cat_property_update reads the clock (an I2C read of the RTC)
#define CAT_PROPERTY_MAX_KEY 13     // NVS keys are at most 15 characters, and the time's key adds "_s"

#define PREFS_NAMESPACE "cat"

struct CatProperty {
  ClockRef clock;
  const char *key;
  char seconds_key[CAT_PROPERTY_MAX_KEY + 3]; // "<key>_s"
  char down_key[CAT_PROPERTY_MAX_KEY + 3];    // "<key>_d"
  uint32_t interval;                          // seconds per point (on the way up, for a cycle)
  uint32_t down_interval;                     // a cycle's seconds per point on the way down
  CatPropertyHandler did_change;
  void *context;
  uint8_t default_level; // with nothing saved and after a reset
  CatPropertyDirection direction;
  uint8_t level;       // 0 to CAT_PROPERTY_MAX_LEVEL
  bool counting_down;  // a cycle on its way down
  uint32_t seconds;    // clock seconds the level is counted up to; 0: not started
  uint32_t checked_ms; // millis() of the last clock read in cat_property_update
  bool needs_save;     // changed since the last save
};

static void prv_load(CatPropertyRef cat_property) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, true)) {
    return; // nothing saved yet (the namespace doesn't exist until the first save)
  }
  cat_property->level = MIN(prefs.getUChar(cat_property->key, cat_property->default_level), CAT_PROPERTY_MAX_LEVEL);
  cat_property->seconds = prefs.getULong(cat_property->seconds_key, 0);
  cat_property->counting_down =
      cat_property->direction == CAT_PROPERTY_CYCLE && prefs.getUChar(cat_property->down_key, 0) != 0;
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
  if (cat_property->direction == CAT_PROPERTY_CYCLE) {
    prefs.putUChar(cat_property->down_key, cat_property->counting_down ? 1 : 0);
  }
  prefs.end();
  cat_property->needs_save = false;
}

// Sets the level; on a change saves and calls did_change.
static void prv_set_level(CatPropertyRef cat_property, uint8_t level) {
  level = MIN(level, CAT_PROPERTY_MAX_LEVEL);
  if (cat_property->level == level) {
    return;
  }
  cat_property->level = level;
  cat_property->needs_save = true;
  LOG_INFO("Cat %s level %d", cat_property->key, level);
  prv_save(cat_property);
  if (cat_property->did_change) {
    cat_property->did_change(cat_property, cat_property->context);
  }
}

// Moves the level a point (options.direction) for every interval passed since cat_property->seconds; the leftover
// seconds count towards the next one.
static void prv_count(CatPropertyRef cat_property) {
  if (cat_property->direction == CAT_PROPERTY_FIXED) {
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
  uint32_t elapsed = now - cat_property->seconds;
  uint32_t used = 0; // seconds turned into points
  uint32_t level = cat_property->level;
  bool down = cat_property->counting_down;
  bool turned = false;
  if (cat_property->direction == CAT_PROPERTY_CYCLE) {
    for (;;) { // runs up and down, turning round at the ends, until the time left is less than a point
      uint32_t interval = down ? cat_property->down_interval : cat_property->interval;
      uint32_t points = (elapsed - used) / interval;
      uint32_t to_end = down ? level : CAT_PROPERTY_MAX_LEVEL - level;
      if (points < to_end) {
        level = down ? level - points : level + points;
        used += points * interval;
        break;
      }
      level = down ? 0 : CAT_PROPERTY_MAX_LEVEL;
      used += to_end * interval;
      down = !down;
      turned = true;
    }
  } else {
    uint32_t points = elapsed / cat_property->interval;
    used = points * cat_property->interval;
    if (cat_property->direction == CAT_PROPERTY_COUNT_DOWN) {
      level = level > points ? level - points : 0;
    } else {
      level = MIN(level + points, (uint32_t)CAT_PROPERTY_MAX_LEVEL);
    }
  }
  if (used == 0 && !turned) {
    return;
  }
  cat_property->seconds += used;
  cat_property->needs_save = true;
  if (turned) {
    cat_property->counting_down = down;
    LOG_INFO("Cat %s turned round, now going %s", cat_property->key, down ? "down" : "up");
  }
  prv_set_level(cat_property, (uint8_t)level); // saves on a change
  if (cat_property->needs_save && turned) {
    prv_save(cat_property); // turned round but ended on the same level: keep the way through a power-off
  }
}

CatPropertyRef cat_property_init(CatPropertyOptions options) {
  GUARD_OPTIONS(options.clock && options.key && strlen(options.key) >= 1 &&
                    strlen(options.key) <= CAT_PROPERTY_MAX_KEY &&
                    (options.seconds > 0 || options.direction == CAT_PROPERTY_FIXED) &&
                    (options.down_seconds > 0 || options.direction != CAT_PROPERTY_CYCLE) &&
                    options.default_level <= CAT_PROPERTY_MAX_LEVEL,
                "CatProperty needs a clock, a key of 1-%d characters, seconds > 0 and default_level <= %d",
                CAT_PROPERTY_MAX_KEY, CAT_PROPERTY_MAX_LEVEL);
  ALLOC_REF(CatPropertyRef, cat_property);
  cat_property->clock = options.clock;
  cat_property->key = options.key;
  snprintf(cat_property->seconds_key, sizeof(cat_property->seconds_key), "%s_s", options.key);
  snprintf(cat_property->down_key, sizeof(cat_property->down_key), "%s_d", options.key);
  cat_property->interval = options.seconds;           // unused when fixed
  cat_property->down_interval = options.down_seconds; // used by a cycle only
  cat_property->did_change = options.did_change;
  cat_property->context = options.context;
  cat_property->default_level = options.default_level;
  cat_property->direction = options.direction;
  cat_property->level = options.default_level; // kept if nothing is saved
  prv_load(cat_property);
  return cat_property;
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
  if (!cat_property || cat_property->direction != CAT_PROPERTY_CYCLE || cat_property->counting_down == counting_down) {
    return false;
  }
  prv_count(cat_property); // the time so far still counts the old way
  cat_property->counting_down = counting_down;
  LOG_INFO("Cat %s turned round, now going %s", cat_property->key, counting_down ? "down" : "up");
  prv_save(cat_property);
  if (cat_property->did_change) {
    cat_property->did_change(cat_property, cat_property->context);
  }
  return true;
}

void cat_property_set_level(CatPropertyRef cat_property, uint8_t level) {
  if (!cat_property) {
    return;
  }
  prv_set_level(cat_property, level);
}

void cat_property_reset(CatPropertyRef cat_property) {
  if (!cat_property) {
    return;
  }
  cat_property->seconds = 0; // the next count starts from now
  cat_property->needs_save = false;
  uint8_t level = cat_property->level;
  cat_property->level = cat_property->default_level;
  cat_property->counting_down = false;
  LOG_INFO("Cat %s reset", cat_property->key);
  prv_count(cat_property);
  if (level != cat_property->level && cat_property->did_change) {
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
  LOG_INFO("Cat %s level %d%s", cat_property->key, cat_property->level,
           cat_property->counting_down ? " (going down)" : "");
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
