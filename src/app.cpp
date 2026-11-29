#include "app.h"
#include "util.h"
#include <M5Unified.h>

struct App {
  uint8_t unused; // placeholder until the app owns module refs
};

static AppRef s_app;

static void prv_draw(void) {
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.fillScreen(TFT_WHITE);
  M5.Display.setTextColor(TFT_BLACK, TFT_WHITE);
  M5.Display.setTextDatum(middle_center);
  M5.Display.setFont(&fonts::FreeSansBold18pt7b);
  M5.Display.drawString("Hey there", M5.Display.width() / 2, M5.Display.height() / 2);
}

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

  s_app = app;
  prv_draw();
  return app;
}

void app_loop(AppRef app) {
  if (!app) {
    return;
  }
  M5.delay(1000);
}

void app_deinit(AppRef app) {
  if (!app) {
    return;
  }
  if (s_app == app) {
    s_app = NULL;
  }
  free(app);
}
