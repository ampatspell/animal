#pragma once

#include "cat_animation.h"
#include <stdint.h>

typedef struct CatAnimationQueue *CatAnimationQueueRef; // opaque: struct is only defined in cat_animation_queue.cpp

// Most animations waiting to play at once (cat_animation_queue_play).
#define CAT_ANIMATION_QUEUE_MAX 4

// Picks the animation to loop next (e.g. from the cat's mood); context is CatAnimationQueueOptions.context.
typedef CatAnimation (*CatAnimationQueueLoopingHandler)(void *context);

typedef struct {
  CatSpritesheetRef spritesheet; // draws the frames; must not be NULL and must outlive the queue
  int16_t x;                     // top-left corner of the frames on the display, px
  int16_t y;
  CatAnimation animation; // the animation to loop when nothing is queued (CAT_ANIMATION_IDLE if left 0)
  // Asked at init and at the end of every loop with nothing queued which animation to loop next; its answer replaces
  // options.animation and whatever cat_animation_queue_loop set (out of range answers are ignored). May be NULL: then
  // the looping animation only changes with cat_animation_queue_loop.
  CatAnimationQueueLoopingHandler choose_looping;
  void *context; // handed to choose_looping
} CatAnimationQueueOptions;

// Plays the cat's animations without ever cutting one short. Creates and owns the animation player (cat_animation.h)
// and switches it at the end of each loop (its did_finish_loop, which the queue takes): an animation loops until
// something is queued, queued animations (cat_animation_queue_play) play in order, each a few times, then the looping
// one comes back: the one options.choose_looping picks, or the one set with cat_animation_queue_loop. Starts stopped on
// the first frame of choose_looping's pick (or options.animation). Returns NULL if spritesheet is NULL, the animation
// is out of range or allocation fails.
// Owned by the cat layer (cat_layer.h).
CatAnimationQueueRef cat_animation_queue_init(CatAnimationQueueOptions options);

// Plays animation `times` times once the one on screen (and anything queued before it) has finished, then goes back to
// the looping animation. Up to CAT_ANIMATION_QUEUE_MAX wait at once. Returns false (and queues nothing) when full, if
// animation is out of range or times is 0, and for NULL.
bool cat_animation_queue_play(CatAnimationQueueRef queue, CatAnimation animation, uint8_t times);

// Makes animation the one that loops when nothing is queued; it starts once the one on screen has finished its loop
// and the queue is empty. No-op if unchanged, out of range or NULL.
void cat_animation_queue_loop(CatAnimationQueueRef queue, CatAnimation animation);

// Plays from the current frame (cat_animation_start). No-op for NULL.
void cat_animation_queue_start(CatAnimationQueueRef queue);

// Stops on the current frame (cat_animation_stop); start carries on from it. No-op for NULL.
void cat_animation_queue_stop(CatAnimationQueueRef queue);

// Call often while awake: draws the next frame when it's due, and at the end of a loop moves on to the next animation
// (cat_animation_update). No-op for NULL.
void cat_animation_queue_update(CatAnimationQueueRef queue);

// The current frame has to be drawn again (cat_animation_mark_dirty). No-op for NULL.
void cat_animation_queue_mark_dirty(CatAnimationQueueRef queue);

// The animation on screen (cat_animation_get_animation). CAT_ANIMATION_COUNT for NULL.
CatAnimation cat_animation_queue_get_animation(CatAnimationQueueRef queue);

// Started and not stopped since (cat_animation_is_playing); false for NULL.
bool cat_animation_queue_is_playing(CatAnimationQueueRef queue);

void cat_animation_queue_deinit(CatAnimationQueueRef queue);
