#include "battery_layer.h"
#include "../../../base/util.h"
#include "../../ui/progress_bar.h"

#define BATTERY_LAYER_BAR_WIDTH 2 // px
#define BATTERY_LAYER_BAR_GAP 1   // px between bars
#define BATTERY_LAYER_BAR_HEIGHT 6
#define BATTERY_LAYER_PADDING 1 // px of white between the outline and the bars

// The body: outline (1 px) + padding + the bars.
#define BATTERY_LAYER_BARS_WIDTH                                                                                       \
  (BATTERY_LAYER_STEPS * BATTERY_LAYER_BAR_WIDTH + (BATTERY_LAYER_STEPS - 1) * BATTERY_LAYER_BAR_GAP)
#define BATTERY_LAYER_BODY_WIDTH (BATTERY_LAYER_BARS_WIDTH + 2 * (1 + BATTERY_LAYER_PADDING))
#define BATTERY_LAYER_BODY_HEIGHT (BATTERY_LAYER_BAR_HEIGHT + 2 * (1 + BATTERY_LAYER_PADDING))

// While charging: a lightning bolt in the middle of the body, in place of the bars ('#' black, '.' white). As tall as
// the inside of the outline.
#define BATTERY_LAYER_BOLT_WIDTH 7
#define BATTERY_LAYER_BOLT_HEIGHT (BATTERY_LAYER_BODY_HEIGHT - 2)
// clang-format off
static const char *const s_bolt[BATTERY_LAYER_BOLT_HEIGHT] = {
  "....##.",
  "...##..",
  "..##...",
  ".######",
  "######.",
  "...##..",
  "..##...",
  ".##....",
};
// clang-format on

struct BatteryLayer {
  DeviceRef device;
  DeviceRect frame;
  int8_t steps;  // -1 (unknown) to BATTERY_LAYER_STEPS
  bool charging; // shows the bolt instead of the bars
};

BatteryLayerRef battery_layer_init(BatteryLayerOptions options) {
  GUARD_OPTIONS(options.device && options.frame.width && options.frame.height,
                "BatteryLayer needs a device and a frame");
  ALLOC_REF(BatteryLayerRef, battery_layer);
  battery_layer->device = options.device;
  battery_layer->frame = options.frame;
  battery_layer->steps = -1;
  return battery_layer;
}

DeviceRect battery_layer_get_frame(BatteryLayerRef battery_layer) {
  if (!battery_layer) {
    return DeviceRect{};
  }
  return battery_layer->frame;
}

void battery_layer_set_steps(BatteryLayerRef battery_layer, int8_t steps) {
  if (!battery_layer) {
    return;
  }
  battery_layer->steps = CLAMP(steps, -1, BATTERY_LAYER_STEPS);
}

void battery_layer_set_charging(BatteryLayerRef battery_layer, bool charging) {
  if (!battery_layer) {
    return;
  }
  battery_layer->charging = charging;
}

static void prv_render_bolt(M5GFX *display, int16_t x, int16_t y) {
  for (int16_t row = 0; row < BATTERY_LAYER_BOLT_HEIGHT; row++) {
    for (int16_t col = 0; col < BATTERY_LAYER_BOLT_WIDTH; col++) {
      if (s_bolt[row][col] == '#') {
        display->drawPixel(x + col, y + row, TFT_BLACK);
      }
    }
  }
}

void battery_layer_render(BatteryLayerRef battery_layer) {
  if (!battery_layer) {
    return;
  }
  M5GFX *display = device_get_display(battery_layer->device);
  DeviceRect frame = battery_layer->frame;
  int8_t steps = battery_layer->steps;

  int16_t margin = (frame.height - BATTERY_LAYER_BODY_HEIGHT) / 2; // centred vertically, as far from the right end
  int16_t x = frame.x + frame.width - margin - BATTERY_LAYER_BODY_WIDTH;
  int16_t y = frame.y + margin;

  display->startWrite();
  progress_bar_render(
      display, DeviceRect{.x = x, .y = y, .width = BATTERY_LAYER_BODY_WIDTH, .height = BATTERY_LAYER_BODY_HEIGHT},
      ProgressBarOptions{
          .value = battery_layer->charging ? (int16_t)-1 : steps, // charging: just the outline
          .max = BATTERY_LAYER_STEPS,
          .steps = BATTERY_LAYER_STEPS,
          .gap = BATTERY_LAYER_BAR_GAP,
          .padding = BATTERY_LAYER_PADDING,
      });
  if (battery_layer->charging) {
    prv_render_bolt(display, x + (BATTERY_LAYER_BODY_WIDTH - BATTERY_LAYER_BOLT_WIDTH) / 2, y + 1);
  }
  display->endWrite(); // refreshes the panel, unless the caller has a startWrite open
}

void battery_layer_deinit(BatteryLayerRef battery_layer) {
  if (!battery_layer) {
    return;
  }
  free(battery_layer);
}
