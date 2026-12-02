#pragma once

#include "cat_spritesheet.h"
#include <stdint.h>

// The struct is CatAnimator because "CatAnimation" is already the animations' enum (cat_frames.h).
typedef struct CatAnimator *CatAnimationRef; // opaque: struct is only defined in cat_animation.cpp

// `animation` is the one that just played through.
typedef void (*CatAnimationHandler)(CatAnimation animation, void *context);

typedef struct {
  CatSpritesheetRef spritesheet; // draws the frames; must not be NULL and must outlive the animation
  int16_t x;                     // top-left corner of the frames on the display, px
  int16_t y;
  CatAnimation animation; // the animation to start with (CAT_ANIMATION_IDLE if left 0)
  // Called from cat_animation_update when the last frame has had its time, before the first frame comes round again.
  // It may switch the animation, stop or rewind; that update then draws the new frame (nothing after a stop) instead of
  // the first one again. Don't deinit from it. May be NULL.
  CatAnimationHandler did_finish_loop;
  void *context; // handed back to did_finish_loop
} CatAnimationOptions;

// Plays the cat's animations at options.x, y, one frame every 400 ms, looping. Only cat_animation_update draws (each
// frame with cat_spritesheet_render_frame, one partial refresh; call it inside your own startWrite/endWrite to draw
// more in the same refresh); the other functions change what it draws next. Starts stopped on the first frame of
// options.animation. Returns NULL if spritesheet is NULL, the animation is out of range or allocation fails.
// Owned by the animation queue (cat_animation_queue.h).
CatAnimationRef cat_animation_init(CatAnimationOptions options);

// Like cat_animation_init, but plays the cat centred on its device's display; options.x and y are ignored.
CatAnimationRef cat_animation_init_centered(CatAnimationOptions options);

// Call often while awake (e.g. from game_update). If started: draws the current frame if it isn't on screen yet (after
// start, set_animation or rewind), otherwise the next frame once the current one has had its 400 ms. Draws nothing
// while stopped. No-op for NULL.
void cat_animation_update(CatAnimationRef cat_animation);

// The animation being played (or that start will play). CAT_ANIMATION_COUNT for NULL.
CatAnimation cat_animation_get_animation(CatAnimationRef cat_animation);

// Switches to another animation, at its first frame (the next update draws it if started). No-op if unchanged, out of
// range or NULL.
void cat_animation_set_animation(CatAnimationRef cat_animation, CatAnimation animation);

// Plays from the current frame: the next update draws it and gives it a whole 400 ms before the next. No-op if
// already started, and for NULL.
void cat_animation_start(CatAnimationRef cat_animation);

// Stops on the current frame; start carries on from it. No-op for NULL.
void cat_animation_stop(CatAnimationRef cat_animation);

// Back to the first frame (the next update draws it if started). No-op for NULL.
void cat_animation_rewind(CatAnimationRef cat_animation);

// The current frame has to be drawn again (something drew over it): the next update draws it, if started, and gives it
// a whole 400 ms. No-op for NULL.
void cat_animation_mark_dirty(CatAnimationRef cat_animation);

// Started and not stopped since; false for NULL.
bool cat_animation_is_playing(CatAnimationRef cat_animation);

void cat_animation_deinit(CatAnimationRef cat_animation);
