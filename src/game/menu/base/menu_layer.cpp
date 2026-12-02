#include "menu_layer.h"
#include "../../../base/util.h"

#define MENU_LAYER_RADIUS 8          // px, corners of the border
#define MENU_LAYER_PADDING 8         // px between the border and the items
#define MENU_LAYER_ITEM_HEIGHT 28    // px
#define MENU_LAYER_ITEM_SPACING 4    // px between items
#define MENU_LAYER_SCROLLBAR_WIDTH 4 // px, at the right edge when the items scroll
#define MENU_LAYER_SCROLLBAR_GAP 4   // px between the items and the scrollbar
#define MENU_LAYER_SCROLLBAR_MIN 8   // px, shortest the thumb gets

struct MenuLayer {
  DeviceRef device;
  MenuLayerBackHandler on_back;
  void *context;
  DeviceRect frame;
  MenuItemRef items[MENU_LAYER_MAX_ITEMS]; // owned by the layer; the first item_count are set
  uint8_t item_count;
  bool available[MENU_LAYER_MAX_ITEMS]; // per item: can be selected (menu_item_is_available on open); if not, faded
  uint8_t highlighted;                  // index into items; an available one, if there are any
  uint8_t first;                        // index into items of the top row (scrolled to keep the highlight in view)
  uint8_t rows;                         // rows that fit the frame
  bool visible;
  bool on_screen;    // what the screen shows: the menu (true) or what's under it
  bool needs_render; // the menu's contents changed: the next update redraws it if visible
};

// There are more items than fit: they scroll, and the scrollbar is drawn.
static bool prv_is_scrollable(MenuLayerRef menu_layer) {
  return menu_layer->item_count > menu_layer->rows;
}

// The row's frame; narrower when there's a scrollbar beside the rows.
static DeviceRect prv_item_frame(MenuLayerRef menu_layer, uint8_t row) {
  DeviceRect frame = menu_layer->frame;
  int16_t scrollbar = prv_is_scrollable(menu_layer) ? MENU_LAYER_SCROLLBAR_WIDTH + MENU_LAYER_SCROLLBAR_GAP : 0;
  return DeviceRect{
      .x = (int16_t)(frame.x + MENU_LAYER_PADDING),
      .y = (int16_t)(frame.y + MENU_LAYER_PADDING + row * (MENU_LAYER_ITEM_HEIGHT + MENU_LAYER_ITEM_SPACING)),
      .width = (uint16_t)(frame.width - 2 * MENU_LAYER_PADDING - scrollbar),
      .height = MENU_LAYER_ITEM_HEIGHT,
  };
}

// The scrollbar right of the rows, as tall as them: a thin track and a thumb whose length is the share of the items
// that fit and whose position is how far the list is scrolled.
static void prv_render_scrollbar(MenuLayerRef menu_layer, M5GFX *display) {
  DeviceRect frame = menu_layer->frame;
  int16_t x = frame.x + frame.width - MENU_LAYER_PADDING - MENU_LAYER_SCROLLBAR_WIDTH;
  int16_t y = frame.y + MENU_LAYER_PADDING;
  int16_t height = menu_layer->rows * (MENU_LAYER_ITEM_HEIGHT + MENU_LAYER_ITEM_SPACING) - MENU_LAYER_ITEM_SPACING;
  display->drawFastVLine(x + MENU_LAYER_SCROLLBAR_WIDTH / 2, y, height, TFT_BLACK);
  int16_t thumb = MAX(MENU_LAYER_SCROLLBAR_MIN, height * menu_layer->rows / menu_layer->item_count);
  int16_t scrolls = menu_layer->item_count - menu_layer->rows; // > 0 when scrollable
  int16_t top = y + (height - thumb) * menu_layer->first / scrolls;
  display->fillRoundRect(x, top, MENU_LAYER_SCROLLBAR_WIDTH, thumb, MENU_LAYER_SCROLLBAR_WIDTH / 2, TFT_BLACK);
}

// Items that can't be selected are faded; of the others, the highlighted one stands out.
static MenuItemStyle prv_item_style(MenuLayerRef menu_layer, uint8_t index) {
  if (!menu_layer->available[index]) {
    return MENU_ITEM_STYLE_FADED;
  }
  return index == menu_layer->highlighted ? MENU_ITEM_STYLE_HIGHLIGHTED : MENU_ITEM_STYLE_NORMAL;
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
    for (uint8_t row = 0; row < menu_layer->rows && menu_layer->first + row < menu_layer->item_count; row++) {
      uint8_t i = menu_layer->first + row;
      menu_item_render(menu_layer->items[i], display, prv_item_frame(menu_layer, row), prv_item_style(menu_layer, i));
    }
    if (prv_is_scrollable(menu_layer)) {
      prv_render_scrollbar(menu_layer, display);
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

// Scrolls just enough to have the highlighted item in view, with any unavailable items right above it when scrolling up
// (the highlight skips them, so they'd never scroll into view at the top of the list).
static void prv_scroll_to_highlighted(MenuLayerRef menu_layer) {
  uint8_t highlighted = menu_layer->highlighted;
  uint8_t top = highlighted;
  while (top > 0 && !menu_layer->available[top - 1]) {
    top--;
  }
  if (top < menu_layer->first) {
    menu_layer->first = top;
  }
  if (highlighted >= menu_layer->first + menu_layer->rows) { // below the last row
    menu_layer->first = highlighted - menu_layer->rows + 1;
  }
}

// Asks every item whether it can be selected now and highlights the first one that can.
static void prv_pick_available(MenuLayerRef menu_layer) {
  menu_layer->highlighted = 0;
  menu_layer->first = 0;
  bool found = false;
  for (uint8_t i = 0; i < menu_layer->item_count; i++) {
    menu_layer->available[i] = menu_item_is_available(menu_layer->items[i]);
    if (menu_layer->available[i] && !found) {
      menu_layer->highlighted = i;
      found = true;
    }
  }
  prv_scroll_to_highlighted(menu_layer);
  menu_layer->needs_render = true;
}

void menu_layer_set_visible(MenuLayerRef menu_layer, bool visible) {
  if (!menu_layer || menu_layer->visible == visible) {
    return;
  }
  menu_layer->visible = visible;
  if (visible) {
    prv_pick_available(menu_layer);
  }
}

// Moves the highlight to the next available item down (step 1) or up (-1), wrapping around; the next draw redraws.
static void prv_highlight(MenuLayerRef menu_layer, int8_t step) {
  uint8_t count = menu_layer->item_count;
  uint8_t highlighted = menu_layer->highlighted;
  for (uint8_t i = 0; i < count; i++) { // at most once around, back to where it was
    highlighted = (uint8_t)((highlighted + count + step) % count);
    if (menu_layer->available[highlighted]) {
      break;
    }
  }
  if (highlighted == menu_layer->highlighted) {
    return;
  }
  menu_layer->highlighted = highlighted;
  prv_scroll_to_highlighted(menu_layer);
  menu_layer->needs_render = true;
}

// Selects the highlighted item (its on_select may hide the menu).
static void prv_select(MenuLayerRef menu_layer) {
  if (menu_layer->item_count == 0 || !menu_layer->available[menu_layer->highlighted]) {
    return;
  }
  menu_item_select(menu_layer->items[menu_layer->highlighted]);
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
