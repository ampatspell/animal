#pragma once

#include "../../base/device.h"

typedef struct MenuLayer *MenuLayerRef; // opaque: struct is only defined in menu_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
} MenuLayerOptions;

// The game's menu, in a 36 px strip across the bottom of the display. Contents not decided yet: for now it draws
// a placeholder, a line along its top edge and the label "menu", and reads no buttons. menu_layer_init draws nothing;
// the first menu_layer_update draws (one partial refresh, in the display's current EPD mode). Draws only inside
// its frame. Returns NULL if device is NULL or allocation fails.
MenuLayerRef menu_layer_init(MenuLayerOptions options);

// The area it draws in, px. All 0 for NULL.
DeviceRect menu_layer_get_frame(MenuLayerRef menu_layer);

// Call on every loop while awake: draws the layer if it isn't on screen yet. No-op for NULL.
void menu_layer_update(MenuLayerRef menu_layer);

void menu_layer_deinit(MenuLayerRef menu_layer);
