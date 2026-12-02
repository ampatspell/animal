#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"
#include "../cat/cat.h"

typedef struct Sleep *SleepRef; // opaque: struct is only defined in sleep.cpp

typedef struct {
  DeviceRef device;      // draws on its display; must not be NULL and must outlive the sleep screen
  CatRef cat;            // whose mood it shows; not owned; must not be NULL and must outlive the sleep screen
  uint16_t stats_height; // px taken by the stats at the top of the display; the battery sits at the right end of that
                         // strip; must be > 0
} SleepOptions;

// The picture left on the e-ink while the board sleeps: the battery at the top right (battery.h, owned by the sleep
// screen) and the last frame of the cat's mood (cat_draw_mood). What it shows is kept in RTC memory through deep
// sleep, so a timer wake-up redraws it only when that changed. sleep_init draws nothing. Returns NULL if device
// or cat is NULL, stats_height is 0 or allocation fails.
// Owned by the game (game.h).
SleepRef sleep_init(SleepOptions options);

// The board is about to deep-sleep (see RunloopSleep): before an idle sleep it clears the screen with a full refresh
// and draws the sleep screen; before a periodic one (after a timer wake-up) it does so only if her mood, the battery
// bars or charging changed since it was drawn (or it never was since power-on). No-op for NULL.
void sleep_device_will_go_to_sleep(SleepRef sleep, RunloopSleep reason);

void sleep_deinit(SleepRef sleep);
