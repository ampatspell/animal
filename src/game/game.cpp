#include "game.h"
#include "../base/util.h"
#include "cat/cat.h"
#include "menu/menu.h"
#include "stats/stats.h"

struct Game {
  DeviceRef device;
  StatsRef stats; // owned by the game
  CatRef cat;     // owned by the game
  MenuRef menu;   // owned by the game
};

// From the menu: it was hidden and clears its frame, so what was under it is drawn again.
static void prv_menu_did_hide(void *context) {
  GameRef game = (GameRef)context;
  stats_mark_dirty(game->stats);
  cat_mark_dirty(game->cat);
}

// From the menu: an action's item was selected.
static void prv_menu_did_select(MenuAction action, void *context) {
  CatRef cat = ((GameRef)context)->cat;
  switch (action) {
  case MENU_ACTION_WAKE_UP:
    cat_wake_up(cat);
    break;
  case MENU_ACTION_FEED:
    cat_feed(cat);
    break;
  case MENU_ACTION_WATER:
    cat_give_water(cat);
    break;
  case MENU_ACTION_PLAY:
    cat_play(cat);
    break;
  case MENU_ACTION_PET:
    cat_pet(cat);
    break;
  case MENU_ACTION_CLEAN:
    cat_clean(cat);
    break;
  case MENU_ACTION_RESET:
    cat_reset(cat);
    break;
  default:
    break;
  }
}

// From the menu as it opens: which actions are in it now.
static bool prv_menu_can_select(MenuAction action, void *context) {
  CatRef cat = ((GameRef)context)->cat;
  switch (action) {
  case MENU_ACTION_WAKE_UP:
    return cat_is_asleep(cat);
  case MENU_ACTION_FEED:
  case MENU_ACTION_WATER:
  case MENU_ACTION_PLAY:
    return !cat_is_asleep(cat); // she can't eat, drink or play in her sleep
  case MENU_ACTION_CLEAN:
    return cat_has_mess(cat);
  default:
    return true;
  }
}

GameRef game_init(GameOptions options) {
  GUARD_OPTIONS(options.device, "Game needs a device");

  ALLOC_REF(GameRef, game);
  game->device = options.device;

  game->stats = stats_init(StatsOptions{.device = options.device});
  GUARD_INIT(game->stats, game_deinit, game);

  game->cat = cat_init(CatOptions{
      .device = options.device,
      .stats_height = stats_get_height(game->stats),
  });
  GUARD_INIT(game->cat, game_deinit, game);

  CatStateRef cat_state = cat_get_state(game->cat);
  GUARD_INIT(stats_add_property(game->stats, STATS_ICON_FOOD, cat_state_get_food(cat_state)), game_deinit, game);
  GUARD_INIT(stats_add_property(game->stats, STATS_ICON_WATER, cat_state_get_water(cat_state)), game_deinit, game);
  GUARD_INIT(stats_add_property(game->stats, STATS_ICON_FUN, cat_state_get_fun(cat_state)), game_deinit, game);
  GUARD_INIT(stats_add_property(game->stats, STATS_ICON_LOVE, cat_state_get_love(cat_state)), game_deinit, game);
  GUARD_INIT(stats_add_property(game->stats, STATS_ICON_SLEEPINESS, cat_state_get_sleepiness(cat_state)), game_deinit,
             game);

  game->menu = menu_init(MenuOptions{
      .device = options.device,
      .handlers =
          MenuHandlers{
              .did_hide = prv_menu_did_hide,
              .did_select = prv_menu_did_select,
              .can_select = prv_menu_can_select,
          },
      .context = game,
  });
  GUARD_INIT(game->menu, game_deinit, game);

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
  stats_device_did_woke_up(game->stats, wake);
  cat_device_did_woke_up(game->cat, wake);
  menu_device_did_woke_up(game->menu, wake);
}

void game_update(GameRef game) {
  if (!game) {
    return;
  }
  stats_update(game->stats);
  cat_update(game->cat);
  menu_update(game->menu); // reads the dial: may show or hide the menu

  // One write transaction around all the drawing: the layers' own startWrite/endWrite nest inside it, so whatever they
  // draw in this loop goes to the e-ink in a single refresh when it ends (none if nothing was drawn), and the cat
  // appears together with the stats instead of a refresh later.
  M5GFX *display = device_get_display(game->device);
  display->startWrite();
  menu_draw(game->menu);              // first: hiding clears its frame before the layers under it redraw
  if (!menu_is_visible(game->menu)) { // otherwise the layers under it stay covered
    stats_draw(game->stats);
    cat_draw(game->cat);
  }
  display->endWrite(); // refreshes the panel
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
  stats_device_will_go_to_sleep(game->stats, reason);
  cat_device_will_go_to_sleep(game->cat, reason);
  menu_device_will_go_to_sleep(game->menu, reason);
}

void game_deinit(GameRef game) {
  if (!game) {
    return;
  }
  menu_deinit(game->menu);
  cat_deinit(game->cat);
  stats_deinit(game->stats);
  free(game);
}
