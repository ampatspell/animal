#include "cat.h"
#include "util.h"
#include <Arduino.h>

#define TEXT_LINE_TOP 172 // the cat sits centred above this row, leaving a line of text free at the bottom
#define FRAME_MS 700      // time each frame stays on screen
#define INITIAL_ANIMATION CAT_ANIMATION_HAPPY

struct Cat {
  CatOptions options;
  int16_t x; // frame's top-left on the display, px
  int16_t y;
  CatAnimation animation;
  uint8_t frame;
  uint32_t frame_started_ms;
  bool paused;
};

static void prv_draw_frame(CatRef cat, CatAnimation animation, uint8_t frame) {
  device_get_display(cat->options.device)
      ->drawBitmap(cat->x, cat->y, cat_frames[animation][frame], CAT_FRAME_WIDTH, CAT_FRAME_HEIGHT, TFT_BLACK,
                   TFT_WHITE);
}

static void prv_draw(CatRef cat) {
  prv_draw_frame(cat, cat->animation, cat->frame);
}

// Back to the first frame of the current animation; drawn right away unless paused.
static void prv_restart(CatRef cat) {
  cat->frame = 0;
  cat->frame_started_ms = millis();
  if (!cat->paused) {
    prv_draw(cat);
  }
}

CatRef cat_init(CatOptions options) {
  if (!options.device) {
    LOG_ERROR("Cat device must not be NULL");
    return NULL;
  }

  CatRef cat = (CatRef)malloc(sizeof(struct Cat));
  GUARD_NOT_NULL(cat, "Failed to allocate Cat");
  memset(cat, 0, sizeof(struct Cat));
  cat->options = options;
  cat->x = (int16_t)((device_get_display(options.device)->width() - CAT_FRAME_WIDTH) / 2);
  cat->y = (int16_t)((TEXT_LINE_TOP - CAT_FRAME_HEIGHT) / 2);
  cat->animation = INITIAL_ANIMATION;
  cat->paused = true; // nothing drawn until cat_set_paused(cat, false)

  prv_restart(cat);
  return cat;
}

void cat_update(CatRef cat) {
  if (!cat || cat->paused) {
    return;
  }
  uint32_t now = millis();
  if (now - cat->frame_started_ms < FRAME_MS) {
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
