#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"

typedef struct Menu *MenuRef; // opaque: struct is only defined in menu.cpp

// What the menu tells its owner; context is MenuOptions.context. Any member may be NULL.
typedef struct {
  // The menu was hidden; its frame is cleared on the next menu_draw, so what was under it has to be drawn again.
  void (*did_hide)(void *context);
  // "wake up" was selected: wake the cat if she's asleep. The menu hides right after (did_hide follows).
  void (*did_select_wake_up)(void *context);
  // Whether "wake up" is in the menu: asked every time the menu opens (true: she's asleep). NULL: always.
  bool (*can_wake_up)(void *context);
  // "reset" was selected (debug): start the cat over. The menu hides right after (did_hide follows).
  void (*did_select_reset)(void *context);
} MenuHandlers;

typedef struct {
  DeviceRef device;      // draws on its display and reads its dial; must not be NULL and must outlive the menu
  MenuHandlers handlers; // any member may be NULL
  void *context;         // handed to every handler
} MenuOptions;

// The game's menu. Owns the menu layer (menu_layer.h), places it (a box over all but a 12 px margin of the display)
// and gives it its items: "close menu", "wake up" (only while she's asleep: can_wake_up) and "reset". The layer reads
// the dial: while hidden, pressing it shows the menu; while shown, rolling it moves the highlight and pressing selects
// the highlighted item ("close menu" hides it and calls did_hide; "wake up" and "reset" call did_select_wake_up and
// did_select_reset, then hide it). Starts hidden. menu_init draws nothing; menu_draw draws. Returns NULL if device is
// NULL or allocation fails.
MenuRef menu_init(MenuOptions options);

// Shown or hidden; false for NULL.
bool menu_is_visible(MenuRef menu);

// Call on every loop while awake, after the buttons were read: the layer handles the dial (may show or hide the menu).
// Draws nothing. No-op for NULL.
void menu_update(MenuRef menu);

// Call on every loop while awake, after menu_update and before the layers under it draw: draws the menu if it was just
// shown or its highlight moved, or clears its frame if it was just hidden. No-op for NULL.
void menu_draw(MenuRef menu);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up to its layer. No-op for NULL.
void menu_device_did_woke_up(MenuRef menu, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep to its layer. No-op for
// NULL.
void menu_device_will_go_to_sleep(MenuRef menu, RunloopSleep reason);

void menu_deinit(MenuRef menu);
