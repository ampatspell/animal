#pragma once

#include "clock.h"
#include <stdint.h>

typedef struct Power *PowerRef; // opaque: struct is only defined in power.cpp

typedef struct {
  ClockRef clock; // times the voltage samples; must not be NULL and must outlive it
} PowerOptions;

// The battery at a glance.
typedef struct {
  int16_t voltage_mv; // the newest sample, mV; 0 if none could be read
  int8_t level;       // 0-100 %, -1 if it can't be read (see power_get_level)
  bool charging;      // best guess (see power_is_charging)
} PowerState;

// The battery: its voltage, sampled about once a minute, and what that says about the charge and charging. The
// CoreInk has no fuel gauge and no charger status the ESP32 can read, so both are estimated from the samples. They're
// kept in RTC memory, so the history carries on through deep sleep and its timer wake-ups (every wake-up restarts the
// sketch); it's cleared on power-on and reset, and dropped after 25 minutes without a sample. power_init takes a
// sample if the newest is about a minute old (or there's none); power_update takes the next ones while awake.
// Call after M5.begin(); create only one (the history is shared). Returns NULL if clock is NULL or allocation fails.
// Owned by the device (device.h; device_get_power).
PowerRef power_init(PowerOptions options);

// Call once per loop while awake: takes a sample once a minute. No-op for NULL.
void power_update(PowerRef power);

// Battery charge, 0-100 %, from the newest sample (linear from 3.3 V = 0 to 4.2 V = 100; rough, and 100 while on
// USB). -1 if it can't be read and for NULL.
int8_t power_get_level(PowerRef power);

// Best guess whether the battery is charging: the newest sample is at or above ~4.28 V (on USB it reads ~4.30-4.32 V,
// a full battery off USB settles at ~4.23 V), or the voltage rose since a sample at least 5 minutes older (asleep: the
// one before the sleep). It can stay true for a few minutes after unplugging, while the voltage settles. After a
// power-on, a dropped history or with the clock unset, only the 4.28 V part works until there are samples 5 minutes
// apart. false for NULL.
bool power_is_charging(PowerRef power);

// Voltage, level and charging together. voltage_mv 0, level -1 and charging false for NULL.
PowerState power_get_state(PowerRef power);

// Logs power_get_state as one LOG_INFO line. No-op for NULL.
void power_log(PowerRef power);

void power_deinit(PowerRef power);
