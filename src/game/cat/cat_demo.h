#pragma once

#include "cat.h"
#include "../../base/device.h"

typedef struct CatDemo *CatDemoRef; // opaque: struct is only defined in cat_demo.cpp

typedef struct {
  DeviceRef device; // reads its dial; must not be NULL and must outlive the demo
  CatRef cat;       // draws the frames, where and how big it was set up; must not be NULL and must outlive the demo
} CatDemoOptions;

// Plays every animation of the cat on the device's display, one after another. Every animation plays twice, then the
// next one starts (after the last comes the first). The dial steps through them by hand: rolled up = previous, rolled
// down = next, pressed = pause/resume the automatic advance (the current animation keeps looping while paused).
// cat_demo_init draws nothing; the first cat_demo_update draws. Plays them with a cat_animation of its own
// (cat_animation.h), a new frame every 400 ms (the panel's fast refresh needs ~320 ms); don't play anything else on the
// same cat. Uses the display's current EPD mode: set a fast one first (device_full_refresh leaves it fast). Remembers
// the current animation in RTC memory, so after a deep sleep it carries on from there; a cold boot starts with the
// first. Create only one (that memory is shared). Returns NULL if device or cat is NULL or allocation fails.
CatDemoRef cat_demo_init(CatDemoOptions options);

// Call on every loop while awake (e.g. the runloop's update handler), after the buttons were read: handles the dial
// and draws when the frame changes. No-op for NULL.
void cat_demo_update(CatDemoRef cat_demo);

void cat_demo_deinit(CatDemoRef cat_demo);
