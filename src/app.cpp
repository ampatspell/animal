#include "app.h"
#include "cat.h"
#include "clock.h"
#include "power.h"
#include "util.h"
#include <M5Unified.h>

#define CAT_FRAME_MS 700
#define LABEL_Y 184 // centre of the animation name under the cat
#define LABEL_H 24
#define SLEEP_PIN GPIO_NUM_38   // dial press (M5.BtnB) toggles sleep
#define POWER_HOLD_PIN GPIO_NUM_12 // keeps the CoreInk powered on battery; latched high through deep sleep
#define SLEEP_FRAME 1           // shown while asleep: the 2nd frame of the sleeping animation
#define SERIAL_BAUD 115200      // LOG_* output; M5Unified leaves Serial off unless asked
#define TIME_LOG_MS 30000       // how often the current time is logged

struct App {
  ClockRef clock;
  CatRef cat;
  uint32_t time_logged_ms; // millis() of the last time log line
};

static AppRef s_app;
// Survives deep sleep (RTC memory): the animation to come back to on wake.
static RTC_DATA_ATTR CatAnimation s_resume_animation = CAT_ANIMATION_HAPPY;

static void prv_log_time(AppRef app) {
  clock_log(app->clock);
  app->time_logged_ms = millis();
}

static void prv_draw_label(AppRef app) {
  CatAnimation animation = cat_get_animation(app->cat);
  if (animation >= CAT_ANIMATION_COUNT) {
    return;
  }
  M5.Display.startWrite();
  M5.Display.fillRect(0, LABEL_Y - LABEL_H / 2, M5.Display.width(), LABEL_H, TFT_WHITE);
  M5.Display.drawString(cat_animation_names[animation], M5.Display.width() / 2, LABEL_Y);
  M5.Display.endWrite();
}

// Dial up/down steps through the animations, wrapping around.
static void prv_step_animation(AppRef app, int step) {
  int next = ((int)cat_get_animation(app->cat) + step + CAT_ANIMATION_COUNT) % CAT_ANIMATION_COUNT;
  cat_set_animation(app->cat, (CatAnimation)next);
  LOG_INFO("Animation: %s", cat_animation_names[next]);
  prv_draw_label(app);
}

static void prv_wait_for_release(void) {
  while (M5.BtnB.isPressed()) {
    M5.delay(10);
    M5.update();
  }
}

// One full (flashing) refresh of a white screen, optionally with a cat frame on it: clears any ghosting.
static void prv_full_refresh(AppRef app, bool sleeping_cat) {
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.startWrite();
  M5.Display.fillScreen(TFT_WHITE);
  if (sleeping_cat) {
    cat_draw_frame(app->cat, CAT_ANIMATION_SLEEPING, SLEEP_FRAME);
  }
  M5.Display.endWrite();
}

// Never returns: shows the sleeping cat and deep-sleeps until the dial is pressed again. Waking restarts the
// sketch; app_init then resumes the current animation (kept in s_resume_animation).
static void prv_sleep(AppRef app) {
  cat_set_paused(app->cat, true);
  prv_full_refresh(app, true);
  M5.Display.waitDisplay();
  prv_wait_for_release();
  s_resume_animation = cat_get_animation(app->cat);
  LOG_INFO("Deep sleep until the dial is pressed");
  Serial.flush(); // send the line before the UART powers down
  power_deep_sleep_until_low(SLEEP_PIN, POWER_HOLD_PIN);
  LOG_ERROR("Deep sleep failed"); // only reached if the wake-up couldn't be armed
  prv_full_refresh(app, false);
  M5.Display.setEpdMode(epd_mode_t::epd_fastest);
  cat_set_paused(app->cat, false);
  prv_draw_label(app);
}

AppRef app_init(void) {
  if (s_app) {
    LOG_ERROR("App already active");
    return NULL;
  }

  auto cfg = M5.config();
  cfg.serial_baudrate = SERIAL_BAUD;
  M5.begin(cfg);
  bool woke = power_woke_from_deep_sleep(POWER_HOLD_PIN);
  LOG_INFO("%s", woke ? "animal waking from deep sleep" : "animal starting");
  if (woke) {
    prv_wait_for_release(); // the press that woke us shouldn't count as a new one
  } else {
    s_resume_animation = CAT_ANIMATION_HAPPY;
  }

  AppRef app = (AppRef)malloc(sizeof(struct App));
  GUARD_NOT_NULL(app, "Failed to allocate App");
  memset(app, 0, sizeof(struct App));

  app->clock = clock_init(); // NULL if the RTC is missing: the app runs without wall time
  prv_log_time(app);

  // One full refresh to clear the panel, then fast partial refreshes for the animation.
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.fillScreen(TFT_WHITE);
  M5.Display.setEpdMode(epd_mode_t::epd_fastest);
  M5.Display.setTextColor(TFT_BLACK, TFT_WHITE);
  M5.Display.setTextDatum(middle_center);
  M5.Display.setFont(&fonts::FreeSans9pt7b);

  app->cat = cat_init(CatOptions{
      .x = (int16_t)((M5.Display.width() - CAT_FRAME_WIDTH) / 2),
      .y = (int16_t)((LABEL_Y - LABEL_H / 2 - CAT_FRAME_HEIGHT) / 2),
      .frame_ms = CAT_FRAME_MS,
      .animation = s_resume_animation < CAT_ANIMATION_COUNT ? s_resume_animation : CAT_ANIMATION_HAPPY,
  });
  if (!app->cat) {
    clock_deinit(app->clock);
    free(app);
    return NULL;
  }

  s_app = app;
  prv_draw_label(app);
  return app;
}

void app_loop(AppRef app) {
  if (!app) {
    return;
  }
  M5.update();
  if (M5.BtnA.wasPressed()) {
    prv_step_animation(app, -1);
  }
  if (M5.BtnC.wasPressed()) {
    prv_step_animation(app, 1);
  }
  if (M5.BtnB.wasPressed()) {
    prv_sleep(app);
  }
  if (millis() - app->time_logged_ms >= TIME_LOG_MS) {
    prv_log_time(app);
  }
  cat_update(app->cat);
  M5.delay(10);
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  cat_deinit(app->cat);
  clock_deinit(app->clock);
  if (s_app == app) {
    s_app = NULL;
  }
  free(app);
}
