#pragma once

#include "../../base/device.h"

// How a progress bar looks and how full it is.
typedef struct {
  int16_t value;   // how full, 0-max (clamped); < 0: unknown, just the outline
  int16_t max;     // value when full; must be > 0
  uint8_t steps;   // 0: one continuous fill (rounded down); > 0: that many separate bars, filled rounded up (anything
                   // above 0 fills at least one)
  uint8_t gap;     // px between the bars (steps > 0 only)
  uint8_t padding; // px of white between the outline and the fill
} ProgressBarOptions;

// Draws a progress bar filling frame (a 1 px black outline, white inside, the fill black) on display, inside the
// caller's startWrite/endWrite. With steps, the bars share the width inside the padding evenly; what's left over stays
// white at the right. No-op if display is NULL, max <= 0 or frame is too small for the outline and padding.
void progress_bar_render(M5GFX *display, DeviceRect frame, ProgressBarOptions options);
