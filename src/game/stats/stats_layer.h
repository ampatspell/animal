#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"

typedef struct StatsLayer *StatsLayerRef; // opaque: struct is only defined in stats_layer.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the layer
  DeviceRect frame; // where it draws, px; must not be empty
} StatsLayerOptions;

// The pet's stats, in options.frame (the stats place it: a 36 px strip across the top of the display). Contents not
// decided yet: for now it draws a placeholder, the label "stats" and a line along its bottom edge. stats_layer_init
// draws nothing; the first stats_layer_draw draws (one partial refresh, in the display's current EPD mode). Draws
// only inside its frame. Returns NULL if device is NULL, frame is empty or allocation fails.
StatsLayerRef stats_layer_init(StatsLayerOptions options);

// The area it draws in, px. All 0 for NULL.
DeviceRect stats_layer_get_frame(StatsLayerRef stats_layer);

// Call on every loop while awake and not covered by the menu: draws the layer if it isn't on screen yet. No-op for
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
