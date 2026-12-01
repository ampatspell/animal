#pragma once

#include "../../base/device.h"

typedef struct MenuLayer *MenuLayerRef; // opaque: struct is only defined in menu_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
} MenuLayerOptions;

// The game's menu: a box over most of the display (all but a 12 px margin), drawn on top of the other layers while
// it's visible. Starts hidden. Contents not decided yet: for now it draws a placeholder, a double border and the label
// "menu", and reads no buttons. Only menu_layer_update draws (one partial refresh, in the display's current EPD mode),
// only inside its frame. It doesn't keep what was under it: on hiding it clears its frame to white, and whoever drew
// there redraws (the game marks its other layers dirty and doesn't update them while the menu is visible). Returns NULL
// if device is NULL or allocation fails.
MenuLayerRef menu_layer_init(MenuLayerOptions options);

// The area it draws in, px. All 0 for NULL.
DeviceRect menu_layer_get_frame(MenuLayerRef menu_layer);

// Shown or hidden; false for NULL.
bool menu_layer_is_visible(MenuLayerRef menu_layer);

// Shows the menu (the next update draws it) or hides it (the next update clears its frame). No-op if unchanged, and
// for NULL.
void menu_layer_set_visible(MenuLayerRef menu_layer, bool visible);

// Call on every loop while awake, before the layers under it: draws the menu if it was just shown, clears its frame
// if it was just hidden, otherwise draws nothing. No-op for NULL.
void menu_layer_update(MenuLayerRef menu_layer);

void menu_layer_deinit(MenuLayerRef menu_layer);
