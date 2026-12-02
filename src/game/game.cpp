#include "game.h"
#include "../base/util.h"
#include "battery/battery.h"
#include "cat/cat.h"
#include "intro/intro.h"
#include "menu/menu.h"
#include "stats/stats.h"

// The cat's levels the stats show, left to right.
static const struct {
  StatsIcon icon;
  CatStateLevel level;
} s_stats[] = {
    {STATS_ICON_FOOD, CAT_STATE_FOOD}, {STATS_ICON_WATER, CAT_STATE_WATER},           {STATS_ICON_FUN, CAT_STATE_FUN},
    {STATS_ICON_LOVE, CAT_STATE_LOVE}, {STATS_ICON_SLEEPINESS, CAT_STATE_SLEEPINESS},
};

struct Game {
  DeviceRef device;
  StatsRef stats;     // owned by the game
  CatRef cat;         // owned by the game
  MenuRef menu;       // owned by the game
  IntroRef intro;     // owned by the game
  BatteryRef battery; // on the sleep screen; owned by the game
};

// From the intro: it was finished and clears the screen, so the stats and the cat are drawn again.
static void prv_intro_did_finish(void *context) {
  GameRef game = (GameRef)context;
  stats_mark_dirty(game->stats);
  cat_mark_dirty(game->cat);
}

// From the menu: it was hidden and clears its frame, so what was under it is drawn again.
static void prv_menu_did_hide(void *context) {
  GameRef game = (GameRef)context;
  stats_mark_dirty(game->stats);
  cat_mark_dirty(game->cat);
}

// From the menu: an action's item was selected.
static void prv_menu_did_select(MenuAction action, void *context) {
  GameRef ref = (GameRef)context;
  CatRef cat = ref->cat;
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
    intro_reset(ref->intro); // the welcome shows again
    break;
  default:
    break;
  }
}

// From the menu as it opens: which actions are in it now.
static bool prv_menu_can_select(MenuAction action, void *context) {
  GameRef game = (GameRef)context;
  CatRef cat = game->cat;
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
  for (uint8_t i = 0; i < sizeof(s_stats) / sizeof(s_stats[0]); i++) {
    CatPropertyRef property = cat_state_get_property(cat_state, s_stats[i].level);
    GUARD_INIT(stats_add_property(game->stats, s_stats[i].icon, property), game_deinit, game);
  }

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

  game->intro = intro_init(IntroOptions{
      .device = options.device,
      .did_finish = prv_intro_did_finish,
      .context = game,
  });
  GUARD_INIT(game->intro, game_deinit, game);

  game->battery = battery_init(BatteryOptions{
      .device = options.device,
      .stats_height = stats_get_height(game->stats),
  });
  GUARD_INIT(game->battery, game_deinit, game);

  return game;
}

void game_did_woke_up(GameRef game, DeviceWake wake) {
  if (!game) {
    return;
  }
  if (wake == DEVICE_WAKE_NONE) {
    LOG_INFO("Board started (power-on, reset or upload)");
  } else if (wake == DEVICE_WAKE_BUTTON) {
    LOG_INFO("Board woke up: dial pressed");
  } else if (wake == DEVICE_WAKE_TIMER) {
    LOG_INFO("Board woke up: timer (counts and goes back to sleep)");
  }
  stats_device_did_woke_up(game->stats, wake);
  cat_device_did_woke_up(game->cat, wake);
  menu_device_did_woke_up(game->menu, wake);
  intro_device_did_woke_up(game->intro, wake);
}

void game_update(GameRef game) {
  if (!game) {
    return;
  }
  stats_update(game->stats);
  cat_update(game->cat);
  if (intro_is_visible(game->intro)) {
    intro_update(game->intro); // reads the dial instead of the menu: a press finishes it
  } else {
    menu_update(game->menu); // reads the dial: may show or hide the menu
  }
}

void game_draw(GameRef game) {
  if (!game) {
    return;
  }
  // One write transaction around all the drawing: the layers' own startWrite/endWrite nest inside it, so whatever they
  // draw in this loop goes to the e-ink in a single refresh when it ends (none if nothing was drawn), and the cat
  // appears together with the stats instead of a refresh later.
  M5GFX *display = device_get_display(game->device);
  display->startWrite();
  intro_draw(game->intro); // on top of everything: drawn first, and the rest stays covered while it's shown
  if (!intro_is_visible(game->intro)) {
    menu_draw(game->menu);              // first: hiding clears its frame before the layers under it redraw
    if (!menu_is_visible(game->menu)) { // otherwise the layers under it stay covered
      stats_draw(game->stats);
      cat_draw(game->cat);
    }
  }
  display->endWrite(); // refreshes the panel
}

// The mood, battery bars and charging bolt the sleep screen on the e-ink shows, kept in RTC memory through deep sleep
// (CAT_ANIMATION_COUNT and -2: none drawn since power-on). A timer wake-up redraws the sleep screen only when any of
// them has changed since.
RTC_DATA_ATTR static uint8_t s_sleep_screen_mood = CAT_ANIMATION_COUNT;
RTC_DATA_ATTR static int8_t s_sleep_screen_battery = -2;
RTC_DATA_ATTR static bool s_sleep_screen_charging = false;

// Inside the full refresh before a sleep: the battery at the top and the last frame of the cat's mood.
static void prv_draw_sleep_screen(void *context) {
  GameRef game = (GameRef)context;
  battery_draw(game->battery); // joins the full refresh
  cat_draw_mood(game->cat);
}

void game_will_go_to_sleep(GameRef game, RunloopSleep reason) {
  if (!game) {
    return;
  }
  if (reason == RUNLOOP_SLEEP_IDLE) {
    LOG_INFO("Board going to sleep: idle");
  } else if (reason == RUNLOOP_SLEEP_PERIODIC) {
    LOG_INFO("Board going back to sleep after the timer wake-up");
  }
  stats_device_will_go_to_sleep(game->stats, reason);
  cat_device_will_go_to_sleep(game->cat, reason);
  menu_device_will_go_to_sleep(game->menu, reason);
  intro_device_will_go_to_sleep(game->intro, reason);
  CatAnimation mood = cat_get_mood(game->cat);
  int8_t battery = battery_get_steps(game->battery);
  bool charging = battery_is_charging(game->battery);
  // After a timer wake-up: only if her mood or the battery changed.
  if (reason == RUNLOOP_SLEEP_IDLE || mood != s_sleep_screen_mood || battery != s_sleep_screen_battery ||
      charging != s_sleep_screen_charging) {
    if (reason == RUNLOOP_SLEEP_PERIODIC) {
      LOG_INFO("Mood or battery changed while asleep: redrawing the sleep screen");
    }
    device_full_refresh(game->device, prv_draw_sleep_screen, game); // stays on the e-ink while the board sleeps
    s_sleep_screen_mood = mood;
    s_sleep_screen_battery = battery;
    s_sleep_screen_charging = charging;
  }
}

void game_deinit(GameRef game) {
  if (!game) {
    return;
  }
  battery_deinit(game->battery);
  intro_deinit(game->intro);
  menu_deinit(game->menu);
  cat_deinit(game->cat);
  stats_deinit(game->stats);
  free(game);
}
