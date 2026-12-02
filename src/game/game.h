#pragma once

#include "../base/device.h"
#include "../base/runloop.h"

typedef struct Game *GameRef; // opaque: struct is only defined in game.cpp

typedef struct {
  DeviceRef device; // must not be NULL and must outlive the game
} GameOptions;

// The pet game: the stats (stats.h), the cat (cat.h), the menu (menu.h) and the first-run intro (intro.h), each owning
// its layer, which places itself on the display: the stats at the top, the cat below them, the menu, a box over most
// of the display, on top of both, and the intro over everything. The menu reads the dial; while it's shown the other
// layers don't draw (the cat's animation stops, its state keeps updating), and once it's hidden they draw again. The
// intro shows on the very first run (and after "reset all") instead: while it's up it reads the dial (a press finishes
// it) and nothing else draws. Owns all four; game_update and game_draw drive them. game_init draws nothing. Returns
// NULL if device is NULL or allocation fails.
GameRef game_init(GameOptions options);

// The board started or woke up (see DeviceWake); passed on to the stats, the cat and the menu, and on to their layers.
// After DEVICE_WAKE_TIMER it goes back to sleep when this returns. No-op for NULL.
void game_did_woke_up(GameRef game, DeviceWake wake);

// Called on every loop while the board is awake, after the buttons were read (the dial), and once after a timer
// wake-up: updates the stats, the cat and the menu (or the intro). Draws nothing. No-op for NULL.
void game_update(GameRef game);

// Called after game_update on every loop while the board is awake (not after a timer wake-up, so the screen keeps the
// sleep picture): draws the menu and, unless it's shown, the stats and the cat. No-op for NULL.
void game_draw(GameRef game);

// The board is about to deep-sleep (see RunloopSleep); passed on to the stats, the cat, the menu and the intro, and on
// to their layers. Before an idle sleep it clears the screen with a full refresh and draws the battery at the top
// (battery.h) and the last frame of the cat's mood in it, which stays on the e-ink while the board sleeps; a
// periodic sleep (after a timer wake-up) redraws it only if her mood or the battery changed since it was drawn. It
// sleeps when this returns. No-op for NULL.
void game_will_go_to_sleep(GameRef game, RunloopSleep reason);

void game_deinit(GameRef game);
