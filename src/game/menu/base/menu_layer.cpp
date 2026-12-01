#include "menu_layer.h"
#include "../../../base/util.h"

#define MENU_LAYER_RADIUS 8       // px, corners of the border
#define MENU_LAYER_PADDING 8      // px between the border and the items
#define MENU_LAYER_ITEM_HEIGHT 28 // px
#define MENU_LAYER_ITEM_SPACING 4 // px between items

struct MenuLayer {
  DeviceRef device;
  MenuLayerBackHandler on_back;
  void *context;
  DeviceRect frame;
  MenuItemRef items[MENU_LAYER_MAX_ITEMS]; // owned by the layer; the first item_count are set
  uint8_t item_count;
  uint8_t shown[MENU_LAYER_MAX_ITEMS]; // indexes into items of the ones in the menu now (menu_item_is_visible on open)
  uint8_t shown_count;
  uint8_t highlighted; // index into shown; < shown_count when there are any
  uint8_t first;       // index into shown of the top row (scrolled down when the highlight goes below the last row)
  uint8_t rows;        // rows that fit the frame
  bool visible;
  bool on_screen;    // what the screen shows: the menu (true) or what's under it
  bool needs_render; // the menu's contents changed: the next update redraws it if visible
};

static DeviceRect prv_item_frame(MenuLayerRef menu_layer, uint8_t index) {
  DeviceRect frame = menu_layer->frame;
  return DeviceRect{
      .x = (int16_t)(frame.x + MENU_LAYER_PADDING),
      .y = (int16_t)(frame.y + MENU_LAYER_PADDING + index * (MENU_LAYER_ITEM_HEIGHT + MENU_LAYER_ITEM_SPACING)),
      .width = (uint16_t)(frame.width - 2 * MENU_LAYER_PADDING),
      .height = MENU_LAYER_ITEM_HEIGHT,
  };
}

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
    for (uint8_t row = 0; row < menu_layer->rows && menu_layer->first + row < menu_layer->shown_count; row++) {
      uint8_t i = menu_layer->first + row;
      menu_item_render(menu_layer->items[menu_layer->shown[i]], display, prv_item_frame(menu_layer, row),
                       i == menu_layer->highlighted);
    }
  }
  display->clearClipRect();
  display->endWrite(); // refreshes the panel
}

MenuLayerRef menu_layer_init(MenuLayerOptions options) {
  GUARD_OPTIONS(options.device && options.frame.width && options.frame.height, "MenuLayer needs a device and a frame");
  ALLOC_REF(MenuLayerRef, menu_layer);
  menu_layer->device = options.device;
  menu_layer->on_back = options.on_back;
  menu_layer->context = options.context;
  menu_layer->frame = options.frame;
  int16_t space = options.frame.height - 2 * MENU_LAYER_PADDING + MENU_LAYER_ITEM_SPACING;
  menu_layer->rows = (uint8_t)MAX(1, space / (MENU_LAYER_ITEM_HEIGHT + MENU_LAYER_ITEM_SPACING));
  return menu_layer;
}

DeviceRect menu_layer_get_frame(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return DeviceRect{};
  }
  return menu_layer->frame;
}

bool menu_layer_add_item(MenuLayerRef menu_layer, MenuItemRef item) {
  if (!menu_layer || !item) {
    menu_item_deinit(item);
    return false;
  }
  if (menu_layer->item_count >= MENU_LAYER_MAX_ITEMS) {
    LOG_ERROR("MenuLayer is full (%d items), dropping \"%s\"", MENU_LAYER_MAX_ITEMS, menu_item_get_title(item));
    menu_item_deinit(item);
    return false;
  }
  menu_layer->items[menu_layer->item_count++] = item;
  menu_layer->needs_render = true;
  return true;
}

// Asks every item whether it's in the menu now and highlights the first one shown.
static void prv_pick_shown(MenuLayerRef menu_layer) {
  menu_layer->shown_count = 0;
  for (uint8_t i = 0; i < menu_layer->item_count; i++) {
    if (menu_item_is_visible(menu_layer->items[i])) {
      menu_layer->shown[menu_layer->shown_count++] = i;
    }
  }
  menu_layer->highlighted = 0;
  menu_layer->first = 0;
  menu_layer->needs_render = true;
}

void menu_layer_set_visible(MenuLayerRef menu_layer, bool visible) {
  if (!menu_layer || menu_layer->visible == visible) {
    return;
  }
  menu_layer->visible = visible;
  if (visible) {
    prv_pick_shown(menu_layer);
  }
}

// Moves the highlight step items down (negative: up), wrapping around; the next draw redraws.
static void prv_highlight(MenuLayerRef menu_layer, int8_t step) {
  if (menu_layer->shown_count == 0) {
    return;
  }
  uint8_t count = menu_layer->shown_count;
  uint8_t highlighted = (uint8_t)((menu_layer->highlighted + count + step) % count);
  if (highlighted == menu_layer->highlighted) {
    return;
  }
  menu_layer->highlighted = highlighted;
  if (highlighted < menu_layer->first) { // scrolled above the top row (or wrapped round to the first)
    menu_layer->first = highlighted;
  } else if (highlighted >= menu_layer->first + menu_layer->rows) { // below the last row (or wrapped to the last)
    menu_layer->first = highlighted - menu_layer->rows + 1;
  }
  menu_layer->needs_render = true;
}

// Selects the highlighted item (its on_select may hide the menu).
static void prv_select(MenuLayerRef menu_layer) {
  if (menu_layer->shown_count == 0) {
    return;
  }
  menu_item_select(menu_layer->items[menu_layer->shown[menu_layer->highlighted]]);
}

static void prv_handle_buttons(MenuLayerRef menu_layer) {
  const DeviceButtons *buttons = device_get_buttons(menu_layer->device);
  if (!menu_layer->visible) {
    return; // opening is up to its owner (menu_layer_set_visible)
  }
  if (buttons->up->wasPressed()) {
    prv_highlight(menu_layer, -1);
  }
  if (buttons->down->wasPressed()) {
    prv_highlight(menu_layer, 1);
  }
  if (buttons->press->wasPressed()) {
    prv_select(menu_layer); // may hide the menu
    return;
  }
  if (buttons->top->wasPressed() && menu_layer->on_back) {
    menu_layer->on_back(menu_layer->context);
  }
}

void menu_layer_update(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return;
  }
  prv_handle_buttons(menu_layer);
}

void menu_layer_draw(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return;
  }
  bool changed = menu_layer->visible != menu_layer->on_screen; // shown or hidden since the last draw
  bool stale = menu_layer->visible && menu_layer->needs_render;
  if (!changed && !stale) {
    return;
  }
  prv_render(menu_layer);
  menu_layer->on_screen = menu_layer->visible;
  menu_layer->needs_render = false;
}

void menu_layer_did_woke_up(MenuLayerRef menu_layer, DeviceWake wake) {
  if (!menu_layer) {
    return;
  }
}

void menu_layer_will_go_to_sleep(MenuLayerRef menu_layer, RunloopSleep reason) {
  if (!menu_layer) {
    return;
  }
}

void menu_layer_deinit(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return;
  }
  for (uint8_t i = 0; i < menu_layer->item_count; i++) {
    menu_item_deinit(menu_layer->items[i]);
  }
  free(menu_layer);
}
