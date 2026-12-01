#include "game.h"
#include "../base/util.h"
#include "cat/cat_layer.h"
#include "menu/menu_layer.h"
#include "stats/stats_layer.h"

struct Game {
  DeviceRef device;
  StatsLayerRef stats_layer; // owned by the game
  CatLayerRef cat_layer;     // owned by the game
  MenuLayerRef menu_layer;   // owned by the game
};

GameRef game_init(GameOptions options) {
  GUARD_OPTIONS(options.device, "Game needs a device");

  ALLOC_REF(GameRef, game);
  game->device = options.device;

  game->stats_layer = stats_layer_init(StatsLayerOptions{.device = options.device});
  GUARD_INIT(game->stats_layer, game_deinit, game);

  game->cat_layer = cat_layer_init(CatLayerOptions{.device = options.device});
  GUARD_INIT(game->cat_layer, game_deinit, game);

  game->menu_layer = menu_layer_init(MenuLayerOptions{.device = options.device});
  GUARD_INIT(game->menu_layer, game_deinit, game);

  return game;
}

void game_did_woke_up(GameRef game, DeviceWake wake) {
  if (!game) {
    return;
  }
  if (wake == DEVICE_WAKE_NONE) {
    LOG_INFO("• start");
  } else if (wake == DEVICE_WAKE_BUTTON) {
    LOG_INFO("• woke up for interaction");
  } else if (wake == DEVICE_WAKE_TIMER) {
    LOG_INFO("• woke up for periodic tasks");
  }
}

void game_update(GameRef game) {
  if (!game) {
    return;
  }
  if (device_get_buttons(game->device)->press->wasPressed()) {
    bool visible = !menu_layer_is_visible(game->menu_layer);
    menu_layer_set_visible(game->menu_layer, visible);
    if (!visible) { // the menu clears its frame; what was under it is drawn again
      stats_layer_mark_dirty(game->stats_layer);
      cat_layer_mark_dirty(game->cat_layer);
    }
  }
  menu_layer_update(game->menu_layer); // first: hiding clears its frame before the layers under it redraw
  if (menu_layer_is_visible(game->menu_layer)) {
    return; // the layers under it stay covered
  }
  stats_layer_update(game->stats_layer);
  cat_layer_update(game->cat_layer);
}

void game_will_go_to_sleep(GameRef game, RunloopSleep reason) {
  if (!game) {
    return;
  }
  if (reason == RUNLOOP_SLEEP_IDLE) {
    LOG_INFO("• will go to sleep because device is idle");
  } else if (reason == RUNLOOP_SLEEP_PERIODIC) {
    LOG_INFO("• will go back to sleep after periodic task");
  }
}

void game_deinit(GameRef game) {
  if (!game) {
    return;
  }
  menu_layer_deinit(game->menu_layer);
  cat_layer_deinit(game->cat_layer);
  stats_layer_deinit(game->stats_layer);
  free(game);
}
