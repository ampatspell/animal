#pragma once

#include "../../../base/device.h"
#include "../../../base/runloop.h"
#include "menu_item.h"

typedef struct MenuLayer *MenuLayerRef; // opaque: struct is only defined in menu_layer.cpp

// The top button was pressed while the menu is shown; context is MenuLayerOptions.context.
typedef void (*MenuLayerBackHandler)(void *context);

typedef struct {
  DeviceRef device; // draws on its display and reads its dial and top button; must not be NULL and must outlive it
  DeviceRect frame; // where it draws, px; must not be empty
  MenuLayerBackHandler on_back; // may be NULL: the top button does nothing; the layer doesn't hide itself
  void *context;                // handed to on_back
} MenuLayerOptions;

// Most items a menu holds (menu_layer_add_item).
#define MENU_LAYER_MAX_ITEMS 8

// The game's menu: a box in options.frame (the menu places it: all but a 12 px margin of the display), drawn on top of
// the other layers while it's visible: a double border and its items (menu_item.h) stacked from the top, one of them
// highlighted. Starts hidden, with no items; menu_layer_add_item adds them. Each time it opens it asks every item
// whether it can be selected now (menu_item_is_available) and highlights the first that can; the others are drawn faded
// and the highlight skips them. As many rows as fit the frame show at once (5 in the game's menu); when there are more,
// they scroll with the highlight, and a scrollbar at the right edge shows how far. Its owner shows and hides it
// (menu_layer_set_visible). While shown it reads the dial in menu_layer_update: rolling moves the highlight (wrapping
// around), pressing selects the highlighted item and the top button calls on_back. Only
// menu_layer_draw draws (one partial refresh, in the display's current EPD mode), only inside its frame. It doesn't
// keep what was under it: on hiding it clears its frame to white, and whoever drew there redraws (the game marks the
// other layers dirty and doesn't update them while the menu is visible). Returns NULL if device is NULL, frame is empty
// or allocation fails.
// Owned by the menu (menu.h).
MenuLayerRef menu_layer_init(MenuLayerOptions options);

// The area it draws in, px. All 0 for NULL.
DeviceRect menu_layer_get_frame(MenuLayerRef menu_layer);

// Adds item below the others; the menu owns it from now on and deinits it with itself. Returns false (and deinits
// item) if the menu already has MENU_LAYER_MAX_ITEMS, and for a NULL menu_layer or item.
bool menu_layer_add_item(MenuLayerRef menu_layer, MenuItemRef item);

// Shows the menu (the next menu_layer_draw draws it) or hides it (the next menu_layer_draw clears its frame); its owner
// decides when (the layer never shows or hides itself). No-op if
// unchanged, and for NULL.
void menu_layer_set_visible(MenuLayerRef menu_layer, bool visible);

// Call on every loop while awake, after the buttons were read: while shown, handles the dial (moves the highlight,
// selects) and the top button (on_back); while hidden, reads nothing. Draws nothing. No-op for NULL.
void menu_layer_update(MenuLayerRef menu_layer);

// Call on every loop while awake, after menu_layer_update and before the layers under it draw: draws the menu if it was
// just shown or its highlight moved, clears its frame if it was just hidden, otherwise draws nothing. No-op for NULL.
void menu_layer_draw(MenuLayerRef menu_layer);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up. Nothing to do yet. No-op for NULL.
void menu_layer_did_woke_up(MenuLayerRef menu_layer, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep. Nothing to do yet.
// No-op for NULL.
void menu_layer_will_go_to_sleep(MenuLayerRef menu_layer, RunloopSleep reason);

void menu_layer_deinit(MenuLayerRef menu_layer);
