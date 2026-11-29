#pragma once

#include "cat_frames.h"
#include <stdint.h>

typedef struct Cat *CatRef; // opaque: struct is only defined in cat.cpp

typedef struct {
  int16_t x;         // left edge on the display, px
  int16_t y;         // top edge on the display, px
  uint32_t frame_ms; // time each frame stays on screen, ms; must be > 0
} CatOptions;

// Draws the cat's happy animation (CAT_FRAME_WIDTH x CAT_FRAME_HEIGHT, see cat_frames.h) onto M5.Display.
// cat_init draws the first frame immediately; cat_update shows the next frame once frame_ms has passed.
// Uses the display's current EPD mode; set a fast one first, or every frame does a full flashing refresh.
CatRef cat_init(CatOptions options);

// Call often (from app_loop). Redraws only when the frame changes. No-op for NULL.
void cat_update(CatRef cat);

void cat_deinit(CatRef cat);
