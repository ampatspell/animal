#pragma once

#include "../../../base/device.h"
#include "../../../base/runloop.h"
#include "stats_item.h"

typedef struct StatsLayer *StatsLayerRef; // opaque: struct is only defined in stats_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
  DeviceRect frame; // where it draws, px; must not be empty
} StatsLayerOptions;

// Most stats a layer holds (stats_layer_add_item).
#define STATS_LAYER_MAX_ITEMS 4

// The pet's stats, in options.frame (the stats place it: a 36 px strip across the top of the display): its items
// (stats_item.h) side by side in equal widths, and a line along its bottom edge. Starts with no items. stats_layer_init
// draws nothing; the first stats_layer_draw draws (one partial refresh, in the display's current EPD mode). Draws only
// inside its frame. Returns NULL if device is NULL, frame is empty or allocation fails.
StatsLayerRef stats_layer_init(StatsLayerOptions options);

// The area it draws in, px. All 0 for NULL.
DeviceRect stats_layer_get_frame(StatsLayerRef stats_layer);

// Adds item to the right of the others; the layer owns it from now on and deinits it with itself, and the next draw
// draws it. Returns false (and deinits item) if the layer already has STATS_LAYER_MAX_ITEMS, and for a NULL
// stats_layer or item.
bool stats_layer_add_item(StatsLayerRef stats_layer, StatsItemRef item);

// Call on every loop while awake and not covered by the menu: draws the layer if it isn't on screen yet or a item's
// level changed. No-op for
// NULL.
void stats_layer_draw(StatsLayerRef stats_layer);

// The layer has to be drawn again (something drew over it): the next stats_layer_draw draws it. No-op for NULL.
void stats_layer_mark_dirty(StatsLayerRef stats_layer);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up. Nothing to do yet. No-op for NULL.
void stats_layer_did_woke_up(StatsLayerRef stats_layer, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep. Nothing to do yet.
// No-op for NULL.
void stats_layer_will_go_to_sleep(StatsLayerRef stats_layer, RunloopSleep reason);

void stats_layer_deinit(StatsLayerRef stats_layer);
