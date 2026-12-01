#include "menu.h"
#include "../../base/util.h"
#include "base/menu_layer.h"

#define MENU_MARGIN 12 // px between the menu and the display's edges

struct Menu {
  MenuLayerRef menu_layer; // owned by the menu
  MenuHandlers handlers;
  void *context;
};

static void prv_hide(MenuRef menu) {
  menu_layer_set_visible(menu->menu_layer, false);
  if (menu->handlers.did_hide) {
    menu->handlers.did_hide(menu->context);
  }
}

// From the "close menu" item.
static void prv_did_select_close(MenuItemRef item, void *context) {
  prv_hide((MenuRef)context);
}

// From the "wake up" item.
static void prv_did_select_wake_up(MenuItemRef item, void *context) {
  MenuRef menu = (MenuRef)context;
  if (menu->handlers.did_select_wake_up) {
    menu->handlers.did_select_wake_up(menu->context);
  }
  prv_hide(menu);
}

// From the "wake up" item, as the menu opens: only there while she's asleep.
static bool prv_wake_up_is_visible(MenuItemRef item, void *context) {
  MenuRef menu = (MenuRef)context;
  return !menu->handlers.can_wake_up || menu->handlers.can_wake_up(menu->context);
}

// From the "reset" item.
static void prv_did_select_reset(MenuItemRef item, void *context) {
  MenuRef menu = (MenuRef)context;
  if (menu->handlers.did_select_reset) {
    menu->handlers.did_select_reset(menu->context);
  }
  prv_hide(menu);
}

MenuRef menu_init(MenuOptions options) {
  GUARD_OPTIONS(options.device, "Menu needs a device");
  ALLOC_REF(MenuRef, menu);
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
  });
  GUARD_INIT(menu->menu_layer, menu_deinit, menu);

  MenuItemRef wake_up = menu_item_init(MenuItemOptions{
      .title = "wake her up",
      .on_select = prv_did_select_wake_up,
      .is_visible = prv_wake_up_is_visible,
      .context = menu,
  });
  GUARD_INIT(menu_layer_add_item(menu->menu_layer, wake_up), menu_deinit, menu);

  MenuItemRef reset = menu_item_init(MenuItemOptions{
      .title = "reset all",
      .on_select = prv_did_select_reset,
      .context = menu,
  });
  GUARD_INIT(menu_layer_add_item(menu->menu_layer, reset), menu_deinit, menu);

  MenuItemRef close = menu_item_init(MenuItemOptions{
      .title = "close menu",
      .on_select = prv_did_select_close,
      .context = menu,
  });
  GUARD_INIT(menu_layer_add_item(menu->menu_layer, close), menu_deinit, menu);

  return menu;
}

bool menu_is_visible(MenuRef menu) {
  return menu && menu_layer_is_visible(menu->menu_layer);
}

void menu_update(MenuRef menu) {
  if (!menu) {
    return;
  }
  menu_layer_update(menu->menu_layer); // reads the dial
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
