#pragma once

#include "../../../base/device.h"
#include "../../../base/runloop.h"

typedef struct CatLayer *CatLayerRef; // opaque: struct is only defined in cat_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
  DeviceRect frame; // where it draws, px; must fit the cat (128 x 128)
} CatLayerOptions;

// The pet, in options.frame (the cat places it: the display below the stats). Owns the cat (cat_spritesheet.h), drawn
// at 2x (128 x 128 px) centred in the frame, and plays CAT_ANIMATION_IDLE with it, looping (cat_animation.h). The cat
// covers only its own square: what's left of the frame around it isn't drawn. cat_layer_init draws nothing;
// cat_layer_draw draws. Returns NULL if device is NULL, the cat doesn't fit in frame or allocation fails.
CatLayerRef cat_layer_init(CatLayerOptions options);

// The area it draws in (options.frame), px. All 0 for NULL.
DeviceRect cat_layer_get_frame(CatLayerRef cat_layer);

// Call on every loop while awake and not covered by the menu: draws the cat when the frame changes (the animation only
// moves on while this is called). No-op for NULL.
void cat_layer_draw(CatLayerRef cat_layer);

// The layer has to be drawn again (something drew over it): the next cat_layer_draw draws the cat. No-op for NULL.
void cat_layer_mark_dirty(CatLayerRef cat_layer);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up. Nothing to do yet. No-op for NULL.
void cat_layer_did_woke_up(CatLayerRef cat_layer, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep. Nothing to do yet.
// No-op for NULL.
void cat_layer_will_go_to_sleep(CatLayerRef cat_layer, RunloopSleep reason);

void cat_layer_deinit(CatLayerRef cat_layer);
