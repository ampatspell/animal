#include "game.h"
#include "util.h"

struct Game {
  DeviceRef device;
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
  LOG_INFO("• update");
  device_delay(game->device, 1000);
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
  free(game);
}
