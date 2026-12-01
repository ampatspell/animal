#include "intro_layer.h"
#include "../../../base/util.h"

#define INTRO_LAYER_RADIUS 8 // px, corners of the border
#define INTRO_LAYER_FONT (&fonts::FreeSansBold9pt7b)

struct IntroLayer {
  DeviceRef device;
  DeviceRect frame;
  bool visible;
  bool on_screen; // what the screen shows: the intro (true) or what's under it
};

static void prv_render(IntroLayerRef intro_layer) {
  M5GFX *display = device_get_display(intro_layer->device);
  DeviceRect frame = intro_layer->frame;
  display->startWrite();
  display->setClipRect(frame.x, frame.y, frame.width, frame.height);
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  if (intro_layer->visible) {
    display->drawRoundRect(frame.x, frame.y, frame.width, frame.height, INTRO_LAYER_RADIUS, TFT_BLACK);
    display->drawRoundRect(frame.x + 2, frame.y + 2, frame.width - 4, frame.height - 4, INTRO_LAYER_RADIUS - 2,
                           TFT_BLACK);
    int16_t x = frame.x + frame.width / 2;
    int16_t y = frame.y + frame.height / 2;
    display->setTextColor(TFT_BLACK, TFT_WHITE);
    display->setTextDatum(middle_center);
    display->setFont(INTRO_LAYER_FONT);
    display->drawString("Mia", x, y - 12);
    display->setFont(&fonts::Font2); // M5GFX built-in, proportional, 16 px line: a bit larger than Font0
    display->drawString("press to start", x, y + 16);
    display->setFont(&fonts::Font0); // the other layers draw with the default font
  }
  display->clearClipRect();
  display->endWrite(); // refreshes the panel, unless the caller has a startWrite open
}

IntroLayerRef intro_layer_init(IntroLayerOptions options) {
  GUARD_OPTIONS(options.device && options.frame.width && options.frame.height, "IntroLayer needs a device and a frame");
  ALLOC_REF(IntroLayerRef, intro_layer);
  intro_layer->device = options.device;
  intro_layer->frame = options.frame;
  return intro_layer;
}

void intro_layer_set_visible(IntroLayerRef intro_layer, bool visible) {
  if (!intro_layer || intro_layer->visible == visible) {
    return;
  }
  intro_layer->visible = visible;
}

void intro_layer_draw(IntroLayerRef intro_layer) {
  if (!intro_layer || intro_layer->visible == intro_layer->on_screen) {
    return;
  }
  prv_render(intro_layer);
  intro_layer->on_screen = intro_layer->visible;
}

void intro_layer_did_woke_up(IntroLayerRef intro_layer, DeviceWake wake) {
  if (!intro_layer) {
    return;
  }
}

void intro_layer_will_go_to_sleep(IntroLayerRef intro_layer, RunloopSleep reason) {
  if (!intro_layer) {
    return;
  }
}

void intro_layer_deinit(IntroLayerRef intro_layer) {
  if (!intro_layer) {
    return;
  }
  free(intro_layer);
}
