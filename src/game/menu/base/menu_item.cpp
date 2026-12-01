#include "menu_item.h"
#include "../../../base/util.h"

#define MENU_ITEM_RADIUS 6                         // px, corners of the highlight
#define MENU_ITEM_FONT (&fonts::FreeSansBold9pt7b) // M5GFX built-in, bold, proportional, ~13 px capitals

struct MenuItem {
  const char *title;
  MenuItemSelectHandler on_select;
  MenuItemVisibleHandler is_visible;
  void *context;
};

MenuItemRef menu_item_init(MenuItemOptions options) {
  GUARD_OPTIONS(options.title, "MenuItem needs a title");
  ALLOC_REF(MenuItemRef, item);
  item->title = options.title;
  item->on_select = options.on_select;
  item->is_visible = options.is_visible;
  item->context = options.context;
  return item;
}

const char *menu_item_get_title(MenuItemRef item) {
  if (!item) {
    return NULL;
  }
  return item->title;
}

bool menu_item_is_visible(MenuItemRef item) {
  if (!item) {
    return false;
  }
  return !item->is_visible || item->is_visible(item, item->context);
}

void menu_item_select(MenuItemRef item) {
  if (!item) {
    return;
  }
  if (item->on_select) {
    item->on_select(item, item->context);
  }
}

void menu_item_render(MenuItemRef item, M5GFX *display, DeviceRect frame, bool highlighted) {
  if (!item || !display) {
    return;
  }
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
  display->setFont(&fonts::Font0); // the other layers draw with the default font
}

void menu_item_deinit(MenuItemRef item) {
  if (!item) {
    return;
  }
  free(item);
}
