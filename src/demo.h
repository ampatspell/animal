#pragma once

#include "device.h"
#include "gb_cat_frames.h"

typedef struct Demo *DemoRef; // opaque: struct is only defined in demo.cpp

typedef struct {
  DeviceRef device; // draws on its display and reads its dial; must not be NULL and must outlive the demo
} DemoOptions;

// Plays every animation of the Game Boy-style cat (gb_cat_frames.h) on the device's display, one after another:
// each frame drawn at 2x (128 x 128 px), centred near the top, with the animation's name and number below. Every
// animation plays twice, then the next one starts (after the last comes the first). The dial steps through them by
// hand: rolled up = previous, rolled down = next, pressed = pause/resume the automatic advance (the current animation
// keeps looping while paused).
// demo_init draws nothing; the first demo_update draws. A new frame every 400 ms (the panel's fast refresh needs
// ~320 ms). Uses the display's current EPD mode: set a fast one first (device_full_refresh leaves it fast).
// Remembers the current animation in RTC memory, so after a deep sleep it carries on from there; a cold boot starts
// with the first. Create only one (that memory is shared). Returns NULL if device is NULL or allocation fails.
DemoRef demo_init(DemoOptions options);

// Call on every loop while awake (e.g. the runloop's update handler), after the buttons were read: handles the dial
// and draws when the frame changes. No-op for NULL.
void demo_update(DemoRef demo);

void demo_deinit(DemoRef demo);
