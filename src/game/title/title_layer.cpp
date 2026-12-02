#include "title_layer.h"
#include "../../base/util.h"

#define TITLE_LAYER_DROP 8 // px below the frame's middle: nearer the cat, further from the top edge
#define TITLE_LAYER_FONT (&fonts::FreeMonoBold12pt7b) // M5GFX built-in, bold, monospaced, ~17 px capitals

struct TitleLayer {
  DeviceRef device;
  DeviceRect frame;
  const char *title;
};

TitleLayerRef title_layer_init(TitleLayerOptions options) {
  GUARD_OPTIONS(options.device && options.title && options.frame.width && options.frame.height,
                "TitleLayer needs a device, a title and a frame");
  ALLOC_REF(TitleLayerRef, title_layer);
  title_layer->device = options.device;
  title_layer->frame = options.frame;
  title_layer->title = options.title;
  return title_layer;
}

void title_layer_render(TitleLayerRef title_layer) {
  if (!title_layer) {
    return;
  }
  M5GFX *display = device_get_display(title_layer->device);
  DeviceRect frame = title_layer->frame;
  display->startWrite();
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  display->setTextColor(TFT_BLACK, TFT_WHITE);
  display->setTextDatum(middle_center);
  display->setFont(TITLE_LAYER_FONT);
  display->drawString(title_layer->title, frame.x + frame.width / 2, frame.y + frame.height / 2 + TITLE_LAYER_DROP);
  display->setFont(&fonts::Font0); // the other layers draw with the default font
  display->endWrite();             // refreshes the panel, unless the caller has a startWrite open
}

void title_layer_deinit(TitleLayerRef title_layer) {
  if (!title_layer) {
    return;
  }
  free(title_layer);
}
