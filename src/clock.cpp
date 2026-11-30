#include "clock.h"
#include "util.h"
#include <M5Unified.h>
#include <Preferences.h>

#if __has_include("build_time.h")
#include "build_time.h"
#endif

#define PREFS_NAMESPACE "clock"
#define PREFS_STAMP "stamp" // BUILD_TIME_STAMP of the upload the RTC was last set from

struct Clock {
  bool valid; // the RTC holds a real time
};

static ClockRef s_clock;

// Days from 2000-01-01 to year-month-day (proleptic Gregorian, valid 2000..2099 like the RTC).
static uint32_t prv_days(uint16_t year, uint8_t month, uint8_t day) {
  static const uint16_t before_month[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  uint32_t y = year - 2000;
  uint32_t days = y * 365 + (y + 3) / 4; // leap days in 2000..year-1 (2000 is a leap year)
  days += before_month[month - 1] + (day - 1);
  if (month > 2 && y % 4 == 0) {
    days++;
  }
  return days;
}

#ifdef BUILD_TIME_STAMP
// Sets the RTC from build_time.h once per upload. Returns true if the RTC now holds the upload time.
static bool prv_set_from_upload(void) {
  Preferences prefs;
  if (!prefs.begin(PREFS_NAMESPACE, false)) {
    LOG_ERROR("Clock: can't open preferences");
    return false;
  }
  bool fresh = prefs.getULong(PREFS_STAMP, 0) != BUILD_TIME_STAMP;
  bool ok = false;
  if (fresh) {
    m5::rtc_datetime_t dt;
    dt.date = m5::rtc_date_t(BUILD_TIME_YEAR, BUILD_TIME_MONTH, BUILD_TIME_DAY); // weekday auto-computed
    dt.time = m5::rtc_time_t(BUILD_TIME_HOUR, BUILD_TIME_MINUTE, BUILD_TIME_SECOND);
    ok = M5.Rtc.setDateTime(dt);
    if (ok) {
      prefs.putULong(PREFS_STAMP, BUILD_TIME_STAMP);
      LOG_INFO("Clock set to upload time %04d-%02d-%02d %02d:%02d:%02d", BUILD_TIME_YEAR, BUILD_TIME_MONTH,
               BUILD_TIME_DAY, BUILD_TIME_HOUR, BUILD_TIME_MINUTE, BUILD_TIME_SECOND);
    } else {
      LOG_ERROR("Clock: failed to set the RTC");
    }
  }
  prefs.end();
  return ok;
}
#endif

ClockRef clock_init(void) {
  if (s_clock) {
    LOG_ERROR("Clock already active");
    return NULL;
  }
  if (!M5.Rtc.isEnabled()) {
    LOG_ERROR("Clock: no RTC");
    return NULL;
  }

  ClockRef clock = (ClockRef)malloc(sizeof(struct Clock));
  GUARD_NOT_NULL(clock, "Failed to allocate Clock");
  memset(clock, 0, sizeof(struct Clock));

  bool lost = M5.Rtc.getVoltLow(); // backup power dropped at some point: the running time is garbage
  bool set = false;
#ifdef BUILD_TIME_STAMP
  set = prv_set_from_upload(); // setting the time also clears the RTC's voltage-low flag
#endif
  clock->valid = set || !lost;
  if (!clock->valid) {
    LOG_ERROR("Clock: RTC lost power; time unknown until the next upload");
  }

  s_clock = clock;
  return clock;
}

bool clock_get_time(ClockRef clock, ClockTime *out) {
  if (!clock || !out || !clock->valid) {
    return false;
  }
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt) || !dt.date.isValid() || !dt.time.isValid() || dt.date.year < 2000) {
    return false;
  }
  out->year = (uint16_t)dt.date.year;
  out->month = (uint8_t)dt.date.month;
  out->day = (uint8_t)dt.date.date;
  out->hour = (uint8_t)dt.time.hours;
  out->minute = (uint8_t)dt.time.minutes;
  out->second = (uint8_t)dt.time.seconds;
  out->weekday = (uint8_t)dt.date.weekDay;
  return true;
}

uint32_t clock_get_seconds(ClockRef clock) {
  ClockTime t;
  if (!clock_get_time(clock, &t)) {
    return 0;
  }
  return prv_days(t.year, t.month, t.day) * 86400u + t.hour * 3600u + t.minute * 60u + t.second;
}

void clock_log(ClockRef clock) {
  ClockTime t;
  if (!clock_get_time(clock, &t)) {
    LOG_INFO("Time unknown");
    return;
  }
  LOG_INFO("Time %04d-%02d-%02d %02d:%02d:%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
}

void clock_deinit(ClockRef clock) {
  if (!clock) {
    return;
  }
  if (s_clock == clock) {
    s_clock = NULL;
  }
  free(clock);
}
