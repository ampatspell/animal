#pragma once

#include "../../../base/device.h"
#include "../../cat/base/cat_property.h"

typedef struct StatsItem *StatsItemRef; // opaque: struct is only defined in stats_item.cpp

typedef struct {
  const char *title;       // drawn above the bar; must not be NULL; not copied, must outlive the item
  CatPropertyRef property; // whose level it shows; must not be NULL; read only while drawing
} StatsItemOptions;

// One of the cat's levels (cat_property.h) in the stats (stats_layer.h): the title and the level as a number on top,
// a bar below it filled in proportion to the level (empty at 0, full at CAT_PROPERTY_MAX_LEVEL). Draws only when the
// stats layer asks (stats_item_render). Returns NULL if title or property is NULL or allocation fails.
StatsItemRef stats_item_init(StatsItemOptions options);

// The level changed since the last stats_item_render (or it was never drawn). false for NULL.
bool stats_item_is_stale(StatsItemRef item);

// Draws the item into frame on display, inside the caller's startWrite/endWrite, and remembers the level it drew.
// Clears frame first. No-op if item or display is NULL.
void stats_item_render(StatsItemRef item, M5GFX *display, DeviceRect frame);

void stats_item_deinit(StatsItemRef item);
