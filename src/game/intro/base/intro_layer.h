#pragma once

#include "../../../base/device.h"
#include "../../../base/runloop.h"

typedef struct IntroLayer *IntroLayerRef; // opaque: struct is only defined in intro_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
  DeviceRect frame; // where it draws, px (the intro places it: the whole display); must not be empty
} IntroLayerOptions;

// The first-run welcome, over everything else while it's visible. Contents not decided yet: for now it draws a
// placeholder, a double border, the title "intro" and "press to start" below it. Starts hidden; its owner shows and
// hides it (intro_layer_set_visible). Only intro_layer_draw draws (one partial refresh, in the display's current EPD
// mode, or part of the caller's), only inside its frame. It doesn't keep what was under it: on hiding it clears its
// frame to white, and whoever drew there redraws. Returns NULL if device is NULL, frame is empty or allocation fails.
// Owned by the intro (intro.h).
IntroLayerRef intro_layer_init(IntroLayerOptions options);

// Shows it (the next intro_layer_draw draws it) or hides it (the next intro_layer_draw clears its frame). No-op if
// unchanged, and for NULL.
void intro_layer_set_visible(IntroLayerRef intro_layer, bool visible);

// Call on every loop while awake, before the layers under it draw: draws it if it was just shown, clears its frame if
// it was just hidden, otherwise draws nothing. No-op for NULL.
void intro_layer_draw(IntroLayerRef intro_layer);

// The board started or woke up (see DeviceWake); passed on from intro_device_did_woke_up. Nothing to do yet. No-op for
// NULL.
void intro_layer_did_woke_up(IntroLayerRef intro_layer, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from intro_device_will_go_to_sleep. Nothing to do yet.
// No-op for NULL.
void intro_layer_will_go_to_sleep(IntroLayerRef intro_layer, RunloopSleep reason);

void intro_layer_deinit(IntroLayerRef intro_layer);
