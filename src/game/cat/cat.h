#pragma once

#include "../../base/device.h"
#include "../../base/runloop.h"
#include "cat_state.h"

typedef struct Cat *CatRef; // opaque: struct is only defined in cat.cpp

typedef struct {
  DeviceRef device;      // draws on its display; must not be NULL and must outlive the cat
  uint16_t stats_height; // px taken by the stats at the top of the display; the cat is centred in the rest
} CatOptions;

// The pet. Owns its state (cat_state.h) and the cat layer (cat_layer.h), and places the layer: the display below the
// stats, the cat centred in it. The layer loops the animation for her mood (cat_state_get_mood), picked again each time
// an animation finishes its loop. When the state says she pooped, the layer plays the pooping animation
// (CAT_POOPING_TIMES), and when she wakes up, jumping once, each after the one on
// screen finishes. cat_init draws nothing; cat_draw draws. Returns NULL if device is NULL, stats_height leaves no room
// or allocation fails.
// Owned by the game (game.h).
CatRef cat_init(CatOptions options);

// Its state (cat_state.h); owned by the cat, valid until cat_deinit. NULL for NULL.
CatStateRef cat_get_state(CatRef cat);

// Debug: starts the cat over (cat_state_reset: levels back to their defaults, its flash erased). No-op for NULL.
void cat_reset(CatRef cat);

// Asleep (cat_state_is_asleep); false for NULL.
bool cat_is_asleep(CatRef cat);

// Wakes her up early if she's asleep, costing some love (cat_state_wake_up); she stops sleeping once the animation on
// screen finishes its loop. Returns false if she wasn't asleep, and for NULL.
bool cat_wake_up(CatRef cat);

// There's a mess to clean up (the mess level is above 0); false for NULL.
bool cat_has_mess(CatRef cat);

// Care: each changes her levels (cat_state_feed, ...: the rules and amounts are in cat_state.cpp) and queues the
// matching animation, which plays once the one on screen finishes its loop. No-op for NULL.
void cat_feed(CatRef cat);       // eating
void cat_give_water(CatRef cat); // drinking
void cat_play(CatRef cat);       // jumping, then now and then hot once
void cat_pet(CatRef cat);        // purring
void cat_clean(CatRef cat);      // happy

// Call on every loop while awake, also while the menu covers it: updates its state (cat_state.h). Draws nothing. No-op
// for NULL.
void cat_update(CatRef cat);

// Call on every loop while awake and not covered by the menu, after cat_update: draws the cat when its frame changes
// (the animation only moves on while this is called). No-op for NULL.
void cat_draw(CatRef cat);

// Draws the last frame of the animation for her mood (cat_state_get_mood) in her place right away, e.g. as the
// picture left on the e-ink while the board sleeps; doesn't change what's playing. No-op for NULL.
void cat_draw_mood(CatRef cat);

// The animation for her mood (cat_state_get_mood); what cat_draw_mood draws. CAT_ANIMATION_IDLE for NULL.
CatAnimation cat_get_mood(CatRef cat);

// Its layer has to be drawn again (something drew over it): the next cat_draw draws it. No-op for NULL.
void cat_mark_dirty(CatRef cat);

// The board started or woke up (see DeviceWake); passed on from game_did_woke_up to its state and layer. On a dial
// wake-up while she's awake, 1 in CAT_WEATHER_CHANCE times she plays hot or cold (either, at random) once. No-op for
// NULL.
void cat_device_did_woke_up(CatRef cat, DeviceWake wake);

// The board is about to deep-sleep (see RunloopSleep); passed on from game_will_go_to_sleep to its state and layer.
// No-op for NULL.
void cat_device_will_go_to_sleep(CatRef cat, RunloopSleep reason);

void cat_deinit(CatRef cat);
