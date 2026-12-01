#include "menu_layer.h"
#include "../../base/util.h"

#define MENU_LAYER_HEIGHT 36 // px

struct MenuLayer {
  DeviceRef device;
  DeviceRect frame;
  bool needs_render; // not on screen yet: the next update draws it
};

static void prv_render(MenuLayerRef menu_layer) {
  M5GFX *display = device_get_display(menu_layer->device);
  DeviceRect frame = menu_layer->frame;
  display->startWrite();
  display->setClipRect(frame.x, frame.y, frame.width, frame.height);
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  display->drawFastHLine(frame.x, frame.y, frame.width, TFT_BLACK);
  display->setTextColor(TFT_BLACK, TFT_WHITE);
  display->setTextDatum(middle_center);
  display->drawString("menu", frame.x + frame.width / 2, frame.y + frame.height / 2);
  display->clearClipRect();
  display->endWrite(); // refreshes the panel
}

MenuLayerRef menu_layer_init(MenuLayerOptions options) {
  GUARD_OPTIONS(options.device, "MenuLayer needs a device");
  ALLOC_REF(MenuLayerRef, menu_layer);
  menu_layer->device = options.device;
  DeviceSize display = device_get_display_size(options.device);
  menu_layer->frame = DeviceRect{
      .x = 0, .y = (int16_t)(display.height - MENU_LAYER_HEIGHT), .width = display.width, .height = MENU_LAYER_HEIGHT};
  menu_layer->needs_render = true;
  return menu_layer;
}

DeviceRect menu_layer_get_frame(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return DeviceRect{};
  }
  return menu_layer->frame;
}

void menu_layer_update(MenuLayerRef menu_layer) {
  if (!menu_layer || !menu_layer->needs_render) {
    return;
  }
  prv_render(menu_layer);
  menu_layer->needs_render = false;
}

void menu_layer_deinit(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return;
  }
  free(menu_layer);
}
