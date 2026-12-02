#pragma once

#include "../../../base/device.h"
#include "cat_frames.h"
#include <stdint.h>

typedef struct CatSpritesheet *CatSpritesheetRef; // opaque: struct is only defined in cat_spritesheet.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the cat
  uint8_t scale;    // 1-3: each frame pixel is drawn as scale x scale display px (3 = 192 px square); others fail
} CatSpritesheetOptions;

// Draws the cat (cat_frames.h) on the device's display: one frame at a time, CAT_FRAME_WIDTH x CAT_FRAME_HEIGHT
// pixels scaled up by options.scale, black on white (the whole square is drawn, so it covers whatever was there).
// cat_spritesheet_init draws nothing. Returns NULL if device is NULL, scale is out of range or allocation fails.
// Owned by the cat layer (cat_layer.h).
CatSpritesheetRef cat_spritesheet_init(CatSpritesheetOptions options);

// The device given to cat_spritesheet_init. NULL for NULL.
DeviceRef cat_spritesheet_get_device(CatSpritesheetRef spritesheet);

// The size of a drawn frame, px: CAT_FRAME_WIDTH x CAT_FRAME_HEIGHT times the scale. 0 x 0 for NULL.
DeviceSize cat_spritesheet_get_size(CatSpritesheetRef spritesheet);

// Draws frame `frame` (0 to CAT_FRAME_COUNT - 1) of `animation` with its top-left corner at x, y on the display (px),
// in one partial refresh of the e-ink; inside the caller's own startWrite/endWrite it joins that refresh instead (to
// draw more with it). Uses the display's current EPD mode. No-op if animation or frame is out of range, and for NULL.
void cat_spritesheet_render_frame(CatSpritesheetRef spritesheet, CatAnimation animation, uint8_t frame, int16_t x,
                                  int16_t y);

void cat_spritesheet_deinit(CatSpritesheetRef spritesheet);
