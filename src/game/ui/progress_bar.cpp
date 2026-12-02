#include "progress_bar.h"
#include "../../base/util.h"

void progress_bar_render(M5GFX *display, DeviceRect frame, ProgressBarOptions options) {
  int16_t inset = 1 + options.padding; // outline + padding
  int16_t inner_width = (int16_t)frame.width - 2 * inset;
  int16_t inner_height = (int16_t)frame.height - 2 * inset;
  if (!display || options.max <= 0 || inner_width <= 0 || inner_height <= 0) {
    return;
  }
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  display->drawRect(frame.x, frame.y, frame.width, frame.height, TFT_BLACK);
  if (options.value < 0) {
    return;
  }
  int32_t value = CLAMP(options.value, 0, options.max);
  int16_t x = frame.x + inset;
  int16_t y = frame.y + inset;

  if (options.steps == 0) {
    int16_t fill = (int16_t)(inner_width * value / options.max);
    if (fill > 0) {
      display->fillRect(x, y, fill, inner_height, TFT_BLACK);
    }
    return;
  }

  int16_t bar_width = (inner_width - (options.steps - 1) * options.gap) / options.steps;
  if (bar_width <= 0) {
    return;
  }
  int32_t filled = (value * options.steps + options.max - 1) / options.max; // rounded up
  for (int32_t i = 0; i < filled; i++) {
    display->fillRect(x + i * (bar_width + options.gap), y, bar_width, inner_height, TFT_BLACK);
  }
}
