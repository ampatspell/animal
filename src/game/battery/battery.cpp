#include "battery.h"
#include "../../base/util.h"
#include "base/battery_layer.h"

struct Battery {
  DeviceRef device;
  BatteryLayerRef battery_layer; // owned by the battery
};

BatteryRef battery_init(BatteryOptions options) {
  GUARD_OPTIONS(options.device && options.stats_height > 0, "Battery needs a device and the stats' height");
  ALLOC_REF(BatteryRef, battery);
  battery->device = options.device;

  DeviceSize display = device_get_display_size(options.device);
  battery->battery_layer = battery_layer_init(BatteryLayerOptions{
      .device = options.device,
      .frame = DeviceRect{.x = 0, .y = 0, .width = display.width, .height = options.stats_height},
  });
  GUARD_INIT(battery->battery_layer, battery_deinit, battery);

  return battery;
}

int8_t battery_get_steps(BatteryRef battery) {
  if (!battery || battery_is_charging(battery)) {
    return -1;
  }
  int8_t level = power_get_level(device_get_power(battery->device));
  if (level < 0) {
    return -1;
  }
  return (int8_t)((level * BATTERY_LAYER_STEPS + 99) / 100); // rounded up: 1 % still shows a bar
}

bool battery_is_charging(BatteryRef battery) {
  return battery && power_is_charging(device_get_power(battery->device));
}

void battery_draw(BatteryRef battery) {
  if (!battery) {
    return;
  }
  battery_layer_set_steps(battery->battery_layer, battery_get_steps(battery));
  battery_layer_set_charging(battery->battery_layer, battery_is_charging(battery));
  battery_layer_render(battery->battery_layer);
}

void battery_deinit(BatteryRef battery) {
  if (!battery) {
    return;
  }
  battery_layer_deinit(battery->battery_layer);
  free(battery);
}
