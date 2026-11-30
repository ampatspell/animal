#include "cat.h"
#include "util.h"

#define CAT_MAX_SCALE 3

struct Cat {
  DeviceRef device;
  int16_t x; // top-left on the display, px
  int16_t y;
  uint8_t scale;
  uint16_t size;   // drawn width and height, px
  uint16_t stride; // bytes per row of pixels
  uint8_t *pixels; // the frame scaled up, for drawBitmap: rows MSB-first, 1 = black; stride * size bytes
};

// Scales frame up into cat->pixels: every frame pixel becomes scale x scale.
static void prv_scale(CatRef cat, const uint8_t *frame) {
  memset(cat->pixels, 0, (size_t)cat->stride * cat->size);
  for (int y = 0; y < CAT_FRAME_HEIGHT; y++) {
    const uint8_t *in = frame + y * CAT_FRAME_STRIDE;
    uint8_t *out = cat->pixels + (size_t)y * cat->scale * cat->stride;
    for (int x = 0; x < CAT_FRAME_WIDTH; x++) {
      if (!(in[x / 8] & (0x80 >> (x % 8)))) {
        continue;
      }
      for (int k = 0; k < cat->scale; k++) {
        int px = x * cat->scale + k;
        out[px / 8] |= 0x80 >> (px % 8);
      }
    }
    for (int k = 1; k < cat->scale; k++) {
      memcpy(out + k * cat->stride, out, cat->stride);
    }
  }
}

CatRef cat_init(CatOptions options) {
  if (!options.device) {
    LOG_ERROR("Cat needs a device");
    return NULL;
  }
  if (options.scale < 1 || options.scale > CAT_MAX_SCALE) {
    LOG_ERROR("Cat scale must be 1-%d, not %d", CAT_MAX_SCALE, options.scale);
    return NULL;
  }

  CatRef cat = (CatRef)malloc(sizeof(struct Cat));
  GUARD_NOT_NULL(cat, "Failed to allocate Cat");
  memset(cat, 0, sizeof(struct Cat));
  cat->device = options.device;
  cat->x = options.x;
  cat->y = options.y;
  cat->scale = options.scale;
  cat->size = CAT_FRAME_WIDTH * options.scale;
  cat->stride = (cat->size + 7) / 8;
  cat->pixels = (uint8_t *)malloc((size_t)cat->stride * cat->size);
  if (!cat->pixels) {
    LOG_ERROR("Failed to allocate Cat pixels");
    free(cat);
    return NULL;
  }

  return cat;
}

CatBounds cat_get_bounds(CatRef cat) {
  if (!cat) {
    return CatBounds{};
  }
  return CatBounds{.x = cat->x, .y = cat->y, .width = cat->size, .height = cat->size};
}

void cat_render_frame(CatRef cat, CatAnimation animation, uint8_t frame) {
  if (!cat || (unsigned)animation >= CAT_ANIMATION_COUNT || frame >= CAT_FRAME_COUNT) {
    return;
  }
  prv_scale(cat, cat_frames[animation][frame]);
  M5GFX *display = device_get_display(cat->device);
  display->startWrite();
  display->drawBitmap(cat->x, cat->y, cat->pixels, cat->size, cat->size, TFT_BLACK, TFT_WHITE);
  display->endWrite(); // refreshes the panel, unless the caller has a startWrite open
}

void cat_deinit(CatRef cat) {
  if (!cat) {
    return;
  }
  free(cat->pixels);
  free(cat);
}
