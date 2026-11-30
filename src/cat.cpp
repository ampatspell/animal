#include "cat.h"
#include "util.h"
#include <M5Unified.h>

struct Cat {
  CatOptions options;
  CatAnimation animation;
  uint8_t frame;
  uint32_t frame_started_ms;
  bool paused;
};

static void prv_draw_frame(CatRef cat, CatAnimation animation, uint8_t frame) {
  M5.Display.drawBitmap(cat->options.x, cat->options.y, cat_frames[animation][frame], CAT_FRAME_WIDTH,
                        CAT_FRAME_HEIGHT, TFT_BLACK, TFT_WHITE);
}

static void prv_draw(CatRef cat) {
  prv_draw_frame(cat, cat->animation, cat->frame);
}

static void prv_restart(CatRef cat) {
  cat->frame = 0;
  cat->frame_started_ms = millis();
  prv_draw(cat);
}

CatRef cat_init(CatOptions options) {
  if (options.frame_ms == 0) {
    LOG_ERROR("Cat frame_ms must be > 0");
    return NULL;
  }
  if (options.animation >= CAT_ANIMATION_COUNT) {
    LOG_ERROR("Cat animation %d out of range", (int)options.animation);
    return NULL;
  }

  CatRef cat = (CatRef)malloc(sizeof(struct Cat));
  GUARD_NOT_NULL(cat, "Failed to allocate Cat");
  memset(cat, 0, sizeof(struct Cat));
  cat->options = options;
  cat->animation = options.animation;

  prv_restart(cat);
  return cat;
}

void cat_update(CatRef cat) {
  if (!cat || cat->paused) {
    return;
  }
  uint32_t now = millis();
  if (now - cat->frame_started_ms < cat->options.frame_ms) {
    return;
  }
  cat->frame_started_ms = now;
  cat->frame = (cat->frame + 1) % CAT_FRAME_COUNT;
  prv_draw(cat);
}

void cat_set_animation(CatRef cat, CatAnimation animation) {
  if (!cat || animation >= CAT_ANIMATION_COUNT || animation == cat->animation) {
    return;
  }
  cat->animation = animation;
  prv_restart(cat);
}

void cat_set_paused(CatRef cat, bool paused) {
  if (!cat || cat->paused == paused) {
    return;
  }
  cat->paused = paused;
  if (!paused) {
    prv_restart(cat);
  }
}

void cat_draw_frame(CatRef cat, CatAnimation animation, uint8_t frame) {
  if (!cat || animation >= CAT_ANIMATION_COUNT || frame >= CAT_FRAME_COUNT) {
    return;
  }
  prv_draw_frame(cat, animation, frame);
}

CatAnimation cat_get_animation(CatRef cat) {
  if (!cat) {
    return CAT_ANIMATION_COUNT;
  }
  return cat->animation;
}

void cat_deinit(CatRef cat) {
  if (!cat) {
    return;
  }
  free(cat);
}
