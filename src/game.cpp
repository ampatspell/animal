#include "game.h"
#include "cat.h"
#include "demo.h"
#include "util.h"

#define GAME_CAT_SCALE 2 // the cat is drawn at 2x: 128 x 128 px

struct Game {
  DeviceRef device;
  CatRef cat;   // the pet; owned by the game
  DemoRef demo; // plays every animation with the cat; owned by the game
};

GameRef game_init(GameOptions options) {
  if (!options.device) {
    LOG_ERROR("Game needs a device");
    return NULL;
  }

  GameRef game = (GameRef)malloc(sizeof(struct Game));
  GUARD_NOT_NULL(game, "Failed to allocate Game");
  memset(game, 0, sizeof(struct Game));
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
  game->demo = demo_init(DemoOptions{.device = options.device, .cat = game->cat});
  if (!game->demo) {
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
  demo_update(game->demo);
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
  demo_deinit(game->demo);
  cat_deinit(game->cat);
  free(game);
}
