#pragma once

#include "../../../base/device.h"

typedef struct BatteryLayer *BatteryLayerRef; // opaque: struct is only defined in battery_layer.cpp

// How many bars the battery has.
#define BATTERY_LAYER_STEPS 10

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
  DeviceRect frame; // the strip it draws in, px; the battery sits at its right end, centred vertically and as far from
                    // the right as from the top; must not be empty
} BatteryLayerOptions;

// A small battery with BATTERY_LAYER_STEPS bars, of which it fills the number set with battery_layer_set_steps
// (starts at -1). Draws only when battery_layer_render is called. battery_layer_init draws nothing. Returns NULL if
// device is NULL, frame is empty or allocation fails.
// Owned by the battery (battery.h).
BatteryLayerRef battery_layer_init(BatteryLayerOptions options);

// The frame given at init. All zero for NULL.
DeviceRect battery_layer_get_frame(BatteryLayerRef battery_layer);

// How many bars to fill: 0-BATTERY_LAYER_STEPS, or -1 for unknown (just the outline); clamped. Drawn by the next
// battery_layer_render. No-op for NULL.
void battery_layer_set_steps(BatteryLayerRef battery_layer, int8_t steps);

// Charging: shows a lightning bolt on top, taller than the outline (starts false). Drawn by the
// next battery_layer_render. No-op for NULL.
void battery_layer_set_charging(BatteryLayerRef battery_layer, bool charging);

// Draws the battery right away (white behind it), inside the caller's startWrite/endWrite (or as a partial refresh of
// its own). No-op for NULL.
void battery_layer_render(BatteryLayerRef battery_layer);

void battery_layer_deinit(BatteryLayerRef battery_layer);
