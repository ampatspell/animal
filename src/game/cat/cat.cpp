#include "cat.h"
#include "../../base/util.h"
#include "base/cat_layer.h"
#include "cat_state.h"

struct Cat {
  CatStateRef cat_state; // owned by the cat
  CatLayerRef cat_layer; // owned by the cat
};

#define CAT_POOPING_TIMES 5 // loops of the pooping animation when the cat poops
#define CAT_WAKE_UP_TIMES 1 // loops of the jumping animation when she wakes up

// From the state: the potty got full and the cat pooped.
static void prv_state_did_poop(CatStateRef cat_state, void *context) {
  CatRef cat = (CatRef)context;
  cat_layer_play(cat->cat_layer, CAT_ANIMATION_POOPING, CAT_POOPING_TIMES);
}

// From the state: she woke up (by herself or woken early).
static void prv_state_did_woke_up(CatStateRef cat_state, void *context) {
  CatRef cat = (CatRef)context;
  cat_layer_play(cat->cat_layer, CAT_ANIMATION_JUMPING, CAT_WAKE_UP_TIMES);
}

// From the layer's animation queue, whenever nothing is queued: loop the animation that shows her mood.
static CatAnimation prv_choose_looping(void *context) {
  CatRef cat = (CatRef)context;
  return cat_state_get_mood(cat->cat_state);
}

CatRef cat_init(CatOptions options) {
  GUARD_OPTIONS(options.device, "Cat needs a device");
  DeviceSize display = device_get_display_size(options.device);
  GUARD_OPTIONS(options.stats_height < display.height, "Cat: stats_height %d leaves no room", options.stats_height);
  ALLOC_REF(CatRef, cat);

  cat->cat_state = cat_state_init(CatStateOptions{
      .clock = device_get_clock(options.device),
      .handlers =
          CatStateHandlers{
              .did_poop = prv_state_did_poop,
              .did_woke_up = prv_state_did_woke_up,
          },
      .context = cat,
  });
  GUARD_INIT(cat->cat_state, cat_deinit, cat);

  cat->cat_layer = cat_layer_init(CatLayerOptions{
      .device = options.device,
      .frame =
          DeviceRect{
              .x = 0,
              .y = (int16_t)options.stats_height,
              .width = display.width,
              .height = (uint16_t)(display.height - options.stats_height),
          },
      .choose_looping = prv_choose_looping,
      .context = cat,
  });
  GUARD_INIT(cat->cat_layer, cat_deinit, cat);

  return cat;
}

CatStateRef cat_get_state(CatRef cat) {
  if (!cat) {
    return NULL;
  }
  return cat->cat_state;
}

void cat_reset(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_reset(cat->cat_state);
}

bool cat_is_asleep(CatRef cat) {
  return cat && cat_state_is_asleep(cat->cat_state);
}

bool cat_wake_up(CatRef cat) {
  if (!cat) {
    return false;
  }
  return cat_state_wake_up(cat->cat_state);
}

void cat_update(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_update(cat->cat_state);
}

void cat_draw(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_layer_draw(cat->cat_layer);
}

void cat_mark_dirty(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_layer_mark_dirty(cat->cat_layer);
}

void cat_device_did_woke_up(CatRef cat, DeviceWake wake) {
  if (!cat) {
    return;
  }
  cat_state_device_did_woke_up(cat->cat_state, wake);
  cat_layer_did_woke_up(cat->cat_layer, wake);
}

void cat_device_will_go_to_sleep(CatRef cat, RunloopSleep reason) {
  if (!cat) {
    return;
  }
  cat_state_device_will_go_to_sleep(cat->cat_state, reason);
  cat_layer_will_go_to_sleep(cat->cat_layer, reason);
}

void cat_deinit(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_layer_deinit(cat->cat_layer);
  cat_state_deinit(cat->cat_state);
  free(cat);
}
