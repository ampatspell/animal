#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"

typedef struct Intro *IntroRef; // opaque: struct is only defined in intro.cpp

// The intro was finished (the dial pressed) and hid; its frame is cleared on the next intro_draw, so what was under it
// has to be drawn again. context is IntroOptions.context.
typedef void (*IntroDidFinishHandler)(void *context);

typedef struct {
  DeviceRef device;                 // draws on its display and reads its dial; must not be NULL and must outlive it
  IntroDidFinishHandler did_finish; // may be NULL
  void *context;                    // handed to did_finish
} IntroOptions;

// The first-run welcome. Owns the intro layer (intro_layer.h), placed over the whole display. Shows only until it's
// been seen once: whether it has is kept in flash (NVS namespace "intro"), so it's visible at init the very first time
// (and after intro_reset), and never again after the dial press that finishes it. While it's visible the game draws
// nothing else and doesn't open the menu. intro_init draws nothing; intro_draw draws. Returns NULL if device is NULL
// or allocation fails.
// Owned by the game (game.h).
IntroRef intro_init(IntroOptions options);

// Showing (not seen yet); false for NULL.
bool intro_is_visible(IntroRef intro);

// Forgets that it was seen (e.g. "reset all"): it shows again from the next intro_draw. No-op for NULL.
void intro_reset(IntroRef intro);

// Call on every loop while awake, after the buttons were read, instead of the menu's while it's visible: a dial press
// finishes it (remembers it was seen, hides it, calls did_finish). Draws nothing. No-op for NULL.
void intro_update(IntroRef intro);

// Call on every loop while awake, before the other layers draw: draws the intro if it was just shown, clears its frame
// if it was just hidden. No-op for NULL.
void intro_draw(IntroRef intro);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up to its layer. No-op for NULL.
void intro_device_did_woke_up(IntroRef intro, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep to its layer. No-op for
// NULL.
void intro_device_will_go_to_sleep(IntroRef intro, RunloopSleep reason);

void intro_deinit(IntroRef intro);
