#include "app.h"
#include "cat.h"
#include "demo.h"
#include "device.h"
#include "game.h"
#include "runloop.h"
#include "util.h"

struct App {
  DeviceRef device;
  GameRef game;
  DemoRef demo;
  RunloopRef runloop;
};

static void prv_did_woke_up(DeviceWake wake, void *context) {
  AppRef app = (AppRef)context;
  game_did_woke_up(app->game, wake);
}

static void prv_update(void *context) {
  AppRef app = (AppRef)context;
  game_update(app->game);
  demo_update(app->demo);
}

static void prv_will_go_to_sleep(RunloopSleep reason, void *context) {
  AppRef app = (AppRef)context;
  game_will_go_to_sleep(app->game, reason);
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

  app->game = game_init(GameOptions{.device = app->device});
  if (!app->game) {
    device_deinit(app->device);
    free(app);
    return NULL;
  }

  app->demo = demo_init(DemoOptions{.device = app->device});
  if (!app->demo) {
    game_deinit(app->game);
    device_deinit(app->device);
    free(app);
    return NULL;
  }

  app->runloop = runloop_init(RunloopOptions{
      .device = app->device,
      .handlers =
          RunloopHandlers{
              .did_woke_up = prv_did_woke_up,
              .update = prv_update,
              .will_go_to_sleep = prv_will_go_to_sleep,
          },
      .context = app,
  });
  if (!app->runloop) {
    demo_deinit(app->demo);
    game_deinit(app->game);
    device_deinit(app->device);
    free(app);
    return NULL;
  }

  // One full refresh to clear the panel; later drawing uses fast partial refreshes. Not on a periodic wake-up: the
  // runloop goes back to sleep at once, and the screen keeps what it showed.
  if (device_get_wake(app->device) != DEVICE_WAKE_TIMER) {
    device_full_refresh(app->device, NULL, NULL);
  }

  return app;
}

void app_loop(AppRef app) {
  if (!app) {
    return;
  }
  runloop_update(app->runloop);
  device_delay(app->device, 10);
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  runloop_deinit(app->runloop);
  demo_deinit(app->demo);
  game_deinit(app->game);
  device_deinit(app->device);
  free(app);
}
