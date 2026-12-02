#pragma once

#include "../../../base/device.h"

typedef struct MenuItem *MenuItemRef; // opaque: struct is only defined in menu_item.cpp

// The item was chosen (dial pressed while it's highlighted); context is MenuItemOptions.context.
typedef void (*MenuItemSelectHandler)(MenuItemRef item, void *context);

// Whether the item can be selected right now; asked every time the menu opens. context is MenuItemOptions.context.
typedef bool (*MenuItemAvailableHandler)(MenuItemRef item, void *context);

typedef struct {
  const char *title;                     // drawn in the item; must not be NULL; not copied, must outlive the item
  MenuItemSelectHandler on_select;       // may be NULL: selecting does nothing
  MenuItemAvailableHandler is_available; // may be NULL: always available
  void *context;                         // handed to on_select and is_available
} MenuItemOptions;

// One row of the menu (menu_layer.h): a title, and what happens when it's selected. Draws only when the menu asks
// (menu_item_render). Returns NULL if title is NULL or allocation fails.
// Created by the menu (menu.h) and owned by the menu layer it's added to (menu_layer_add_item).
MenuItemRef menu_item_init(MenuItemOptions options);

// Its title; NULL for NULL.
const char *menu_item_get_title(MenuItemRef item);

// Whether it can be selected right now: asks is_available (true without one). false for NULL.
bool menu_item_is_available(MenuItemRef item);

// Calls on_select (if any). The handler may hide the menu, but not deinit the item. No-op for NULL.
void menu_item_select(MenuItemRef item);

// How an item is drawn (menu_item_render).
typedef enum {
  MENU_ITEM_STYLE_NORMAL,      // black on white
  MENU_ITEM_STYLE_HIGHLIGHTED, // white on a black rounded box
  MENU_ITEM_STYLE_FADED,       // black on white with every other pixel left out (a checkerboard): can't be selected
} MenuItemStyle;

// Draws the item into frame on display, inside the caller's startWrite/endWrite: the title centred, in bold (M5GFX's
// FreeSansBold9pt7b), in the given style. Clears frame first. No-op if item or display is NULL.
void menu_item_render(MenuItemRef item, M5GFX *display, DeviceRect frame, MenuItemStyle style);

void menu_item_deinit(MenuItemRef item);
