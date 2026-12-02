#include "runloop.h"
#include "util.h"

#define RUNLOOP_IDLE_MS 30000 // awake this long after the last button activity
#define RUNLOOP_WAKE_S 600    // asleep, wake up this often to check in (device.cpp's battery history counts on it)

struct Runloop {
  DeviceRef device;
  RunloopHandlers handlers;
  void *context;
  bool started;       // did_woke_up has been called
  uint32_t active_ms; // millis() of the last button activity (or of startup)
  bool sleep_enabled; // false: never deep-sleeps (runloop_set_sleep_enabled)
};

// True if any button is held down or was just released.
static bool prv_buttons_active(const DeviceButtons *buttons) {
  m5::Button_Class *all[] = {buttons->up, buttons->press, buttons->down, buttons->top, buttons->power};
  for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
    if (all[i]->isPressed() || all[i]->wasReleased()) {
      return true;
    }
  }
  return false;
}

// Tells the handler (which leaves the screen as it should look while asleep), then deep-sleeps until the dial is
// pressed or RUNLOOP_WAKE_S pass; normally never returns (waking restarts the sketch).
static void prv_deep_sleep(RunloopRef runloop, RunloopSleep reason) {
  if (runloop->handlers.will_go_to_sleep) {
    runloop->handlers.will_go_to_sleep(reason, runloop->context);
  }
  device_deep_sleep(runloop->device, RUNLOOP_WAKE_S);
  // still awake: sleep couldn't be armed
}

// First update: tells the handler why the sketch is running; after a timer wake-up goes straight back to sleep.
static void prv_start(RunloopRef runloop) {
  runloop->started = true;
  DeviceWake wake = device_get_wake(runloop->device);
  if (runloop->handlers.did_woke_up) {
    runloop->handlers.did_woke_up(wake, runloop->context);
  }
  if (wake == DEVICE_WAKE_TIMER && runloop->sleep_enabled) {
    if (runloop->handlers.update) {
      runloop->handlers.update(runloop->context); // no draw: the screen keeps the sleep picture
    }
    prv_deep_sleep(runloop, RUNLOOP_SLEEP_PERIODIC); // the screen still shows what it showed before
    // still awake: sleep couldn't be armed; carry on as if woken by the dial
  }
  runloop->active_ms = millis();
}

RunloopRef runloop_init(RunloopOptions options) {
  GUARD_OPTIONS(options.device, "Runloop needs a device");
  ALLOC_REF(RunloopRef, runloop);
  runloop->device = options.device;
  runloop->handlers = options.handlers;
  runloop->context = options.context;
  runloop->active_ms = millis();
  runloop->sleep_enabled = true;

  return runloop;
}

void runloop_update(RunloopRef runloop) {
  if (!runloop) {
    return;
  }
  device_update(runloop->device);
  if (!runloop->started) {
    prv_start(runloop);
  } else {
    uint32_t now = millis();
    if (prv_buttons_active(device_get_buttons(runloop->device))) {
      runloop->active_ms = now;
    }
    bool will_go_to_sleep = now - runloop->active_ms >= RUNLOOP_IDLE_MS;
    if (runloop->handlers.update) {
      runloop->handlers.update(runloop->context);
    }
    if (runloop->handlers.draw) {
      runloop->handlers.draw(runloop->context);
    }
    if (will_go_to_sleep && runloop->sleep_enabled) {
      prv_deep_sleep(runloop, RUNLOOP_SLEEP_IDLE);
      runloop->active_ms = millis(); // still awake: sleep failed; don't retry every loop
    }
  }
}

void runloop_set_sleep_enabled(RunloopRef runloop, bool enabled) {
  if (!runloop || runloop->sleep_enabled == enabled) {
    return;
  }
  runloop->sleep_enabled = enabled;
  runloop->active_ms = millis(); // re-enabled: a whole idle period before the next sleep
  LOG_INFO("Runloop sleep %s", enabled ? "enabled" : "disabled");
}

bool runloop_is_sleep_enabled(RunloopRef runloop) {
  return runloop && runloop->sleep_enabled;
}

void runloop_deinit(RunloopRef runloop) {
  if (!runloop) {
    return;
  }
  free(runloop);
}
