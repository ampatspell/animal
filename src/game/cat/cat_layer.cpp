#include "cat_layer.h"
#include "../../base/util.h"
#include "cat_animation.h"
#include "cat_spritesheet.h"

#define CAT_LAYER_SCALE 2 // the cat is drawn at 2x: 128 x 128 px

struct CatLayer {
  DeviceRef device;
  DeviceRect frame;
  CatSpritesheetRef spritesheet; // draws the cat at 2x; owned by the layer
  CatAnimationRef cat_animation; // plays it; owned by the layer
};

CatLayerRef cat_layer_init(CatLayerOptions options) {
  GUARD_OPTIONS(options.device, "CatLayer needs a device");
  ALLOC_REF(CatLayerRef, cat_layer);
  cat_layer->device = options.device;

  cat_layer->spritesheet = cat_spritesheet_init(CatSpritesheetOptions{
      .device = options.device,
      .scale = CAT_LAYER_SCALE,
  });
  GUARD_INIT(cat_layer->spritesheet, cat_layer_deinit, cat_layer);

  DeviceRect frame = options.frame;
  DeviceSize cat = cat_spritesheet_get_size(cat_layer->spritesheet);
  if (cat.width > frame.width || cat.height > frame.height) {
    LOG_ERROR("CatLayer: a %d x %d px cat doesn't fit in %d x %d px", cat.width, cat.height, frame.width, frame.height);
    cat_layer_deinit(cat_layer);
    return NULL;
  }
  cat_layer->frame = frame;

  cat_layer->cat_animation = cat_animation_init(CatAnimationOptions{
      .spritesheet = cat_layer->spritesheet,
      .x = (int16_t)(frame.x + (frame.width - cat.width) / 2),
      .y = (int16_t)(frame.y + (frame.height - cat.height) / 2),
      .animation = CAT_ANIMATION_IDLE,
  });
  GUARD_INIT(cat_layer->cat_animation, cat_layer_deinit, cat_layer);
  cat_animation_start(cat_layer->cat_animation); // the first cat_layer_update draws

  return cat_layer;
}

DeviceRect cat_layer_get_frame(CatLayerRef cat_layer) {
  if (!cat_layer) {
    return DeviceRect{};
  }
  return cat_layer->frame;
}

void cat_layer_update(CatLayerRef cat_layer) {
  if (!cat_layer) {
    return;
  }
  cat_animation_update(cat_layer->cat_animation);
}

void cat_layer_mark_dirty(CatLayerRef cat_layer) {
  if (!cat_layer) {
    return;
  }
  cat_animation_mark_dirty(cat_layer->cat_animation);
}

void cat_layer_did_woke_up(CatLayerRef cat_layer, DeviceWake wake) {
  if (!cat_layer) {
    return;
  }
}

void cat_layer_will_go_to_sleep(CatLayerRef cat_layer, RunloopSleep reason) {
  if (!cat_layer) {
    return;
  }
}

void cat_layer_deinit(CatLayerRef cat_layer) {
  if (!cat_layer) {
    return;
  }
  cat_animation_deinit(cat_layer->cat_animation);
  cat_spritesheet_deinit(cat_layer->spritesheet);
  free(cat_layer);
}
