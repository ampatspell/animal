#include "cat_layer.h"
#include "../../base/util.h"
#include "cat.h"
#include "cat_animation.h"

#define CAT_LAYER_SCALE 2 // the cat is drawn at 2x: 128 x 128 px

struct CatLayer {
  DeviceRef device;
  DeviceRect frame;
  CatRef cat;                    // the pet; owned by the layer
  CatAnimationRef cat_animation; // plays the cat; owned by the layer
};

CatLayerRef cat_layer_init(CatLayerOptions options) {
  GUARD_OPTIONS(options.device, "CatLayer needs a device");
  ALLOC_REF(CatLayerRef, cat_layer);
  cat_layer->device = options.device;

  cat_layer->cat = cat_init(CatOptions{.device = options.device, .scale = CAT_LAYER_SCALE});
  GUARD_INIT(cat_layer->cat, cat_layer_deinit, cat_layer);

  DeviceSize display = device_get_display_size(options.device);
  DeviceSize cat = cat_get_size(cat_layer->cat);
  cat_layer->frame = DeviceRect{
      .x = 0,
      .y = (int16_t)((display.height - cat.height) / 2),
      .width = display.width,
      .height = cat.height,
  };

  cat_layer->cat_animation = cat_animation_init(CatAnimationOptions{
      .cat = cat_layer->cat,
      .x = (int16_t)((display.width - cat.width) / 2),
      .y = cat_layer->frame.y,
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

void cat_layer_deinit(CatLayerRef cat_layer) {
  if (!cat_layer) {
    return;
  }
  cat_animation_deinit(cat_layer->cat_animation);
  cat_deinit(cat_layer->cat);
  free(cat_layer);
}
