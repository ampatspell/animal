#include "menu_layer.h"
#include "../../base/util.h"

#define MENU_LAYER_MARGIN 12 // px between the menu and the display's edges
#define MENU_LAYER_RADIUS 8  // px, corners of the border

struct MenuLayer {
  DeviceRef device;
  DeviceRect frame;
  bool visible;
  bool needs_render; // visible changed and the screen doesn't show it yet: the next update draws or clears
};

static void prv_render(MenuLayerRef menu_layer) {
  M5GFX *display = device_get_display(menu_layer->device);
  DeviceRect frame = menu_layer->frame;
  display->startWrite();
  display->setClipRect(frame.x, frame.y, frame.width, frame.height);
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  if (menu_layer->visible) {
    display->drawRoundRect(frame.x, frame.y, frame.width, frame.height, MENU_LAYER_RADIUS, TFT_BLACK);
    display->drawRoundRect(frame.x + 2, frame.y + 2, frame.width - 4, frame.height - 4, MENU_LAYER_RADIUS - 2,
                           TFT_BLACK);
    display->setTextColor(TFT_BLACK, TFT_WHITE);
    display->setTextDatum(middle_center);
    display->drawString("menu", frame.x + frame.width / 2, frame.y + frame.height / 2);
  }
  display->clearClipRect();
  display->endWrite(); // refreshes the panel
}

MenuLayerRef menu_layer_init(MenuLayerOptions options) {
  GUARD_OPTIONS(options.device, "MenuLayer needs a device");
  ALLOC_REF(MenuLayerRef, menu_layer);
  menu_layer->device = options.device;
  DeviceSize display = device_get_display_size(options.device);
  menu_layer->frame = DeviceRect{
      .x = MENU_LAYER_MARGIN,
      .y = MENU_LAYER_MARGIN,
      .width = (uint16_t)(display.width - 2 * MENU_LAYER_MARGIN),
      .height = (uint16_t)(display.height - 2 * MENU_LAYER_MARGIN),
  };
  return menu_layer;
}

DeviceRect menu_layer_get_frame(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return DeviceRect{};
  }
  return menu_layer->frame;
}

bool menu_layer_is_visible(MenuLayerRef menu_layer) {
  return menu_layer && menu_layer->visible;
}

void menu_layer_set_visible(MenuLayerRef menu_layer, bool visible) {
  if (!menu_layer || menu_layer->visible == visible) {
    return;
  }
  menu_layer->visible = visible;
  menu_layer->needs_render = !menu_layer->needs_render; // shown and hidden again before an update: nothing to do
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
