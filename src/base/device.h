#pragma once

#include "clock.h"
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
// owns the board pins (dial press GPIO38 wakes it, power hold GPIO12 keeps it on when on battery), deep sleep and
// the wall clock (battery-backed RTC, see clock.h).
// Create it first; everything else uses M5.* after it. Create only one; returns NULL if the RTC is missing or
// allocation fails.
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

// Battery charge, 0-100 %, estimated from the newest battery voltage sample (linear from 3.3 V = 0 to 4.2 V = 100; the
// CoreInk has no fuel gauge, so it's rough and reads 100 while on USB). -1 if it can't be read and for NULL.
int8_t device_get_battery_level(DeviceRef device);

// Best guess whether the battery is charging. The CoreInk can't report it (no charger status the ESP32 can read), so
// it's estimated from battery voltage samples, taken once a minute by device_update while awake and on boot when the
// newest is a minute old; they're kept in RTC memory, so the history carries on through deep sleep and its timer
// wake-ups. Charging if the latest sample is at or above ~4.28 V (on USB it reads ~4.30-4.32 V, a full battery off USB
// settles at ~4.23 V) or the voltage rose since a sample at least 5 minutes older (asleep: the one before the sleep).
// It can stay true for a few minutes after unplugging, while the voltage settles. After a power-on, a sleep without
// wake-ups for 25 minutes or with the clock unset, only the 4.28 V part works until there are samples 5 minutes
// apart. false for NULL.
bool device_is_charging(DeviceRef device);

// The battery at a glance.
typedef struct {
  int16_t voltage_mv; // the latest sample (device_update takes one a minute), mV; 0 if none could be read
  int8_t level;       // 0-100 %, -1 if it can't be read (see device_get_battery_level)
  bool charging;      // best guess (see device_is_charging)
} DeviceBatteryState;

// Voltage, level and charging together. voltage_mv 0, level -1 and charging false for NULL.
DeviceBatteryState device_get_battery_state(DeviceRef device);

// Logs device_get_battery_state as one LOG_INFO line. No-op for NULL.
void device_log_battery_state(DeviceRef device);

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

// Call once per loop: reads the buttons (M5.update) and, once a minute, samples the battery voltage for
// device_is_charging. No-op for NULL.
void device_update(DeviceRef device);

// Waits `ms` milliseconds (M5.delay: yields to other tasks, keeps the watchdog fed). No-op for NULL.
void device_delay(DeviceRef device, uint32_t ms);

// Deep-sleeps until the dial is pressed or, if wake_after_s > 0, until that many seconds have passed (0: only the
// dial). On success never returns (waking restarts the sketch, RAM is lost except RTC_DATA_ATTR variables, the e-ink
// keeps its image; see device_get_wake). Waits for the dial to be released first and for the display to finish
// refreshing. Returns false if sleep couldn't be armed (and for NULL).
bool device_deep_sleep(DeviceRef device, uint32_t wake_after_s);

void device_deinit(DeviceRef device);
