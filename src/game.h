#pragma once

#include "device.h"
#include "runloop.h"

typedef struct Game *GameRef; // opaque: struct is only defined in game.cpp

typedef struct {
  DeviceRef device; // must not be NULL and must outlive the game
} GameOptions;

// The pet game. Contents not decided yet.
// Returns NULL if device is NULL or allocation fails.
GameRef game_init(GameOptions options);

// The board started or woke up (see DeviceWake). After DEVICE_WAKE_TIMER it goes back to sleep when this returns.
// No-op for NULL.
void game_did_woke_up(GameRef game, DeviceWake wake);

// Called on every loop while the board is awake. No-op for NULL.
void game_update(GameRef game);

// The board is about to deep-sleep (see RunloopSleep); it sleeps when this returns. No-op for NULL.
void game_will_go_to_sleep(GameRef game, RunloopSleep reason);

void game_deinit(GameRef game);
