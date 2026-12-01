#pragma once

#include "../../../base/device.h"

typedef struct MenuCell *MenuCellRef; // opaque: struct is only defined in menu_cell.cpp

// The cell was chosen (dial pressed while it's highlighted); context is MenuCellOptions.context.
typedef void (*MenuCellSelectHandler)(MenuCellRef cell, void *context);

typedef struct {
  const char *title;               // drawn in the cell; must not be NULL; not copied, must outlive the cell
  MenuCellSelectHandler on_select; // may be NULL: selecting does nothing
  void *context;                   // handed to on_select
} MenuCellOptions;

// One row of the menu (menu_layer.h): a title, and what happens when it's selected. Draws only when the menu asks
// (menu_cell_render). Returns NULL if title is NULL or allocation fails.
MenuCellRef menu_cell_init(MenuCellOptions options);

// Its title; NULL for NULL.
const char *menu_cell_get_title(MenuCellRef cell);

// Calls on_select (if any). The handler may hide the menu, but not deinit the cell. No-op for NULL.
void menu_cell_select(MenuCellRef cell);

// Draws the cell into frame on display, inside the caller's startWrite/endWrite: the title centred, black on white,
// or white on a black rounded box when highlighted, in bold (M5GFX's FreeSansBold9pt7b). Clears frame first. No-op if
// cell or display is NULL.
void menu_cell_render(MenuCellRef cell, M5GFX *display, DeviceRect frame, bool highlighted);

void menu_cell_deinit(MenuCellRef cell);
