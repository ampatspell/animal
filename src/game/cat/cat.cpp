#include "cat.h"
#include "../../base/util.h"
#include "base/cat_layer.h"
#include "cat_state.h"
#include <esp_random.h>

struct Cat {
  CatStateRef cat_state; // owned by the cat
  CatLayerRef cat_layer; // owned by the cat
};

#define CAT_POOPING_TIMES 2     // loops of the pooping animation when the cat poops
#define CAT_WAKE_UP_TIMES 1     // loops of the jumping animation when she wakes up
#define CAT_FALL_ASLEEP_TIMES 1 // loops of the happy animation when she falls asleep
#define CAT_WEATHER_CHANCE 4    // 1 in this many dial wake-ups she feels hot or cold (plays it once)
#define CAT_EATING_TIMES 2      // loops of the eating animation after feeding
#define CAT_EAT_THIRST 5        // water eating takes away: it makes her a bit thirsty
#define CAT_EAT_POTTY 20        // potty eating adds: she needs to poop sooner
#define CAT_DRINKING_TIMES 2    // loops of the drinking animation after giving water
#define CAT_DRINK_POTTY 15      // potty drinking adds: she needs to poop sooner
#define CAT_PLAYING_TIMES 3     // loops of the jumping animation after playing with her
#define CAT_PLAY_SLEEPINESS 5   // sleepiness playing with her adds: it tires her
#define CAT_PLAY_HUNGER 12      // food playing with her takes away: it makes her a bit hungry
#define CAT_PLAY_THIRST 16      // water playing with her takes away: it makes her a bit thirsty
#define CAT_PURRING_TIMES 3     // loops of the purring animation after petting
#define CAT_CLEANED_TIMES 3     // loops of the happy animation after cleaning up

// From the state: the potty got full and the cat pooped.
static void prv_state_did_poop(CatStateRef cat_state, void *context) {
  CatRef cat = (CatRef)context;
  cat_layer_play(cat->cat_layer, CAT_ANIMATION_POOPING, CAT_POOPING_TIMES);
}

// From the state: she fell asleep.
static void prv_state_did_fall_asleep(CatStateRef cat_state, void *context) {
  CatRef cat = (CatRef)context;
  cat_layer_play(cat->cat_layer, CAT_ANIMATION_HAPPY, CAT_FALL_ASLEEP_TIMES);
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
              .did_fall_asleep = prv_state_did_fall_asleep,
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
  return cat && cat_property_get_level(cat_state_get_mess(cat->cat_state)) > 0;
}

// Sets property to level, logs the care and queues animation `times` times.
static void prv_care(CatRef cat, const char *what, CatPropertyRef property, uint8_t level, CatAnimation animation,
                     uint8_t times) {
  if (!cat) {
    return;
  }
  LOG_INFO("Cat %s", what);
  cat_property_set_level(property, level);
  cat_layer_play(cat->cat_layer, animation, times);
}

// Moves property's level by delta, kept within 0 to CAT_PROPERTY_MAX_LEVEL.
static void prv_adjust(CatPropertyRef property, int16_t delta) {
  int16_t level = (int16_t)cat_property_get_level(property) + delta;
  cat_property_set_level(property, (uint8_t)CLAMP(level, 0, CAT_PROPERTY_MAX_LEVEL));
}

void cat_feed(CatRef cat) {
  if (!cat) {
    return;
  }
  prv_care(cat, "fed", cat_state_get_food(cat->cat_state), CAT_PROPERTY_MAX_LEVEL, CAT_ANIMATION_EATING,
           CAT_EATING_TIMES);
  prv_adjust(cat_state_get_water(cat->cat_state), -CAT_EAT_THIRST);
  prv_adjust(cat_state_get_potty(cat->cat_state), CAT_EAT_POTTY); // if that fills it, she poops on the next update
}

void cat_give_water(CatRef cat) {
  if (!cat) {
    return;
  }
  prv_care(cat, "given water", cat_state_get_water(cat->cat_state), CAT_PROPERTY_MAX_LEVEL, CAT_ANIMATION_DRINKING,
           CAT_DRINKING_TIMES);
  prv_adjust(cat_state_get_potty(cat->cat_state), CAT_DRINK_POTTY); // if that fills it, she poops on the next update
}

void cat_play(CatRef cat) {
  if (!cat) {
    return;
  }
  prv_care(cat, "played with", cat_state_get_fun(cat->cat_state), CAT_PROPERTY_MAX_LEVEL, CAT_ANIMATION_JUMPING,
           CAT_PLAYING_TIMES);
  prv_adjust(cat_state_get_food(cat->cat_state), -CAT_PLAY_HUNGER);
  prv_adjust(cat_state_get_water(cat->cat_state), -CAT_PLAY_THIRST);
  CatPropertyRef sleepiness = cat_state_get_sleepiness(cat->cat_state);
  if (!cat_property_is_counting_down(sleepiness)) { // tires her only while she's awake
    prv_adjust(sleepiness, CAT_PLAY_SLEEPINESS);
  }
}

void cat_pet(CatRef cat) {
  prv_care(cat, "petted", cat_state_get_love(cat ? cat->cat_state : NULL), CAT_PROPERTY_MAX_LEVEL,
           CAT_ANIMATION_PURRING, CAT_PURRING_TIMES);
}

void cat_clean(CatRef cat) {
  prv_care(cat, "cleaned up after", cat_state_get_mess(cat ? cat->cat_state : NULL), 0, CAT_ANIMATION_HAPPY,
           CAT_CLEANED_TIMES);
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
