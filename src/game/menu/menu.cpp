#include "menu.h"
#include "../../base/util.h"
#include "base/menu_layer.h"

#define MENU_MARGIN 12 // px between the menu and the display's edges

// Each action's item title, in MenuAction order (which is also the menu's order).
static const char *const s_titles[MENU_ACTION_COUNT] = {
    "wake her up",   // MENU_ACTION_WAKE_UP
    "feed",          // MENU_ACTION_FEED
    "give water",    // MENU_ACTION_WATER
    "play with her", // MENU_ACTION_PLAY
    "pet her",       // MENU_ACTION_PET
    "clean up",      // MENU_ACTION_CLEAN
    "reset all",     // MENU_ACTION_RESET
};

// What an action's item hands back to the menu.
typedef struct {
  MenuRef menu;
  MenuAction action;
} MenuEntry;

struct Menu {
  DeviceRef device;        // reads its dial press to open
  MenuLayerRef menu_layer; // owned by the menu
  bool visible;            // shown
  MenuHandlers handlers;
  void *context;
  MenuEntry entries[MENU_ACTION_COUNT]; // the context of each action's item
};

static void prv_set_visible(MenuRef menu, bool visible) {
  menu->visible = visible;
  menu_layer_set_visible(menu->menu_layer, visible);
}

static void prv_hide(MenuRef menu) {
  prv_set_visible(menu, false);
  if (menu->handlers.did_hide) {
    menu->handlers.did_hide(menu->context);
  }
}

// From the layer: the top button closes the menu.
static void prv_on_back(void *context) {
  MenuRef menu = (MenuRef)context;
  prv_hide(menu);
}

// From the "close menu" item.
static void prv_did_select_close(MenuItemRef item, void *context) {
  MenuRef menu = (MenuRef)context;
  prv_hide(menu);
}

// From an action's item.
static void prv_did_select(MenuItemRef item, void *context) {
  MenuEntry *entry = (MenuEntry *)context;
  MenuRef menu = entry->menu;
  if (menu->handlers.did_select) {
    menu->handlers.did_select(entry->action, menu->context);
  }
  prv_hide(menu);
}

// From an action's item, as the menu opens.
static bool prv_is_available(MenuItemRef item, void *context) {
  MenuEntry *entry = (MenuEntry *)context;
  MenuRef menu = entry->menu;
  return !menu->handlers.can_select || menu->handlers.can_select(entry->action, menu->context);
}

MenuRef menu_init(MenuOptions options) {
  GUARD_OPTIONS(options.device, "Menu needs a device");
  ALLOC_REF(MenuRef, menu);
  menu->device = options.device;
  menu->handlers = options.handlers;
  menu->context = options.context;

  DeviceSize display = device_get_display_size(options.device);
  menu->menu_layer = menu_layer_init(MenuLayerOptions{
      .device = options.device,
      .frame =
          DeviceRect{
              .x = MENU_MARGIN,
              .y = MENU_MARGIN,
              .width = (uint16_t)(display.width - 2 * MENU_MARGIN),
              .height = (uint16_t)(display.height - 2 * MENU_MARGIN),
          },
      .on_back = prv_on_back,
      .context = menu,
  });
  GUARD_INIT(menu->menu_layer, menu_deinit, menu);

  for (uint8_t i = 0; i < MENU_ACTION_COUNT; i++) {
    menu->entries[i] = MenuEntry{.menu = menu, .action = (MenuAction)i};
    MenuItemRef item = menu_item_init(MenuItemOptions{
        .title = s_titles[i],
        .on_select = prv_did_select,
        .is_available = prv_is_available,
        .context = &menu->entries[i],
    });
    GUARD_INIT(menu_layer_add_item(menu->menu_layer, item), menu_deinit, menu);
  }

  MenuItemRef close = menu_item_init(MenuItemOptions{
      .title = "close menu",
      .on_select = prv_did_select_close,
      .context = menu,
  });
  GUARD_INIT(menu_layer_add_item(menu->menu_layer, close), menu_deinit, menu);

  return menu;
}

bool menu_is_visible(MenuRef menu) {
  return menu && menu->visible;
}

void menu_update(MenuRef menu) {
  if (!menu) {
    return;
  }
  if (!menu->visible) {
    const DeviceButtons *buttons = device_get_buttons(menu->device);
    if (buttons->press->wasPressed() || buttons->up->wasPressed() || buttons->down->wasPressed()) {
      prv_set_visible(menu, true); // opens; this press or roll doesn't also select or move (the layer reads the next)
    }
    return;
  }
  menu_layer_update(menu->menu_layer); // reads the dial and the top button
}

void menu_draw(MenuRef menu) {
  if (!menu) {
    return;
  }
  menu_layer_draw(menu->menu_layer);
}

void menu_device_did_woke_up(MenuRef menu, DeviceWake wake) {
  if (!menu) {
    return;
  }
  menu_layer_did_woke_up(menu->menu_layer, wake);
}

void menu_device_will_go_to_sleep(MenuRef menu, RunloopSleep reason) {
  if (!menu) {
    return;
  }
  menu_layer_will_go_to_sleep(menu->menu_layer, reason);
}

void menu_deinit(MenuRef menu) {
  if (!menu) {
    return;
  }
  menu_layer_deinit(menu->menu_layer);
  free(menu);
}
