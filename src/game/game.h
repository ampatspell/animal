#pragma once

#include "../base/device.h"
#include "../base/runloop.h"

typedef struct Game *GameRef; // opaque: struct is only defined in game.cpp

typedef struct {
  DeviceRef device; // must not be NULL and must outlive the game
} GameOptions;

// The pet game. Contents not decided yet. Owns the cat (cat.h): drawn at 2x (128 x 128 px), centred on the display;
// and for now the demo (cat_demo.h), which plays every animation with that cat, driven by game_update. game_init draws
// nothing. Returns NULL if device is NULL or allocation fails.
GameRef game_init(GameOptions options);

// The board started or woke up (see DeviceWake). After DEVICE_WAKE_TIMER it goes back to sleep when this returns.
// No-op for NULL.
void game_did_woke_up(GameRef game, DeviceWake wake);

// Called on every loop while the board is awake, after the buttons were read (the demo reads the dial). No-op for
// NULL.
void game_update(GameRef game);

// The board is about to deep-sleep (see RunloopSleep); it sleeps when this returns. No-op for NULL.
void game_will_go_to_sleep(GameRef game, RunloopSleep reason);

void game_deinit(GameRef game);
