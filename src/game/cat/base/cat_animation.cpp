#include "cat_animation.h"
#include "../../../base/util.h"
#include <Arduino.h>

#define FRAME_MS 400 // how long each frame stays on screen; the e-ink can't refresh faster than ~320 ms

struct CatAnimator {
  CatSpritesheetRef spritesheet;
  int16_t x; // top-left on the display, px
  int16_t y;
  CatAnimation animation;
  uint8_t frame; // 0 to CAT_FRAME_COUNT - 1
  bool playing;
  bool needs_render;         // the current frame isn't on screen yet: the next update draws it
  uint32_t frame_started_ms; // millis() when the frame on screen was drawn
  CatAnimationHandler did_finish_loop;
  void *context;
};

CatAnimationRef cat_animation_init(CatAnimationOptions options) {
  GUARD_OPTIONS(options.spritesheet, "CatAnimation needs a spritesheet");
  GUARD_OPTIONS((unsigned)options.animation < CAT_ANIMATION_COUNT, "CatAnimation %d out of range",
                (int)options.animation);
  ALLOC_REF(CatAnimationRef, cat_animation);
  cat_animation->spritesheet = options.spritesheet;
  cat_animation->x = options.x;
  cat_animation->y = options.y;
  cat_animation->animation = options.animation;
  cat_animation->needs_render = true;
  cat_animation->did_finish_loop = options.did_finish_loop;
  cat_animation->context = options.context;

  return cat_animation;
}

CatAnimationRef cat_animation_init_centered(CatAnimationOptions options) {
  GUARD_OPTIONS(options.spritesheet, "CatAnimation needs a spritesheet");
  DeviceSize display = device_get_display_size(cat_spritesheet_get_device(options.spritesheet));
  DeviceSize cat = cat_spritesheet_get_size(options.spritesheet);
  options.x = (int16_t)((display.width - cat.width) / 2);
  options.y = (int16_t)((display.height - cat.height) / 2);
  return cat_animation_init(options);
}

void cat_animation_update(CatAnimationRef cat_animation) {
  if (!cat_animation || !cat_animation->playing) {
    return;
  }
  if (!cat_animation->needs_render) {
    if (millis() - cat_animation->frame_started_ms < FRAME_MS) {
      return;
    }
    if (cat_animation->frame == CAT_FRAME_COUNT - 1 && cat_animation->did_finish_loop) {
      cat_animation->did_finish_loop(cat_animation->animation, cat_animation->context);
      if (!cat_animation->playing) {
        return; // stopped on the last frame
      }
    }
    if (!cat_animation->needs_render) { // the handler didn't switch or rewind
      cat_animation->frame = (cat_animation->frame + 1) % CAT_FRAME_COUNT;
    }
  }
  cat_spritesheet_render_frame(cat_animation->spritesheet, cat_animation->animation, cat_animation->frame,
                               cat_animation->x, cat_animation->y);
  cat_animation->needs_render = false;
  cat_animation->frame_started_ms = millis();
}

CatAnimation cat_animation_get_animation(CatAnimationRef cat_animation) {
  if (!cat_animation) {
    return CAT_ANIMATION_COUNT;
  }
  return cat_animation->animation;
}

void cat_animation_set_animation(CatAnimationRef cat_animation, CatAnimation animation) {
  if (!cat_animation || (unsigned)animation >= CAT_ANIMATION_COUNT || animation == cat_animation->animation) {
    return;
  }
  cat_animation->animation = animation;
  cat_animation->frame = 0;
  cat_animation->needs_render = true;
}

void cat_animation_start(CatAnimationRef cat_animation) {
  if (!cat_animation || cat_animation->playing) {
    return;
  }
  cat_animation->playing = true;
  cat_animation->needs_render = true;
}

void cat_animation_stop(CatAnimationRef cat_animation) {
  if (!cat_animation) {
    return;
  }
  cat_animation->playing = false;
}

void cat_animation_rewind(CatAnimationRef cat_animation) {
  if (!cat_animation) {
    return;
  }
  cat_animation->frame = 0;
  cat_animation->needs_render = true;
}

void cat_animation_mark_dirty(CatAnimationRef cat_animation) {
  if (!cat_animation) {
    return;
  }
  cat_animation->needs_render = true;
}

bool cat_animation_is_playing(CatAnimationRef cat_animation) {
  return cat_animation && cat_animation->playing;
}

void cat_animation_deinit(CatAnimationRef cat_animation) {
  if (!cat_animation) {
    return;
  }
  free(cat_animation);
}
