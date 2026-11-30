#include "game.h"
#include "cat/cat.h"
#include "cat/cat_demo.h"
#include "../base/util.h"

#define GAME_CAT_SCALE 2 // the cat is drawn at 2x: 128 x 128 px

struct Game {
  DeviceRef device;
  CatRef cat;          // the pet; owned by the game
  CatDemoRef cat_demo; // plays every animation with the cat; owned by the game
};

GameRef game_init(GameOptions options) {
  GUARD_OPTIONS(options.device, "Game needs a device");
  ALLOC_REF(GameRef, game);
  game->device = options.device;

  M5GFX *display = device_get_display(options.device);
  game->cat = cat_init(CatOptions{
      .device = options.device,
      .x = (int16_t)((display->width() - CAT_FRAME_WIDTH * GAME_CAT_SCALE) / 2),
      .y = (int16_t)((display->height() - CAT_FRAME_HEIGHT * GAME_CAT_SCALE) / 2),
      .scale = GAME_CAT_SCALE,
  });
  if (!game->cat) {
    free(game);
    return NULL;
  }
  game->cat_demo = cat_demo_init(CatDemoOptions{.device = options.device, .cat = game->cat});
  if (!game->cat_demo) {
    cat_deinit(game->cat);
    free(game);
    return NULL;
  }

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
  cat_demo_update(game->cat_demo);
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
  cat_demo_deinit(game->cat_demo);
  cat_deinit(game->cat);
  free(game);
}
