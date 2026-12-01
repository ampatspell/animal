#include "cat_spritesheet.h"
#include "../../../base/util.h"

#define CAT_MAX_SCALE 3

struct CatSpritesheet {
  DeviceRef device;
  uint8_t scale;
  uint16_t size;   // drawn width and height, px
  uint16_t stride; // bytes per row of pixels
  uint8_t *pixels; // the frame scaled up, for drawBitmap: rows MSB-first, 1 = black; stride * size bytes
};

// Scales frame up into spritesheet->pixels: every frame pixel becomes scale x scale.
static void prv_scale(CatSpritesheetRef spritesheet, const uint8_t *frame) {
  memset(spritesheet->pixels, 0, (size_t)spritesheet->stride * spritesheet->size);
  for (int y = 0; y < CAT_FRAME_HEIGHT; y++) {
    const uint8_t *in = frame + y * CAT_FRAME_STRIDE;
    uint8_t *out = spritesheet->pixels + (size_t)y * spritesheet->scale * spritesheet->stride;
    for (int x = 0; x < CAT_FRAME_WIDTH; x++) {
      if (!(in[x / 8] & (0x80 >> (x % 8)))) {
        continue;
      }
      for (int k = 0; k < spritesheet->scale; k++) {
        int px = x * spritesheet->scale + k;
        out[px / 8] |= 0x80 >> (px % 8);
      }
    }
    for (int k = 1; k < spritesheet->scale; k++) {
      memcpy(out + k * spritesheet->stride, out, spritesheet->stride);
    }
  }
}

CatSpritesheetRef cat_spritesheet_init(CatSpritesheetOptions options) {
  GUARD_OPTIONS(options.device, "CatSpritesheet needs a device");
  GUARD_OPTIONS(options.scale >= 1 && options.scale <= CAT_MAX_SCALE, "CatSpritesheet scale must be 1-%d, not %d",
                CAT_MAX_SCALE, options.scale);
  ALLOC_REF(CatSpritesheetRef, spritesheet);
  spritesheet->device = options.device;
  spritesheet->scale = options.scale;
  spritesheet->size = CAT_FRAME_WIDTH * options.scale;
  spritesheet->stride = (spritesheet->size + 7) / 8;
  spritesheet->pixels = (uint8_t *)malloc((size_t)spritesheet->stride * spritesheet->size);
  if (!spritesheet->pixels) {
    LOG_ERROR("Failed to allocate CatSpritesheet pixels");
    cat_spritesheet_deinit(spritesheet);
    return NULL;
  }

  return spritesheet;
}

DeviceRef cat_spritesheet_get_device(CatSpritesheetRef spritesheet) {
  if (!spritesheet) {
    return NULL;
  }
  return spritesheet->device;
}

DeviceSize cat_spritesheet_get_size(CatSpritesheetRef spritesheet) {
  if (!spritesheet) {
    return DeviceSize{};
  }
  return DeviceSize{.width = spritesheet->size, .height = spritesheet->size};
}

void cat_spritesheet_render_frame(CatSpritesheetRef spritesheet, CatAnimation animation, uint8_t frame, int16_t x,
                                  int16_t y) {
  if (!spritesheet || (unsigned)animation >= CAT_ANIMATION_COUNT || frame >= CAT_FRAME_COUNT) {
    return;
  }
  prv_scale(spritesheet, cat_frames[animation][frame]);
  M5GFX *display = device_get_display(spritesheet->device);
  display->startWrite();
  display->drawBitmap(x, y, spritesheet->pixels, spritesheet->size, spritesheet->size, TFT_BLACK, TFT_WHITE);
  display->endWrite(); // refreshes the panel, unless the caller has a startWrite open
}

void cat_spritesheet_deinit(CatSpritesheetRef spritesheet) {
  if (!spritesheet) {
    return;
  }
  free(spritesheet->pixels);
  free(spritesheet);
}
