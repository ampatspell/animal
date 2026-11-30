#pragma once

#include "cat_frames.h"
#include "device.h"
#include <stdint.h>

typedef struct Cat *CatRef; // opaque: struct is only defined in cat.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the cat
} CatOptions;

// Plays one of the cat's animations on the device's display: 1-bit frames of CAT_FRAME_WIDTH x CAT_FRAME_HEIGHT
// display px (see cat_frames.h), drawn 1:1, centred horizontally in the area above the bottom line of text.
// Starts paused on the happy animation: cat_init draws nothing; cat_set_paused(cat, false) draws the first frame and
// from then on cat_update shows the next frame every 700 ms.
// Uses the display's current EPD mode; set a fast one first, or every frame does a full flashing refresh.
CatRef cat_init(CatOptions options);

// Call often (from app_loop). Redraws only when the frame changes. No-op for NULL.
void cat_update(CatRef cat);

// Switches animation and draws its first frame right away (while paused it only switches; the new animation shows
// on unpausing). No-op if unchanged, out of range or NULL.
void cat_set_animation(CatRef cat, CatAnimation animation);

// CAT_ANIMATION_COUNT for NULL.
CatAnimation cat_get_animation(CatRef cat);

// Paused: cat_update draws nothing. Unpausing restarts the current animation from its first frame (drawn right
// away). No-op if unchanged or NULL.
void cat_set_paused(CatRef cat, bool paused);

// Draws one frame of any animation at the cat's position, without changing the current animation or its timing
// (pause first, or the next cat_update draws over it). No-op if out of range or NULL.
void cat_draw_frame(CatRef cat, CatAnimation animation, uint8_t frame);

void cat_deinit(CatRef cat);
