#pragma once

#include <M5Unified.h>
#include <stdint.h>

// Width and height of every icon, px.
#define STATS_ICON_SIZE 16

// The icons the stats can show, one per cat level.
typedef enum {
  STATS_ICON_FOOD,       // a bowl of kibble
  STATS_ICON_WATER,      // a drop
  STATS_ICON_FUN,        // a ball of yarn
  STATS_ICON_LOVE,       // a heart
  STATS_ICON_SLEEPINESS, // "Zz"
  STATS_ICON_COUNT,
} StatsIcon;

// Draws icon (STATS_ICON_SIZE square, 1-bit: black on white, the white drawn too) with its top-left corner at x, y,
// inside the caller's startWrite/endWrite. The pixels are ASCII art in stats_icon.cpp ('#' black, '.' white): edit
// them there. No-op if icon is out of range or display is NULL.
void stats_icon_render(StatsIcon icon, M5GFX *display, int16_t x, int16_t y);
