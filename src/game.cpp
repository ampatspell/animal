#include "game.h"
#include "util.h"

#define GAME_LOG_MS 1000 // how often game_update logs that it runs

struct Game {
  DeviceRef device;
  uint32_t logged_ms; // millis() of the last "update" line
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
  uint32_t now = millis();
  if (now - game->logged_ms >= GAME_LOG_MS) { // log once a second without blocking the loop
    game->logged_ms = now;
    LOG_INFO("• update");
  }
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
