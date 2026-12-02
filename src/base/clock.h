#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Clock *ClockRef; // opaque: struct is only defined in clock.cpp

// Local wall time (no time zone: whatever the uploading computer's clock said).
typedef struct {
  uint16_t year;   // e.g. 2026
  uint8_t month;   // 1-12
  uint8_t day;     // 1-31
  uint8_t hour;    // 0-23
  uint8_t minute;  // 0-59
  uint8_t second;  // 0-59
  uint8_t weekday; // 0 Sunday .. 6 Saturday
} ClockTime;

// Wall clock on the CoreInk's battery-backed RTC (BM8563, M5.Rtc), which keeps running through sleep and power-off.
// On the first boot after an upload it sets the RTC to the upload time (src/build_time.h, written by
// tools/stamp_time.sh) and remembers that upload in flash (NVS), so later reboots keep the running time. Without
// build_time.h it never sets the RTC.
// Call after M5.begin(). Returns NULL if the RTC is missing or allocation fails.
// Owned by the device (device.h; device_get_clock).
ClockRef clock_init(void);

// Current time. Returns false (out untouched) if the time isn't known: the RTC was never set, or its backup power
// dropped (it then counts from garbage until the next upload), or the RTC can't be read; also for NULL arguments.
bool clock_get_time(ClockRef clock, ClockTime *out);

// Current time as seconds since 2000-01-01 00:00:00 local time, for measuring elapsed time across sleeps and
// power-offs. 0 when the time isn't known (see clock_get_time) or for NULL.
uint32_t clock_get_seconds(ClockRef clock);

// Logs the current time ("Time 2026-11-30 18:02:27"), or "Time unknown" when it isn't known or for NULL.
void clock_log(ClockRef clock);

void clock_deinit(ClockRef clock);
