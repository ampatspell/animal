#include "cat_demo.h"
#include "cat_animation.h"
#include "../../base/util.h"
#include <Arduino.h>

#define DEMO_FRAME_MS 400 // per frame; the CoreInk panel refreshes at most every ~320 ms
#define DEMO_LOOPS 2      // times each animation plays before the next one starts

// The animation on screen, kept in RTC memory through deep sleep (back to 0 on a cold boot).
RTC_DATA_ATTR static uint8_t s_animation;

struct CatDemo {
  DeviceRef device;
  CatAnimationRef cat_animation; // plays the frames; owned by the demo
  uint8_t loops;                 // times the current animation has played through
  bool paused;                   // automatic advance off
  bool started;                  // shown at least once
};

// Plays animation from its first frame (drawn by the next cat_animation_update).
static void prv_show(CatDemoRef cat_demo, uint8_t animation) {
  cat_demo->loops = 0;
  s_animation = animation;
  cat_animation_set_animation(cat_demo->cat_animation, (CatAnimation)animation);
  cat_animation_start(cat_demo->cat_animation);
}

static uint8_t prv_next(uint8_t animation) {
  return (uint8_t)((animation + 1) % CAT_ANIMATION_COUNT);
}

static uint8_t prv_previous(uint8_t animation) {
  return (uint8_t)((animation + CAT_ANIMATION_COUNT - 1) % CAT_ANIMATION_COUNT);
}

// From cat_animation_update: the animation has played through once more.
static void prv_did_finish_loop(CatAnimation animation, void *context) {
  CatDemoRef cat_demo = (CatDemoRef)context;
  if (!cat_demo->paused && ++cat_demo->loops >= DEMO_LOOPS) {
    prv_show(cat_demo, prv_next(animation));
  }
}

CatDemoRef cat_demo_init(CatDemoOptions options) {
  GUARD_OPTIONS(options.device && options.cat, "CatDemo needs a device and a cat");
  ALLOC_REF(CatDemoRef, cat_demo);
  cat_demo->device = options.device;
  cat_demo->cat_animation = cat_animation_init(CatAnimationOptions{
      .cat = options.cat,
      .frame_ms = DEMO_FRAME_MS,
      .did_finish_loop = prv_did_finish_loop,
      .context = cat_demo,
  });
  if (!cat_demo->cat_animation) {
    free(cat_demo);
    return NULL;
  }

  return cat_demo;
}

void cat_demo_update(CatDemoRef cat_demo) {
  if (!cat_demo) {
    return;
  }
  const DeviceButtons *buttons = device_get_buttons(cat_demo->device);
  uint8_t animation = cat_animation_get_animation(cat_demo->cat_animation);
  if (!cat_demo->started) {
    cat_demo->started = true;
    prv_show(cat_demo, s_animation < CAT_ANIMATION_COUNT ? s_animation : 0);
  } else if (buttons->up->wasPressed()) {
    prv_show(cat_demo, prv_previous(animation));
  } else if (buttons->down->wasPressed()) {
    prv_show(cat_demo, prv_next(animation));
  } else if (buttons->press->wasPressed()) {
    cat_demo->paused = !cat_demo->paused;
    cat_demo->loops = 0;
  }
  cat_animation_update(cat_demo->cat_animation); // draws the frame when due; calls prv_did_finish_loop after each loop
}

void cat_demo_deinit(CatDemoRef cat_demo) {
  if (!cat_demo) {
    return;
  }
  cat_animation_deinit(cat_demo->cat_animation);
  free(cat_demo);
}
