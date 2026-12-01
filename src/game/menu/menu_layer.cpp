#include "menu_layer.h"
#include "../../base/util.h"

#define MENU_LAYER_MARGIN 12      // px between the menu and the display's edges
#define MENU_LAYER_RADIUS 8       // px, corners of the border
#define MENU_LAYER_PADDING 8      // px between the border and the cells
#define MENU_LAYER_CELL_HEIGHT 28 // px
#define MENU_LAYER_CELL_SPACING 4 // px between cells

struct MenuLayer {
  DeviceRef device;
  DeviceRect frame;
  MenuCellRef cells[MENU_LAYER_MAX_CELLS]; // owned by the layer; the first cell_count are set
  uint8_t cell_count;
  uint8_t highlighted; // index into cells; < cell_count when there are any
  bool visible;
  bool on_screen;    // what the screen shows: the menu (true) or what's under it
  bool needs_render; // the menu's contents changed: the next update redraws it if visible
};

static DeviceRect prv_cell_frame(MenuLayerRef menu_layer, uint8_t index) {
  DeviceRect frame = menu_layer->frame;
  return DeviceRect{
      .x = (int16_t)(frame.x + MENU_LAYER_PADDING),
      .y = (int16_t)(frame.y + MENU_LAYER_PADDING + index * (MENU_LAYER_CELL_HEIGHT + MENU_LAYER_CELL_SPACING)),
      .width = (uint16_t)(frame.width - 2 * MENU_LAYER_PADDING),
      .height = MENU_LAYER_CELL_HEIGHT,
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
    for (uint8_t i = 0; i < menu_layer->cell_count; i++) {
      menu_cell_render(menu_layer->cells[i], display, prv_cell_frame(menu_layer, i), i == menu_layer->highlighted);
    }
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

bool menu_layer_add_cell(MenuLayerRef menu_layer, MenuCellRef cell) {
  if (!menu_layer || !cell) {
    menu_cell_deinit(cell);
    return false;
  }
  if (menu_layer->cell_count >= MENU_LAYER_MAX_CELLS) {
    LOG_ERROR("MenuLayer is full (%d cells), dropping \"%s\"", MENU_LAYER_MAX_CELLS, menu_cell_get_title(cell));
    menu_cell_deinit(cell);
    return false;
  }
  menu_layer->cells[menu_layer->cell_count++] = cell;
  menu_layer->needs_render = true;
  return true;
}

bool menu_layer_is_visible(MenuLayerRef menu_layer) {
  return menu_layer && menu_layer->visible;
}

void menu_layer_set_visible(MenuLayerRef menu_layer, bool visible) {
  if (!menu_layer || menu_layer->visible == visible) {
    return;
  }
  menu_layer->visible = visible;
}

// Moves the highlight step cells down (negative: up), wrapping around; the next update redraws.
static void prv_highlight(MenuLayerRef menu_layer, int8_t step) {
  if (menu_layer->cell_count == 0) {
    return;
  }
  uint8_t count = menu_layer->cell_count;
  uint8_t highlighted = (uint8_t)((menu_layer->highlighted + count + step) % count);
  if (highlighted == menu_layer->highlighted) {
    return;
  }
  menu_layer->highlighted = highlighted;
  menu_layer->needs_render = true;
}

// Selects the highlighted cell (its on_select may hide the menu).
static void prv_select(MenuLayerRef menu_layer) {
  if (menu_layer->cell_count == 0) {
    return;
  }
  menu_cell_select(menu_layer->cells[menu_layer->highlighted]);
}

static void prv_handle_buttons(MenuLayerRef menu_layer) {
  const DeviceButtons *buttons = device_get_buttons(menu_layer->device);
  if (!menu_layer->visible) {
    if (buttons->press->wasPressed()) {
      menu_layer_set_visible(menu_layer, true);
    }
    return; // the press that showed the menu doesn't select too
  }
  if (buttons->up->wasPressed()) {
    prv_highlight(menu_layer, -1);
  }
  if (buttons->down->wasPressed()) {
    prv_highlight(menu_layer, 1);
  }
  if (buttons->press->wasPressed()) {
    prv_select(menu_layer);
  }
}

void menu_layer_update(MenuLayerRef menu_layer) {
  if (!menu_layer) {
    return;
  }
  prv_handle_buttons(menu_layer);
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
  for (uint8_t i = 0; i < menu_layer->cell_count; i++) {
    menu_cell_deinit(menu_layer->cells[i]);
  }
  free(menu_layer);
}
