#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"
#include "../cat/base/cat_property.h"
#include "base/stats_icon.h"

typedef struct Stats *StatsRef; // opaque: struct is only defined in stats.cpp

typedef struct {
  DeviceRef device; // draws on its display; must not be NULL and must outlive the stats
} StatsOptions;

// The pet's stats. Owns the stats layer (stats_layer.h) and places it: a 36 px strip across the top of the display.
// stats_init draws nothing; stats_draw draws. Returns NULL if device is NULL or allocation fails.
// Owned by the game (game.h).
StatsRef stats_init(StatsOptions options);

// Height of the strip its layer takes across the top of the display, px (36). 0 for NULL.
uint16_t stats_get_height(StatsRef stats);

// Shows property's level in the strip, under icon, to the right of the others (stats_item.h): drawn by the next
// stats_draw, and again whenever the level changes. property is read only while drawing. Returns false if icon is out
// of range, property is NULL, the strip is full (5) or allocation fails, and for NULL stats.
bool stats_add_property(StatsRef stats, StatsIcon icon, CatPropertyRef property);

// Call on every loop while awake, also while the menu covers it. Nothing to do yet. No-op for NULL.
void stats_update(StatsRef stats);

// Call on every loop while awake and not covered by the menu, after stats_update: draws the layer when it has to.
// No-op for NULL.
void stats_draw(StatsRef stats);

// Its layer has to be drawn again (something drew over it): the next stats_draw draws it. No-op for NULL.
void stats_mark_dirty(StatsRef stats);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up to its layer. No-op for NULL.
void stats_device_did_woke_up(StatsRef stats, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep to its layer. No-op for
// NULL.
void stats_device_will_go_to_sleep(StatsRef stats, RunloopSleep reason);

void stats_deinit(StatsRef stats);
