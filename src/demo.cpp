#include "demo.h"
#include "cat_animation.h"
#include "util.h"
#include <Arduino.h>

#define DEMO_FRAME_MS 400 // per frame; the CoreInk panel refreshes at most every ~320 ms
#define DEMO_LOOPS 2      // times each animation plays before the next one starts

// The animation on screen, kept in RTC memory through deep sleep (back to 0 on a cold boot).
RTC_DATA_ATTR static uint8_t s_animation;

struct Demo {
  DeviceRef device;
  CatAnimationRef cat_animation; // plays the frames; owned by the demo
  uint8_t loops;                 // times the current animation has played through
  bool paused;                   // automatic advance off
  bool started;                  // shown at least once
};

// Plays animation from its first frame (drawn by the next cat_animation_update).
static void prv_show(DemoRef demo, uint8_t animation) {
  demo->loops = 0;
  s_animation = animation;
  cat_animation_set_animation(demo->cat_animation, (CatAnimation)animation);
  cat_animation_start(demo->cat_animation);
}

static uint8_t prv_next(uint8_t animation) {
  return (uint8_t)((animation + 1) % CAT_ANIMATION_COUNT);
}

static uint8_t prv_previous(uint8_t animation) {
  return (uint8_t)((animation + CAT_ANIMATION_COUNT - 1) % CAT_ANIMATION_COUNT);
}

// From cat_animation_update: the animation has played through once more.
static void prv_did_finish_loop(CatAnimation animation, void *context) {
  DemoRef demo = (DemoRef)context;
  if (!demo->paused && ++demo->loops >= DEMO_LOOPS) {
    prv_show(demo, prv_next(animation));
  }
}

DemoRef demo_init(DemoOptions options) {
  if (!options.device || !options.cat) {
    LOG_ERROR("Demo needs a device and a cat");
    return NULL;
  }

  DemoRef demo = (DemoRef)malloc(sizeof(struct Demo));
  GUARD_NOT_NULL(demo, "Failed to allocate Demo");
  memset(demo, 0, sizeof(struct Demo));
  demo->device = options.device;
  demo->cat_animation = cat_animation_init(CatAnimationOptions{
      .cat = options.cat,
      .frame_ms = DEMO_FRAME_MS,
      .did_finish_loop = prv_did_finish_loop,
      .context = demo,
  });
  if (!demo->cat_animation) {
    free(demo);
    return NULL;
  }

  return demo;
}

void demo_update(DemoRef demo) {
  if (!demo) {
    return;
  }
  const DeviceButtons *buttons = device_get_buttons(demo->device);
  uint8_t animation = cat_animation_get_animation(demo->cat_animation);
  if (!demo->started) {
    demo->started = true;
    prv_show(demo, s_animation < CAT_ANIMATION_COUNT ? s_animation : 0);
  } else if (buttons->up->wasPressed()) {
    prv_show(demo, prv_previous(animation));
  } else if (buttons->down->wasPressed()) {
    prv_show(demo, prv_next(animation));
  } else if (buttons->press->wasPressed()) {
    demo->paused = !demo->paused;
    demo->loops = 0;
  }
  cat_animation_update(demo->cat_animation); // draws the frame when due; calls prv_did_finish_loop after each loop
}

void demo_deinit(DemoRef demo) {
  if (!demo) {
    return;
  }
  cat_animation_deinit(demo->cat_animation);
  free(demo);
}
