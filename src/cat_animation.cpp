#include "cat_animation.h"
#include "util.h"
#include <Arduino.h>

#define DEFAULT_FRAME_MS 400

struct CatAnimator {
  CatRef cat;
  CatAnimation animation;
  uint8_t frame; // 0 to CAT_FRAME_COUNT - 1
  bool playing;
  bool needs_render; // the current frame isn't on screen yet: the next update draws it
  uint16_t frame_ms;
  uint32_t frame_started_ms; // millis() when the frame on screen was drawn
  CatAnimationHandler did_finish_loop;
  void *context;
};

CatAnimationRef cat_animation_init(CatAnimationOptions options) {
  if (!options.cat) {
    LOG_ERROR("CatAnimation needs a cat");
    return NULL;
  }
  if ((unsigned)options.animation >= CAT_ANIMATION_COUNT) {
    LOG_ERROR("CatAnimation %d out of range", (int)options.animation);
    return NULL;
  }

  CatAnimationRef cat_animation = (CatAnimationRef)malloc(sizeof(struct CatAnimator));
  GUARD_NOT_NULL(cat_animation, "Failed to allocate CatAnimation");
  memset(cat_animation, 0, sizeof(struct CatAnimator));
  cat_animation->cat = options.cat;
  cat_animation->animation = options.animation;
  cat_animation->needs_render = true;
  cat_animation->frame_ms = options.frame_ms ? options.frame_ms : DEFAULT_FRAME_MS;
  cat_animation->did_finish_loop = options.did_finish_loop;
  cat_animation->context = options.context;

  return cat_animation;
}

void cat_animation_update(CatAnimationRef cat_animation) {
  if (!cat_animation || !cat_animation->playing) {
    return;
  }
  if (!cat_animation->needs_render) {
    if (millis() - cat_animation->frame_started_ms < cat_animation->frame_ms) {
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
  cat_render_frame(cat_animation->cat, cat_animation->animation, cat_animation->frame);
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

bool cat_animation_is_playing(CatAnimationRef cat_animation) {
  return cat_animation && cat_animation->playing;
}

void cat_animation_deinit(CatAnimationRef cat_animation) {
  if (!cat_animation) {
    return;
  }
  free(cat_animation);
}
