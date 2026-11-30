#include "app.h"
#include "cat.h"
#include "device.h"
#include "runloop.h"
#include "util.h"

struct App {
  DeviceRef device;
  RunloopRef runloop;
};

static void prv_did_woke_up(DeviceWake wake, void *context) {
  if (wake == DEVICE_WAKE_NONE) {
    LOG_INFO("• start");
  } else if (wake == DEVICE_WAKE_BUTTON) {
    LOG_INFO("• woke up for interaction");
  } else if (wake == DEVICE_WAKE_TIMER) {
    LOG_INFO("• woke up for periodic tasks");
  }
}

static void prv_will_go_to_sleep(RunloopSleep reason, void *context) {
  if (reason == RUNLOOP_SLEEP_IDLE) {
    LOG_INFO("• will go to sleep because device is idle");
  } else if (reason == RUNLOOP_SLEEP_PERIODIC) {
    LOG_INFO("• will go back to sleep after periodic task");
  }
}

static void prv_update(void *context) {
  LOG_INFO("• update");
  AppRef app = (AppRef)context;
  device_delay(app->device, 1000);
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
  device_deinit(app->device);
  free(app);
}
