#pragma once

#include "clock.h"
#include "power.h"
#include <M5Unified.h>
#include <stdint.h>

typedef struct Device *DeviceRef; // opaque: struct is only defined in device.cpp

// Every button on the CoreInk (M5Unified's buttons). Their state is refreshed by device_update; read it with
// wasPressed(), isPressed(), wasHold(), wasClicked() etc.
typedef struct {
  m5::Button_Class *up;    // dial rolled up (M5.BtnA, GPIO37)
  m5::Button_Class *press; // dial pressed in (M5.BtnB, GPIO38); also wakes the board from device_deep_sleep
  m5::Button_Class *down;  // dial rolled down (M5.BtnC, GPIO39)
  m5::Button_Class *top;   // button on the top edge (M5.BtnEXT, GPIO5)
  m5::Button_Class *power; // power button on the side (M5.BtnPWR, GPIO27); also powers the board on when it's off
} DeviceButtons;

// The M5Stack CoreInk itself: starts M5Unified with this project's configuration (Serial at 115200 for LOG_*),
// owns the board pins (dial press GPIO38 wakes it, power hold GPIO12 keeps it on when on battery), deep sleep, the
// wall clock (battery-backed RTC, see clock.h) and the battery (power.h).
// Create it first; everything else uses M5.* after it. Create only one; returns NULL if the RTC is missing or
// allocation fails.
// Owned by the app (app.h).
DeviceRef device_init(void);

// Why the sketch is running.
typedef enum {
  DEVICE_WAKE_NONE,   // cold boot: power-on, reset or upload
  DEVICE_WAKE_BUTTON, // woke from device_deep_sleep by the dial press
  DEVICE_WAKE_TIMER,  // woke from device_deep_sleep by its timer
} DeviceWake;

// Why this boot happened (device_deep_sleep restarts the sketch on waking). After a dial wake-up the press has already
// been released by the time device_init returns, so it doesn't count as a new press. DEVICE_WAKE_NONE for NULL.
DeviceWake device_get_wake(DeviceRef device);

// The wall clock, created by device_init and freed by device_deinit. NULL for NULL.
ClockRef device_get_clock(DeviceRef device);

// The battery (power.h): its charge and charging, sampled once a minute by device_update. Created by device_init and
// freed by device_deinit. NULL for NULL.
PowerRef device_get_power(DeviceRef device);

// All buttons; points into the device, valid until device_deinit. NULL for NULL.
const DeviceButtons *device_get_buttons(DeviceRef device);

// The board's e-ink display (M5.Display, 200 x 200, 1-bit), for drawing. NULL for NULL.
M5GFX *device_get_display(DeviceRef device);

// A size on the display, px.
typedef struct {
  uint16_t width;
  uint16_t height;
} DeviceSize;

// A point on the display, px.
typedef struct {
  int16_t x;
  int16_t y;
} DevicePoint;

// An area on the display, px.
typedef struct {
  int16_t x; // top-left corner
  int16_t y;
  uint16_t width;
  uint16_t height;
} DeviceRect;

// The display's size in its current rotation (200 x 200 on the CoreInk). 0 x 0 for NULL.
DeviceSize device_get_display_size(DeviceRef device);

// Draws onto the display inside a full refresh; context is the pointer given to device_full_refresh.
typedef void (*DeviceDrawHandler)(void *context);

// A full (flashing, high-quality) refresh of the e-ink, done twice (the first, switching from the fast mode, can show
// the screen from before): clears the screen to white, calls draw (may be NULL, called once per pass) to add content,
// and waits until the panel has finished; clears any ghosting. Afterwards the panel is back in its fast mode, so later
// drawing does quick partial refreshes. No-op for NULL.
void device_full_refresh(DeviceRef device, DeviceDrawHandler draw, void *context);

// Puts the e-ink in its fastest refresh mode (epd_fastest: quick partial refreshes, more ghosting) for the drawing
// that follows. Doesn't draw or refresh anything itself, and doesn't wait for a refresh in progress. The panel is
// already in this mode after device_full_refresh; use it to switch back after setting another mode on the display
// directly. No-op for NULL.
void device_fastest_refresh(DeviceRef device);

// Call once per loop: reads the buttons (M5.update) and passes on to power_update (a battery sample once a minute).
// No-op for NULL.
void device_update(DeviceRef device);

// Waits `ms` milliseconds (M5.delay: yields to other tasks, keeps the watchdog fed). No-op for NULL.
void device_delay(DeviceRef device, uint32_t ms);

// Deep-sleeps until the dial is pressed or, if wake_after_s > 0, until that many seconds have passed (0: only the
// dial). On success never returns (waking restarts the sketch, RAM is lost except RTC_DATA_ATTR variables, the e-ink
// keeps its image; see device_get_wake). Waits for the dial to be released first and for the display to finish
// refreshing. Returns false if sleep couldn't be armed (and for NULL).
bool device_deep_sleep(DeviceRef device, uint32_t wake_after_s);

void device_deinit(DeviceRef device);
