#pragma once

#include "../base/device.h"
#include "../base/runloop.h"

typedef struct Game *GameRef; // opaque: struct is only defined in game.cpp

typedef struct {
  DeviceRef device; // must not be NULL and must outlive the game
} GameOptions;

// The pet game, in three layers, each placing itself on the display: the stats (stats_layer.h) at the top, the cat
// (cat_layer.h) below them and the menu (menu_layer.h), a box over most of the display, on top of both. Pressing the
// dial shows and hides the menu; while it's shown the other layers don't draw (the cat stops), and once it's hidden
// they draw again. Owns all three; game_update drives them. game_init draws nothing. Returns NULL if device is NULL or
// allocation fails.
GameRef game_init(GameOptions options);

// The board started or woke up (see DeviceWake). After DEVICE_WAKE_TIMER it goes back to sleep when this returns.
// No-op for NULL.
void game_did_woke_up(GameRef game, DeviceWake wake);

// Called on every loop while the board is awake, after the buttons were read (the dial press). No-op for NULL.
void game_update(GameRef game);

// The board is about to deep-sleep (see RunloopSleep); it sleeps when this returns. No-op for NULL.
void game_will_go_to_sleep(GameRef game, RunloopSleep reason);

void game_deinit(GameRef game);
