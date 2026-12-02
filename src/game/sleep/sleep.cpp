#include "sleep.h"
#include "../../base/util.h"
#include "../battery/battery.h"

// What the sleep screen on the e-ink shows.
typedef struct {
  bool drawn;           // false: nothing drawn since power-on (the rest is meaningless)
  CatAnimation mood;    // cat_get_mood
  int8_t battery_steps; // battery_get_steps
  bool charging;        // battery_is_charging
} SleepShown;

// Kept in RTC memory through deep sleep; zeroed (not drawn) on power-on and reset.
RTC_DATA_ATTR static SleepShown s_shown;

struct Sleep {
  DeviceRef device;
  CatRef cat;
  BatteryRef battery; // owned by the sleep screen
};

// What the sleep screen would show now.
static SleepShown prv_now(SleepRef sleep) {
  return SleepShown{
      .drawn = true,
      .mood = cat_get_mood(sleep->cat),
      .battery_steps = battery_get_steps(sleep->battery),
      .charging = battery_is_charging(sleep->battery),
  };
}

static bool prv_same(SleepShown a, SleepShown b) {
  return a.drawn == b.drawn && a.mood == b.mood && a.battery_steps == b.battery_steps && a.charging == b.charging;
}

// Inside the full refresh: the battery at the top and the last frame of the cat's mood.
static void prv_draw(void *context) {
  SleepRef sleep = (SleepRef)context;
  battery_draw(sleep->battery);
  cat_draw_mood(sleep->cat);
}

SleepRef sleep_init(SleepOptions options) {
  GUARD_OPTIONS(options.device && options.cat && options.stats_height > 0,
                "Sleep needs a device, a cat and the stats' height");
  ALLOC_REF(SleepRef, sleep);
  sleep->device = options.device;
  sleep->cat = options.cat;

  sleep->battery = battery_init(BatteryOptions{
      .device = options.device,
      .stats_height = options.stats_height,
  });
  GUARD_INIT(sleep->battery, sleep_deinit, sleep);

  return sleep;
}

void sleep_device_will_go_to_sleep(SleepRef sleep, RunloopSleep reason) {
  if (!sleep) {
    return;
  }
  SleepShown now = prv_now(sleep);
  if (reason == RUNLOOP_SLEEP_PERIODIC) {
    if (prv_same(now, s_shown)) {
      return;
    }
    LOG_INFO("Mood or battery changed while asleep: redrawing the sleep screen");
  }
  device_full_refresh(sleep->device, prv_draw, sleep); // stays on the e-ink while the board sleeps
  s_shown = now;
}

void sleep_deinit(SleepRef sleep) {
  if (!sleep) {
    return;
  }
  battery_deinit(sleep->battery);
  free(sleep);
}
