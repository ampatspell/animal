#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"

typedef struct Menu *MenuRef; // opaque: struct is only defined in menu.cpp

// What an item of the menu asks the game to do (all but "close menu", which the menu handles itself).
typedef enum {
  MENU_ACTION_WAKE_UP, // "wake her up": wake the cat early
  MENU_ACTION_FEED,    // "feed": fill her food
  MENU_ACTION_WATER,   // "give water": fill her water
  MENU_ACTION_PLAY,    // "play with her": fill her fun
  MENU_ACTION_PET,     // "pet her": fill her love
  MENU_ACTION_CLEAN,   // "clean up": clear the mess
  MENU_ACTION_RESET,   // "reset all" (debug): start the cat over
  MENU_ACTION_COUNT,
} MenuAction;

// What the menu tells its owner; context is MenuOptions.context. Any member may be NULL.
typedef struct {
  // The menu was hidden; its frame is cleared on the next menu_draw, so what was under it has to be drawn again.
  void (*did_hide)(void *context);
  // An action's item was selected; the menu hides right after (did_hide follows).
  void (*did_select)(MenuAction action, void *context);
  // Whether an action's item can be selected (if not, it's faded): asked for each action every time the menu opens.
  // NULL: all of them.
  bool (*can_select)(MenuAction action, void *context);
} MenuHandlers;

typedef struct {
  DeviceRef device;      // draws on its display and reads its dial; must not be NULL and must outlive the menu
  MenuHandlers handlers; // any member may be NULL
  void *context;         // handed to every handler
} MenuOptions;

// The game's menu. Owns the menu layer (menu_layer.h), places it (a box over all but a 12 px margin of the display)
// and gives it its items: one per MenuAction, in that order, then "close menu"; those can_select turns down are
// faded and skipped by the highlight.
// While hidden, pressing or rolling the dial shows it (on the first item that can be selected); while shown, the layer
// reads the dial: rolling it moves the highlight (scrolling when there are more items than fit) and pressing selects
// the highlighted item: an action calls did_select and hides the menu, "close menu" or the top button just hides it
// (both call did_hide). Starts hidden. menu_init draws nothing; menu_draw draws. Returns NULL if device is NULL or
// allocation fails. Owned by the game (game.h).
MenuRef menu_init(MenuOptions options);

// Shown or hidden; false for NULL.
bool menu_is_visible(MenuRef menu);

// Call on every loop while awake, after the buttons were read: opens the menu on a dial press, or while it's open lets
// the layer handle the dial and the top button (may hide it).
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
