#include "cat.h"
#include "../../base/util.h"
#include "base/cat_layer.h"
#include "cat_state.h"
#include <esp_random.h>

struct Cat {
  CatStateRef cat_state; // owned by the cat
  CatLayerRef cat_layer; // owned by the cat
};

#define CAT_POOPING_TIMES 2   // loops of the pooping animation when the cat poops
#define CAT_WAKE_UP_TIMES 1   // loops of the jumping animation when she wakes up
#define CAT_WEATHER_CHANCE 4  // 1 in this many dial wake-ups she feels hot or cold (plays it once)
#define CAT_EATING_TIMES 2    // loops of the eating animation after feeding
#define CAT_DRINKING_TIMES 2  // loops of the drinking animation after giving water
#define CAT_PLAYING_TIMES 3   // loops of the jumping animation after playing with her
#define CAT_PLAY_HOT_CHANCE 3 // 1 in this many plays she's hot afterwards (plays hot once after jumping)
#define CAT_PURRING_TIMES 3   // loops of the purring animation after petting
#define CAT_CLEANED_TIMES 3   // loops of the happy animation after cleaning up

// From the state: the potty got full and the cat pooped.
static void prv_state_did_poop(CatStateRef cat_state, void *context) {
  CatRef cat = (CatRef)context;
  cat_layer_play(cat->cat_layer, CAT_ANIMATION_POOPING, CAT_POOPING_TIMES);
}

// From the state: she woke up (by herself or woken early).
static void prv_state_did_woke_up(CatStateRef cat_state, void *context) {
  CatRef cat = (CatRef)context;
  cat_layer_play(cat->cat_layer, CAT_ANIMATION_JUMPING, CAT_WAKE_UP_TIMES);
}

// From the layer's animation queue, whenever nothing is queued: loop the animation that shows her mood.
static CatAnimation prv_choose_looping(void *context) {
  CatRef cat = (CatRef)context;
  return cat_state_get_mood(cat->cat_state);
}

CatRef cat_init(CatOptions options) {
  GUARD_OPTIONS(options.device, "Cat needs a device");
  DeviceSize display = device_get_display_size(options.device);
  GUARD_OPTIONS(options.stats_height < display.height, "Cat: stats_height %d leaves no room", options.stats_height);
  ALLOC_REF(CatRef, cat);

  cat->cat_state = cat_state_init(CatStateOptions{
      .clock = device_get_clock(options.device),
      .handlers =
          CatStateHandlers{
              .did_poop = prv_state_did_poop,
              .did_woke_up = prv_state_did_woke_up,
          },
      .context = cat,
  });
  GUARD_INIT(cat->cat_state, cat_deinit, cat);

  cat->cat_layer = cat_layer_init(CatLayerOptions{
      .device = options.device,
      .frame =
          DeviceRect{
              .x = 0,
              .y = (int16_t)options.stats_height,
              .width = display.width,
              .height = (uint16_t)(display.height - options.stats_height),
          },
      .choose_looping = prv_choose_looping,
      .context = cat,
  });
  GUARD_INIT(cat->cat_layer, cat_deinit, cat);

  return cat;
}

CatStateRef cat_get_state(CatRef cat) {
  if (!cat) {
    return NULL;
  }
  return cat->cat_state;
}

void cat_reset(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_reset(cat->cat_state);
}

bool cat_is_asleep(CatRef cat) {
  return cat && cat_state_is_asleep(cat->cat_state);
}

bool cat_wake_up(CatRef cat) {
  if (!cat) {
    return false;
  }
  return cat_state_wake_up(cat->cat_state);
}

bool cat_has_mess(CatRef cat) {
  return cat && cat_state_get_level(cat->cat_state, CAT_STATE_MESS) > 0;
}

// The state did the care (changed the levels): logs it and queues animation `times` times.
static void prv_show_care(CatRef cat, const char *what, CatAnimation animation, uint8_t times) {
  LOG_INFO("Cat %s", what);
  cat_layer_play(cat->cat_layer, animation, times);
}

void cat_feed(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_feed(cat->cat_state);
  prv_show_care(cat, "fed", CAT_ANIMATION_EATING, CAT_EATING_TIMES);
}

void cat_give_water(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_give_water(cat->cat_state);
  prv_show_care(cat, "given water", CAT_ANIMATION_DRINKING, CAT_DRINKING_TIMES);
}

void cat_play(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_play(cat->cat_state);
  prv_show_care(cat, "played with", CAT_ANIMATION_JUMPING, CAT_PLAYING_TIMES);
  if (esp_random() % CAT_PLAY_HOT_CHANCE == 0) {
    LOG_INFO("Cat is hot after playing");
    cat_layer_play(cat->cat_layer, CAT_ANIMATION_HOT, 1); // queued after the jumping
  }
}

void cat_pet(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_pet(cat->cat_state);
  prv_show_care(cat, "petted", CAT_ANIMATION_PURRING, CAT_PURRING_TIMES);
}

void cat_clean(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_clean(cat->cat_state);
  prv_show_care(cat, "cleaned up after", CAT_ANIMATION_HAPPY, CAT_CLEANED_TIMES);
}

void cat_update(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_state_update(cat->cat_state);
}

void cat_draw(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_layer_draw(cat->cat_layer);
}

void cat_draw_mood(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_layer_draw_still(cat->cat_layer, cat_state_get_mood(cat->cat_state), CAT_FRAME_COUNT - 1);
}

CatAnimation cat_get_mood(CatRef cat) {
  if (!cat) {
    return CAT_ANIMATION_IDLE;
  }
  return cat_state_get_mood(cat->cat_state);
}

void cat_mark_dirty(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_layer_mark_dirty(cat->cat_layer);
}

// Now and then, when someone wakes the board, she feels hot or cold for a moment.
static void prv_weather(CatRef cat, DeviceWake wake) {
  if (wake != DEVICE_WAKE_BUTTON || cat_state_is_asleep(cat->cat_state) || esp_random() % CAT_WEATHER_CHANCE != 0) {
    return;
  }
  CatAnimation weather = esp_random() % 2 ? CAT_ANIMATION_HOT : CAT_ANIMATION_COLD;
  LOG_INFO("Cat feels %s", weather == CAT_ANIMATION_HOT ? "hot" : "cold");
  cat_layer_play(cat->cat_layer, weather, 1);
}

void cat_device_did_woke_up(CatRef cat, DeviceWake wake) {
  if (!cat) {
    return;
  }
  cat_state_device_did_woke_up(cat->cat_state, wake);
  cat_layer_did_woke_up(cat->cat_layer, wake);
  prv_weather(cat, wake);
}

void cat_device_will_go_to_sleep(CatRef cat, RunloopSleep reason) {
  if (!cat) {
    return;
  }
  cat_state_device_will_go_to_sleep(cat->cat_state, reason);
  cat_layer_will_go_to_sleep(cat->cat_layer, reason);
}

void cat_deinit(CatRef cat) {
  if (!cat) {
    return;
  }
  cat_layer_deinit(cat->cat_layer);
  cat_state_deinit(cat->cat_state);
  free(cat);
}
