#include "menu_item.h"
#include "../../../base/util.h"

#define MENU_ITEM_RADIUS 6                         // px, corners of the highlight
#define MENU_ITEM_FONT (&fonts::FreeSansBold9pt7b) // M5GFX built-in, bold, proportional, ~13 px capitals

struct MenuItem {
  const char *title;
  MenuItemSelectHandler on_select;
  MenuItemAvailableHandler is_available;
  void *context;
};

MenuItemRef menu_item_init(MenuItemOptions options) {
  GUARD_OPTIONS(options.title, "MenuItem needs a title");
  ALLOC_REF(MenuItemRef, item);
  item->title = options.title;
  item->on_select = options.on_select;
  item->is_available = options.is_available;
  item->context = options.context;
  return item;
}

const char *menu_item_get_title(MenuItemRef item) {
  if (!item) {
    return NULL;
  }
  return item->title;
}

bool menu_item_is_available(MenuItemRef item) {
  if (!item) {
    return false;
  }
  return !item->is_available || item->is_available(item, item->context);
}

void menu_item_select(MenuItemRef item) {
  if (!item) {
    return;
  }
  if (item->on_select) {
    item->on_select(item, item->context);
  }
}

// Whitens every other pixel of frame, in a checkerboard: what's drawn there looks grey on the 1-bit screen.
static void prv_fade(M5GFX *display, DeviceRect frame) {
  for (int16_t y = frame.y; y < frame.y + frame.height; y++) {
    for (int16_t x = frame.x + ((frame.x + y) & 1); x < frame.x + frame.width; x += 2) {
      display->drawPixel(x, y, TFT_WHITE);
    }
  }
}

void menu_item_render(MenuItemRef item, M5GFX *display, DeviceRect frame, MenuItemStyle style) {
  if (!item || !display) {
    return;
  }
  bool highlighted = style == MENU_ITEM_STYLE_HIGHLIGHTED;
  uint16_t foreground = highlighted ? TFT_WHITE : TFT_BLACK;
  uint16_t background = highlighted ? TFT_BLACK : TFT_WHITE;
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  if (highlighted) {
    display->fillRoundRect(frame.x, frame.y, frame.width, frame.height, MENU_ITEM_RADIUS, TFT_BLACK);
  }
  display->setFont(MENU_ITEM_FONT);
  display->setTextColor(foreground, background);
  display->setTextDatum(middle_center);
  display->drawString(item->title, frame.x + frame.width / 2, frame.y + frame.height / 2);
  if (style == MENU_ITEM_STYLE_FADED) {
    prv_fade(display, frame);
  }
  display->setFont(&fonts::Font0); // the other layers draw with the default font
}

void menu_item_deinit(MenuItemRef item) {
  if (!item) {
    return;
  }
  free(item);
}
