#include "intro.h"
#include "../../base/util.h"
#include "base/intro_layer.h"
#include <Preferences.h>

#define PREFS_NAMESPACE "intro"
#define PREFS_SEEN "seen"

struct Intro {
  DeviceRef device;
  IntroLayerRef intro_layer; // owned by the intro
  IntroDidFinishHandler did_finish;
  void *context;
  bool visible;
};

// Whether the intro has been seen (finished) before.
static bool prv_load_seen(void) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, true)) {
    return false; // nothing saved yet (the namespace doesn't exist until the first save)
  }
  bool seen = prefs.getBool(PREFS_SEEN, false);
  prefs.end();
  return seen;
}

static void prv_save_seen(bool seen) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, false)) {
    LOG_ERROR("Intro: can't open preferences");
    return;
  }
  prefs.putBool(PREFS_SEEN, seen);
  prefs.end();
}

static void prv_set_visible(IntroRef intro, bool visible) {
  intro->visible = visible;
  intro_layer_set_visible(intro->intro_layer, visible);
}

IntroRef intro_init(IntroOptions options) {
  GUARD_OPTIONS(options.device, "Intro needs a device");
  ALLOC_REF(IntroRef, intro);
  intro->device = options.device;
  intro->did_finish = options.did_finish;
  intro->context = options.context;

  DeviceSize display = device_get_display_size(options.device);
  intro->intro_layer = intro_layer_init(IntroLayerOptions{
      .device = options.device,
      .frame = DeviceRect{.x = 0, .y = 0, .width = display.width, .height = display.height},
  });
  GUARD_INIT(intro->intro_layer, intro_deinit, intro);

  if (!prv_load_seen()) {
    LOG_INFO("Intro: first run");
    prv_set_visible(intro, true);
  }
  return intro;
}

bool intro_is_visible(IntroRef intro) {
  return intro && intro->visible;
}

void intro_reset(IntroRef intro) {
  if (!intro) {
    return;
  }
  prv_save_seen(false);
  prv_set_visible(intro, true);
}

void intro_update(IntroRef intro) {
  if (!intro || !intro->visible) {
    return;
  }
  if (!device_get_buttons(intro->device)->press->wasPressed()) {
    return;
  }
  LOG_INFO("Intro: finished");
  prv_save_seen(true);
  prv_set_visible(intro, false);
  if (intro->did_finish) {
    intro->did_finish(intro->context);
  }
}

void intro_draw(IntroRef intro) {
  if (!intro) {
    return;
  }
  intro_layer_draw(intro->intro_layer);
}

void intro_device_did_woke_up(IntroRef intro, DeviceWake wake) {
  if (!intro) {
    return;
  }
  intro_layer_did_woke_up(intro->intro_layer, wake);
}

void intro_device_will_go_to_sleep(IntroRef intro, RunloopSleep reason) {
  if (!intro) {
    return;
  }
  intro_layer_will_go_to_sleep(intro->intro_layer, reason);
}

void intro_deinit(IntroRef intro) {
  if (!intro) {
    return;
  }
  intro_layer_deinit(intro->intro_layer);
  free(intro);
}
