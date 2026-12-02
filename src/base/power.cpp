#include "power.h"
#include "util.h"
#include <M5Unified.h>

// Tune on the board with the POWER_LOG lines.
// One voltage sample a minute while awake, and one on every boot (a timer wake-up every 10 minutes while asleep) if
// the newest is a minute old.
#define BATTERY_SAMPLE_MS 60000
// On boot, a sample this much short of a minute old counts as a minute old: the clock has whole seconds.
#define BATTERY_BOOT_SLACK_MS 5000
// Charging: the voltage rose by BATTERY_RISE_MV since the newest sample at least BATTERY_RISE_WINDOW_S older (5
// minutes while awake, the one before the sleep while asleep). Compared with a recent sample, not the oldest kept, so
// a drop after unplugging ends it at the next sample.
#define BATTERY_RISE_WINDOW_S 300
#define BATTERY_RISE_MV 15
// Charging too at or above this: on USB the reading is ~4.30-4.32 V, a full battery off USB settles at ~4.23 V (it
// reads above this for a few minutes after unplugging).
#define BATTERY_ON_USB_MV 4280
// The charge, linear between these (a full battery rests at ~4.23 V on this board).
#define BATTERY_EMPTY_MV 3300
#define BATTERY_FULL_MV 4200
// A history whose newest sample is older than this is dropped: more than the runloop's 10 minutes between timer
// wake-ups, so it carries on through them, but not through a long time without (sleep off, or no wake-ups).
#define BATTERY_STALE_S 1500
#define BATTERY_SAMPLES 8 // history kept: enough to reach BATTERY_RISE_WINDOW_S back at a sample a minute
#define BATTERY_READS 8   // ADC reads averaged per sample

#define POWER_LOG 1 // log every sample

// One battery voltage sample.
typedef struct {
  int16_t mv; // mV
  uint32_t s; // clock_get_seconds when it was taken; 0: unknown
} BatterySample;

// The battery voltage samples, for power_is_charging. Kept in RTC memory, so the history carries on through deep sleep
// (every wake-up restarts the sketch), and a rise shows up while the board sleeps too. Zeroed on power-on and reset.
typedef struct {
  BatterySample samples[BATTERY_SAMPLES]; // ring
  uint8_t count;                          // samples taken, up to BATTERY_SAMPLES
  uint8_t next;                           // ring slot for the next sample
} BatteryHistory;

RTC_DATA_ATTR static BatteryHistory s_battery_history;

struct Power {
  ClockRef clock;
  BatteryHistory *history; // s_battery_history
  uint32_t sampled_ms;     // millis() of the newest sample (earlier than boot if it was taken before a sleep)
};

// Averaged battery voltage in mV; <= 0 if it can't be read.
static int16_t prv_read_battery_mv(void) {
  int32_t sum = 0;
  for (int i = 0; i < BATTERY_READS; i++) {
    int16_t mv = M5.Power.getBatteryVoltage();
    if (mv <= 0) {
      return mv;
    }
    sum += mv;
  }
  return (int16_t)(sum / BATTERY_READS);
}

// The sample `back` before the newest (0: the newest). There must be more than `back` samples.
static BatterySample prv_sample(PowerRef power, uint8_t back) {
  BatteryHistory *history = power->history;
  return history->samples[(history->next + 2 * BATTERY_SAMPLES - 1 - back) % BATTERY_SAMPLES];
}

static void prv_take_sample(PowerRef power) {
  power->sampled_ms = millis();
  int16_t mv = prv_read_battery_mv();
  if (mv <= 0) {
    LOG_ERROR("Battery voltage can't be read");
    return;
  }
  BatteryHistory *history = power->history;
  history->samples[history->next] = BatterySample{.mv = mv, .s = clock_get_seconds(power->clock)};
  history->next = (history->next + 1) % BATTERY_SAMPLES;
  if (history->count < BATTERY_SAMPLES) {
    history->count++;
  }
#if POWER_LOG
  power_log(power);
#endif
}

// On boot: carries on with the history from before the sleep. Takes a sample now only if the newest is about a minute
// old (BATTERY_BOOT_SLACK_MS) or there is none; otherwise schedules the next one a minute after it. Drops a stale
// history first.
static void prv_start(PowerRef power) {
  BatteryHistory *history = power->history;
  uint32_t now_s = clock_get_seconds(power->clock);
  uint32_t newest_s = history->count > 0 ? prv_sample(power, 0).s : 0;
  if (history->count > 0 && (now_s == 0 || newest_s == 0 || now_s < newest_s || now_s - newest_s > BATTERY_STALE_S)) {
    *history = BatteryHistory{}; // can't tell how old it is, or too old to say anything about now
  }
  uint32_t age_ms = history->count > 0 ? (now_s - newest_s) * 1000 : BATTERY_SAMPLE_MS;
  if (age_ms + BATTERY_BOOT_SLACK_MS >= BATTERY_SAMPLE_MS) {
    prv_take_sample(power);
  } else {
    power->sampled_ms = millis() - age_ms; // the next sample in power_update, a minute after the newest
#if POWER_LOG
    power_log(power);
#endif
  }
}

PowerRef power_init(PowerOptions options) {
  GUARD_OPTIONS(options.clock, "Power needs a clock");
  ALLOC_REF(PowerRef, power);
  power->clock = options.clock;
  power->history = &s_battery_history;
  prv_start(power);
  return power;
}

void power_update(PowerRef power) {
  if (!power) {
    return;
  }
  if (millis() - power->sampled_ms >= BATTERY_SAMPLE_MS) {
    prv_take_sample(power);
  }
}

int8_t power_get_level(PowerRef power) {
  if (!power) {
    return -1;
  }
  int32_t mv = power->history->count > 0 ? prv_sample(power, 0).mv : prv_read_battery_mv();
  if (mv <= 0) {
    return -1;
  }
  int32_t level = (mv - BATTERY_EMPTY_MV) * 100 / (BATTERY_FULL_MV - BATTERY_EMPTY_MV);
  return (int8_t)CLAMP(level, 0, 100);
}

bool power_is_charging(PowerRef power) {
  if (!power || power->history->count == 0) {
    return false;
  }
  BatterySample newest = prv_sample(power, 0);
  if (newest.mv >= BATTERY_ON_USB_MV) {
    return true;
  }
  if (newest.s == 0) {
    return false; // the clock isn't set: can't tell how far apart the samples are
  }
  for (uint8_t back = 1; back < power->history->count; back++) {
    BatterySample older = prv_sample(power, back);
    if (older.s == 0 || older.s > newest.s) {
      return false;
    }
    if (newest.s - older.s >= BATTERY_RISE_WINDOW_S) {
      return newest.mv - older.mv >= BATTERY_RISE_MV;
    }
  }
  return false; // no sample old enough yet
}

PowerState power_get_state(PowerRef power) {
  if (!power) {
    return PowerState{.voltage_mv = 0, .level = -1, .charging = false};
  }
  return PowerState{
      .voltage_mv = power->history->count > 0 ? prv_sample(power, 0).mv : (int16_t)0,
      .level = power_get_level(power),
      .charging = power_is_charging(power),
  };
}

void power_log(PowerRef power) {
  if (!power) {
    return;
  }
  PowerState state = power_get_state(power);
  LOG_INFO("Battery %d mV, %d%%, charging: %s", state.voltage_mv, state.level, state.charging ? "yes" : "no");
}

void power_deinit(PowerRef power) {
  if (!power) {
    return;
  }
  free(power);
}
