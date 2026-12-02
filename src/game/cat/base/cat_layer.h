#pragma once

#include "../../../base/device.h"
#include "../../../base/runloop.h"
#include "cat_animation_queue.h"

typedef struct CatLayer *CatLayerRef; // opaque: struct is only defined in cat_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
  DeviceRect frame; // where it draws, px; must fit the cat (128 x 128)
  // Picks the animation to loop whenever nothing is queued (cat_animation_queue.h); may be NULL (then idle loops).
  CatAnimationQueueLoopingHandler choose_looping;
  void *context; // handed to choose_looping
} CatLayerOptions;

// The pet, in options.frame (the cat places it: the display below the stats). Owns the cat (cat_spritesheet.h), drawn
// at 2x (128 x 128 px) centred in the frame, and loops options.choose_looping's pick with it (or CAT_ANIMATION_IDLE;
// cat_animation_queue.h), with other animations queued in between (cat_layer_play) or looped instead (cat_layer_loop),
// each starting only once the one on screen has finished its loop. The cat covers only its own square: what's left of
// the frame around it isn't drawn. cat_layer_init draws nothing; cat_layer_draw draws. Returns NULL if device is NULL,
// the cat doesn't fit in frame or allocation fails.
// Owned by the cat (cat.h).
CatLayerRef cat_layer_init(CatLayerOptions options);

// The area it draws in (options.frame), px. All 0 for NULL.
DeviceRect cat_layer_get_frame(CatLayerRef cat_layer);

// Call on every loop while awake and not covered by the menu: draws the cat when the frame changes (the animation only
// moves on while this is called). No-op for NULL.
void cat_layer_draw(CatLayerRef cat_layer);

// Plays animation `times` times after the one on screen finishes its loop, then goes back to the looping one
// (cat_animation_queue_play). Returns false if the queue is full, animation is out of range or times is 0, and for
// NULL.
bool cat_layer_play(CatLayerRef cat_layer, CatAnimation animation, uint8_t times);

// Loops animation from when the one on screen finishes its loop and nothing is queued (cat_animation_queue_loop). No-op
// if out of range or NULL.
void cat_layer_loop(CatLayerRef cat_layer, CatAnimation animation);

// Draws frame `frame` of animation in the cat's place right away (cat_spritesheet_render_frame: one partial refresh,
// or part of the caller's), outside the animation: what's playing isn't changed. No-op if out of range, and for NULL.
void cat_layer_draw_still(CatLayerRef cat_layer, CatAnimation animation, uint8_t frame);

// The layer has to be drawn again (something drew over it): the next cat_layer_draw draws the cat. No-op for NULL.
void cat_layer_mark_dirty(CatLayerRef cat_layer);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up. Nothing to do yet. No-op for NULL.
void cat_layer_did_woke_up(CatLayerRef cat_layer, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep. Nothing to do yet.
// No-op for NULL.
void cat_layer_will_go_to_sleep(CatLayerRef cat_layer, RunloopSleep reason);

void cat_layer_deinit(CatLayerRef cat_layer);
