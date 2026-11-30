#include "app.h"
#include "cat.h"
#include "device.h"
#include "state.h"
#include "util.h"
#include <M5Unified.h>

struct App {
  DeviceRef device;
  StateRef state;
  CatRef cat;
};

// Clears the screen and deep-sleeps until the dial is pressed again; normally never returns (waking restarts the
// sketch).
static void prv_deep_sleep(AppRef app) {
  device_full_refresh(app->device, NULL, NULL);
  device_deep_sleep(app->device);
  // still awake: sleep couldn't be armed; the screen is already clear
}

AppRef app_init(void) {
  DeviceRef device = device_init();
  if (!device) {
    return NULL;
  }

  AppRef app = (AppRef)malloc(sizeof(struct App));
  if (!app) {
    LOG_ERROR("Failed to allocate App");
    device_deinit(device);
    return NULL;
  }
  memset(app, 0, sizeof(struct App));
  app->device = device;

  app->state = state_init(StateOptions{.device = app->device});
  if (!app->state) {
    device_deinit(app->device);
    free(app);
    return NULL;
  }

  // One full refresh to clear the panel; later drawing uses fast partial refreshes.
  device_full_refresh(app->device, NULL, NULL);

  // Starts paused: it draws nothing until cat_set_paused(app->cat, false).
  app->cat = cat_init(CatOptions{.device = app->device});
  if (!app->cat) {
    state_deinit(app->state);
    device_deinit(app->device);
    free(app);
    return NULL;
  }

  return app;
}

void app_loop(AppRef app) {
  if (!app) {
    return;
  }
  device_update(app->device);
  if (M5.BtnB.wasPressed()) {
    prv_deep_sleep(app);
  }
  cat_update(app->cat);
  device_delay(app->device, 10);
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  cat_deinit(app->cat);
  state_deinit(app->state);
  device_deinit(app->device);
  free(app);
}
