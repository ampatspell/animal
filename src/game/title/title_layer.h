#pragma once

#include "../../base/device.h"

typedef struct TitleLayer *TitleLayerRef; // opaque: struct is only defined in title_layer.cpp

typedef struct {
  DeviceRef device;  // draws on its display; must not be NULL and must outlive the layer
  DeviceRect frame;  // where it draws, px (the game places it: the strip the stats take at the top); must not be empty
  const char *title; // drawn centred in the frame; must not be NULL; not copied, must outlive the layer
} TitleLayerOptions;

// A title (her name) across the top of the display, only on the picture left on the e-ink while the board sleeps:
// nothing draws it in the game loop, the game calls title_layer_render inside the full refresh before an idle sleep.
// title_layer_init draws nothing. Returns NULL if device or title is NULL, frame is empty or allocation fails.
TitleLayerRef title_layer_init(TitleLayerOptions options);

// Draws the title in its frame right away (white behind it), in FreeMono bold 12 pt, inside the caller's
// startWrite/endWrite (or as a partial refresh of its own). No-op for NULL.
void title_layer_render(TitleLayerRef title_layer);

void title_layer_deinit(TitleLayerRef title_layer);
