#include "cat.h"
#include "util.h"
#include <M5Unified.h>

struct Cat {
  CatOptions options;
  uint8_t frame;
  uint32_t frame_started_ms;
};

static void prv_draw(CatRef cat) {
  M5.Display.drawBitmap(cat->options.x, cat->options.y, cat_happy_frames[cat->frame], CAT_FRAME_WIDTH,
                        CAT_FRAME_HEIGHT, TFT_BLACK, TFT_WHITE);
}

CatRef cat_init(CatOptions options) {
  if (options.frame_ms == 0) {
    LOG_ERROR("Cat frame_ms must be > 0");
    return NULL;
  }

  CatRef cat = (CatRef)malloc(sizeof(struct Cat));
  GUARD_NOT_NULL(cat, "Failed to allocate Cat");
  memset(cat, 0, sizeof(struct Cat));
  cat->options = options;
  cat->frame_started_ms = millis();

  prv_draw(cat);
  return cat;
}

void cat_update(CatRef cat) {
  if (!cat) {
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

void cat_deinit(CatRef cat) {
  if (!cat) {
    return;
  }
  free(cat);
}
