#pragma once

#include "../../../base/device.h"
#include "cat_spritesheet.h"

typedef struct CatDemo *CatDemoRef; // opaque: struct is only defined in cat_demo.cpp

typedef struct {
  DeviceRef device; // reads its dial; must not be NULL and must outlive the demo
  CatSpritesheetRef
      spritesheet; // draws the frames, as big as it was set up; must not be NULL and must outlive the demo
  int16_t x;       // top-left corner of the frames on the display, px
  int16_t y;
} CatDemoOptions;

// Plays every animation of the cat on the device's display at options.x, y, one after another. Every animation plays
// twice, then the next one starts (after the last comes the first). The dial steps through them by hand: rolled up =
// previous, rolled down = next, pressed = pause/resume the automatic advance (the current animation keeps looping while
// paused). cat_demo_init draws nothing; the first cat_demo_update draws. Plays them with a cat_animation of its own
// (cat_animation.h); don't play anything else on the
// same spritesheet. Uses the display's current EPD mode: set a fast one first (device_full_refresh leaves it fast).
// Remembers the current animation in RTC memory, so after a deep sleep it carries on from there; a cold boot starts
// with the first. Create only one (that memory is shared). Returns NULL if device or spritesheet is NULL or allocation
// fails.
CatDemoRef cat_demo_init(CatDemoOptions options);

// Call on every loop while awake (e.g. the runloop's update handler), after the buttons were read: handles the dial
// and draws when the frame changes. No-op for NULL.
void cat_demo_update(CatDemoRef cat_demo);

// The cat has to be drawn again (something drew over it): the next cat_demo_update draws the current frame. No-op for
// NULL.
void cat_demo_mark_dirty(CatDemoRef cat_demo);

void cat_demo_deinit(CatDemoRef cat_demo);
