#pragma once

#include "../../base/device.h"

typedef struct Battery *BatteryRef; // opaque: struct is only defined in battery.cpp

typedef struct {
  DeviceRef device;      // reads the battery and draws on its display; must not be NULL and must outlive the battery
  uint16_t stats_height; // px taken by the stats at the top of the display; the battery sits at the right end of that
                         // strip; must be > 0
} BatteryOptions;

// The battery's charge at a glance, for the sleep screen. Owns the battery layer (battery_layer.h) and places it in
// the strip the stats take at the top of the display. Nothing draws it in the game loop: the sleep screen
// (sleep.h) owns it and calls battery_draw inside the full refresh before a sleep. battery_init draws nothing.
// Returns NULL if device is NULL, stats_height is 0 or allocation fails.
// Owned by the sleep screen (sleep.h).
BatteryRef battery_init(BatteryOptions options);

// The bars the battery shows for the charge now (power_get_level): 0-BATTERY_LAYER_STEPS (10), rounded up so
// any charge left shows at least one bar; -1 (unknown) while battery_is_charging (the voltage says nothing about the
// charge then), if the level can't be read and for NULL.
int8_t battery_get_steps(BatteryRef battery);

// Best guess whether it's charging (power_is_charging: rough, and slow to change). false for NULL.
bool battery_is_charging(BatteryRef battery);

// Draws the battery right away: battery_get_steps bars, or while battery_is_charging just the outline with a lightning
// bolt on top; inside
// the caller's startWrite/endWrite (or as a partial refresh of its own). No-op for NULL.
void battery_draw(BatteryRef battery);

void battery_deinit(BatteryRef battery);
