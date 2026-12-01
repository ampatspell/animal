#include "menu_cell.h"
#include "../../../base/util.h"

#define MENU_CELL_RADIUS 6    // px, corners of the highlight
#define MENU_CELL_TEXT_SIZE 2 // the default 6 x 8 font at 2x: 12 x 16 px a character

struct MenuCell {
  const char *title;
  MenuCellSelectHandler on_select;
  void *context;
};

MenuCellRef menu_cell_init(MenuCellOptions options) {
  GUARD_OPTIONS(options.title, "MenuCell needs a title");
  ALLOC_REF(MenuCellRef, cell);
  cell->title = options.title;
  cell->on_select = options.on_select;
  cell->context = options.context;
  return cell;
}

const char *menu_cell_get_title(MenuCellRef cell) {
  if (!cell) {
    return NULL;
  }
  return cell->title;
}

void menu_cell_select(MenuCellRef cell) {
  if (!cell) {
    return;
  }
  if (cell->on_select) {
    cell->on_select(cell, cell->context);
  }
}

void menu_cell_render(MenuCellRef cell, M5GFX *display, DeviceRect frame, bool highlighted) {
  if (!cell || !display) {
    return;
  }
  uint16_t foreground = highlighted ? TFT_WHITE : TFT_BLACK;
  uint16_t background = highlighted ? TFT_BLACK : TFT_WHITE;
  display->fillRect(frame.x, frame.y, frame.width, frame.height, TFT_WHITE);
  if (highlighted) {
    display->fillRoundRect(frame.x, frame.y, frame.width, frame.height, MENU_CELL_RADIUS, TFT_BLACK);
  }
  display->setTextSize(MENU_CELL_TEXT_SIZE);
  display->setTextColor(foreground, background);
  display->setTextDatum(middle_center);
  display->drawString(cell->title, frame.x + frame.width / 2, frame.y + frame.height / 2);
  display->setTextSize(1); // the other layers draw at 1x
}

void menu_cell_deinit(MenuCellRef cell) {
  if (!cell) {
    return;
  }
  free(cell);
}
