#pragma once

#include "../../base/device.h"

typedef struct CatLayer *CatLayerRef; // opaque: struct is only defined in cat_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display and reads its dial; must not be NULL and must outlive the layer
} CatLayerOptions;

// The pet, in a strip across the middle of the display as tall as the cat (36-164 px on the CoreInk). Owns the cat
// (cat.h), drawn at 2x (128 x 128 px) centred in the strip, and for now the demo (cat_demo.h), which plays every
// animation with it and reads the dial. The cat covers only its own square: what's left of the strip beside it isn't
// drawn. cat_layer_init draws nothing; cat_layer_update draws. Create only one (the demo is shared). Returns NULL if
// device is NULL or allocation fails.
CatLayerRef cat_layer_init(CatLayerOptions options);

// The strip it draws in, px. All 0 for NULL.
DeviceRect cat_layer_get_frame(CatLayerRef cat_layer);

// Call on every loop while awake, after the buttons were read: runs the demo, which draws when the frame changes.
// No-op for NULL.
void cat_layer_update(CatLayerRef cat_layer);

void cat_layer_deinit(CatLayerRef cat_layer);
