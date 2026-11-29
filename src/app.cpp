#include "app.h"
#include "cat.h"
#include "util.h"
#include <M5Unified.h>

#define CAT_FRAME_MS 700

struct App {
  CatRef cat;
};

static AppRef s_app;

AppRef app_init(void) {
  if (s_app) {
    LOG_ERROR("App already active");
    return NULL;
  }

  auto cfg = M5.config();
  M5.begin(cfg);

  AppRef app = (AppRef)malloc(sizeof(struct App));
  GUARD_NOT_NULL(app, "Failed to allocate App");
  memset(app, 0, sizeof(struct App));

  // One full refresh to clear the panel, then fast partial refreshes for the animation.
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.fillScreen(TFT_WHITE);
  M5.Display.setEpdMode(epd_mode_t::epd_fastest);

  app->cat = cat_init(CatOptions{
      .x = (int16_t)((M5.Display.width() - CAT_FRAME_WIDTH) / 2),
      .y = (int16_t)((M5.Display.height() - CAT_FRAME_HEIGHT) / 2),
      .frame_ms = CAT_FRAME_MS,
  });
  if (!app->cat) {
    free(app);
    return NULL;
  }

  s_app = app;
  return app;
}

void app_loop(AppRef app) {
  if (!app) {
    return;
  }
  cat_update(app->cat);
  M5.delay(10);
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  cat_deinit(app->cat);
  if (s_app == app) {
    s_app = NULL;
  }
  free(app);
}
