#pragma once

#include "device.h"

typedef struct Runloop *RunloopRef; // opaque: struct is only defined in runloop.cpp

// Why the board is about to deep-sleep.
typedef enum {
  RUNLOOP_SLEEP_IDLE,     // no button activity for 30 s; will_go_to_sleep draws what the screen shows while asleep
  RUNLOOP_SLEEP_PERIODIC, // back to sleep after a timer wake-up (did_woke_up with DEVICE_WAKE_TIMER); screen untouched
} RunloopSleep;

typedef struct {
  // Called once, from the first runloop_update, with why the sketch is running (see DeviceWake). After
  // DEVICE_WAKE_TIMER the board goes straight back to sleep when it returns: do the background work here, and don't
  // draw unless needed (nothing else touches the screen on a timer wake-up). Otherwise the board stays awake until
  // it's idle, calling update and draw.
  void (*did_woke_up)(DeviceWake wake, void *context);
  // State and input: runs on every runloop_update while awake, after the buttons are read (also on the last one
  // before an idle sleep), and once after a timer wake-up, between did_woke_up and
  // will_go_to_sleep(RUNLOOP_SLEEP_PERIODIC). Don't draw here.
  void (*update)(void *context);
  // Drawing: runs right after update on every runloop_update while awake (also on the last one before an idle sleep),
  // but not after a timer wake-up, so the screen keeps what it showed while asleep.
  void (*draw)(void *context);
  // Called right before every deep sleep (after draw for RUNLOOP_SLEEP_IDLE, after update for
  // RUNLOOP_SLEEP_PERIODIC); the board sleeps when it returns. Not called if sleep is skipped.
  void (*will_go_to_sleep)(RunloopSleep reason, void *context);
} RunloopHandlers;

typedef struct {
  DeviceRef device;         // must not be NULL and must outlive the runloop
  RunloopHandlers handlers; // any member may be NULL
  void *context;            // handed back to every handler
} RunloopOptions;

// Keeps the board awake only while it's used, to save battery. Any button activity (press, hold or release) keeps
// it awake; after 30 s without any it deep-sleeps (will_go_to_sleep first: the
// e-ink keeps whatever it leaves on screen) until the dial is pressed or 10 minutes pass.
// The first runloop_update calls did_woke_up; after a timer wake-up the board then goes straight back to sleep; check
// device_get_wake before drawing at startup, so a timer wake-up doesn't touch the screen. Deep sleep restarts the
// sketch on waking, so runloop_update normally doesn't return when it sleeps; if sleep can't be armed it carries on
// awake. Returns NULL if device is NULL or allocation fails.
// Owned by the app (app.h).
RunloopRef runloop_init(RunloopOptions options);

// Call once per loop: runs device_update, tracks button activity, calls the handlers and sleeps once the board has
// been idle long enough (or right away after a timer wake-up). No-op for NULL.
void runloop_update(RunloopRef runloop);

// Turns deep sleep off (false) or back on (true): while off, the board stays awake however long it's idle, and a timer
// wake-up carries on awake (as if woken by the dial) instead of going straight back to sleep; will_go_to_sleep isn't
// called. Turning it back on starts the idle time over. Kept in RAM only: every boot starts with sleep on. No-op if
// unchanged, and for NULL.
void runloop_set_sleep_enabled(RunloopRef runloop, bool enabled);

// Deep sleep is on (runloop_set_sleep_enabled); false for NULL.
bool runloop_is_sleep_enabled(RunloopRef runloop);

void runloop_deinit(RunloopRef runloop);
