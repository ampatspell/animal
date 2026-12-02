# animal

Arduino sketch for the **M5Stack CoreInk** (ESP32-PICO-D4, 1.54" 200x200 e-ink). Board: `esp32:esp32:m5stack_coreink`, libraries: M5Unified + M5GFX.

## Build

`arduino-cli` isn't on PATH; use the one bundled with the Arduino IDE:

```bash
"/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli" compile \
  --fqbn "esp32:esp32:m5stack_coreink:PartitionScheme=default,CPUFreq=240,FlashMode=qio,FlashFreq=80,FlashSize=4M,UploadSpeed=1500000,LoopCore=1,EventsCore=1,DebugLevel=none,EraseFlash=none" \
  --build-path build .
```

`tools/upload.sh` (VS Code task "Upload and monitor") stamps the time, builds and uploads with the board/port from `.vscode/arduino.yaml`, then runs `arduino-cli monitor` at 115200 in the terminal. It stops a previous run's monitor first; the VS Code Serial Monitor tab has to be stopped by hand before uploading (the extension doesn't release the port).

### Clock

`src/base/clock.cpp` keeps wall time on the battery-backed RTC (`M5.Rtc`, runs through sleep and power-off). Uploading sets it: `tools/stamp_time.sh` writes the local time (+`UPLOAD_LAG`, default 25 s for build + flash) to `src/base/build_time.h` (git-ignored), and on the first boot after that upload the firmware sets the RTC and remembers the stamp in NVS so later boots keep the running time. The VS Code extension runs the script via `prebuild` in `.vscode/arduino.yaml` on uploads only; when uploading with `arduino-cli`, run `./tools/stamp_time.sh` before compiling. Without `build_time.h` the RTC is never set. Serial logs (`LOG_*`) are at 115200 baud.

### Battery

[src/base/power.cpp](src/base/power.cpp), owned by the device (`device_get_power`), samples the battery voltage about once a minute: while awake from `device_update`, and on boot if the newest sample is a minute old (so every 10-minute timer wake-up adds one). The samples and their clock times are kept in RTC memory, so the history carries on through deep sleep; it's dropped after 25 minutes without a sample. There's no fuel gauge or charger status, so both are estimates tuned on this board: the charge is linear from 3.3 V (0 %) to 4.2 V (100 %); charging means at or above 4.28 V (on USB it reads ~4.30-4.32 V, a full battery off USB settles at ~4.23 V) or a rise of 15 mV since a sample at least 5 minutes older. Every sample logs a `Battery … mV, …%, charging: …` line.

## Art

The cat is a 64 x 64 chibi tabby in Game Boy pixel-art style, drawn entirely by [tools/cat.py](tools/cat.py) from vector parts (no reference sheet), 1-bit with outlines and Bayer dither. The script writes `tools/reference/cat-sheet.png` (one row per state, `FRAMES` = 5 frames each) and `src/game/cat/base/cat_frames.{h,cpp}` (`CatAnimation` enum, names, `cat_frames`, 512 bytes a frame) — generated and committed; don't edit by hand.

```bash
uv run tools/cat.py                                   # regenerate the sheet and src/game/cat/base/cat_frames.{h,cpp}
uv run tools/cat.py --gif /path/to/anim.gif           # + every state animating side by side
uv run tools/cat.py --preview /path/to/preview.png    # + labelled 3x contact sheet
```

Look at the preview or GIF after every art change before building.

How a frame is built: each state in `STATES` is a function of the frame number that returns a `Cat` of parts (polygons, ellipses, strokes), each with a group and a dither level (0..16 black px per 16). Parts are drawn 4x supersampled and sampled down by majority; the outer contour and the edges where a part overlaps an earlier part of another group get a 1 px line, so draw order is depth. Shared pieces: `head()` (eyes, mouth, ears, brows, blush), `sit()`, `loaf()` + `loaf_paws()`, `tail()`, `bowl()`, `glass()`, `thought()`; `with c.moved(...)` shifts or squashes everything added inside it (bounces, shakes). Face details and effects are pixel stamps drawn last, so they show through anything in front: leave them out where a prop covers them (`sit(..., chest=False)` behind the glass). `c.line()` draws on the background only (whiskers, rain).

## The game

### Parts and layers

The game ([src/game/game.cpp](src/game/game.cpp)) owns the parts: stats ([src/game/stats/stats.cpp](src/game/stats/stats.cpp)), the cat ([src/game/cat/cat.cpp](src/game/cat/cat.cpp)), the menu ([src/game/menu/menu.cpp](src/game/menu/menu.cpp)), the intro ([src/game/intro/intro.cpp](src/game/intro/intro.cpp)) and the sleep screen ([src/game/sleep/sleep.cpp](src/game/sleep/sleep.cpp)). Each of the first four owns its layer and has `<name>_update` (state and input, called on every loop, also while the menu covers it) and `<name>_draw` (passes on to `<name>_layer_draw`): the runloop calls `game_update` then `game_draw`, but only `game_update` after a timer wake-up, so the screen keeps the sleep picture. `game_draw` draws the intro first, then (unless it's up) the menu, then (unless it's shown) the stats and the cat, all in one write transaction, so one e-ink refresh.

The layers stack on the display: stats ([src/game/stats/base/stats_layer.cpp](src/game/stats/base/stats_layer.cpp), 36 px at the top), the cat ([src/game/cat/base/cat_layer.cpp](src/game/cat/base/cat_layer.cpp), the cat centred in the display below the stats; the game passes the cat their height), the menu ([src/game/menu/base/menu_layer.cpp](src/game/menu/base/menu_layer.cpp), a box over most of the display; the others don't draw while it's shown and are marked dirty when it hides) and the intro over everything. Each part works out its layer's frame from the display size and passes it in `<Name>LayerOptions.frame` (`<name>_layer_get_frame` returns it).

The stats layer shows the cat's levels side by side, one [src/game/stats/base/stats_item.cpp](src/game/stats/base/stats_item.cpp) each (a 16 px icon from [src/game/stats/base/stats_icon.cpp](src/game/stats/base/stats_icon.cpp), ASCII art you can edit there, over a bar from [src/game/ui/progress_bar.cpp](src/game/ui/progress_bar.cpp)), added by the game with `stats_add_property` after the cat; it redraws when a level changes.

### The cat's state

The cat owns its state ([src/game/cat/cat_state.cpp](src/game/cat/cat_state.cpp)): a food, water, fun, love, potty, mess and sleepiness level, each a [src/game/cat/base/cat_property.cpp](src/game/cat/base/cat_property.cpp), 0-100, moving one every `<LEVEL>_SECONDS` of wall time from `<LEVEL>_DEFAULT`. It's worked out from the RTC clock (so it counts through sleep and power-off) and kept in NVS (namespace `cat`, keys `<key>`, `<key>_s` for the time, `<key>_d` for the way it's going, `<key>_p` for paused).

- Each property takes a step function (`CatPropertyStep`), called once per point of time and free to flip the way it's going: food, water, fun and love use `cat_property_step_down`, potty `cat_property_step_up`, sleepiness `cat_property_step_cycle` (up while she's awake, down while she's asleep, turning round at 100 and 0, also mid catch-up). The mess has no step.
- A full potty is a poop: potty to 0, mess + `POOP_MESS`. The potty only rises while she's digesting: it's paused (`cat_property_set_paused`) from a poop until she eats or drinks.
- All the game's rules and amounts (`<LEVEL>_SECONDS`, `EAT_*`, `PLAY_*`, `MOOD_*`, …) are defined at the top of `cat_state.cpp`; the levels are reached with `cat_state_get_property` / `cat_state_get_level` by `CatStateLevel`.
- The state reports `did_poop` (the cat plays pooping a few times), and `did_fall_asleep` / `did_woke_up` when sleepiness turns round (the cat plays jumping once on `did_woke_up`; nothing listens to `did_fall_asleep`).

### Animation

[src/game/cat/base/cat_spritesheet.cpp](src/game/cat/base/cat_spritesheet.cpp) draws the frames: `cat_spritesheet_render_frame(spritesheet, animation, frame, x, y)` at the scale (1-3x) given to `cat_spritesheet_init`. [src/game/cat/base/cat_animation.cpp](src/game/cat/base/cat_animation.cpp) plays them at the position given to `cat_animation_init` (set/get the animation, start from the current frame, stop on it, rewind; `cat_animation_update`, called from the loop, does all the drawing). [src/game/cat/base/cat_animation_queue.cpp](src/game/cat/base/cat_animation_queue.cpp) creates and owns one (taking its `did_finish_loop`) and never cuts an animation short: `cat_animation_queue_play` queues an animation for a few loops, `cat_animation_queue_loop` sets the one that loops when nothing is queued; start, stop, update, mark-dirty and the getters pass on to the player. The cat layer owns the spritesheet (2x) and the queue (it uses only the queue); `cat_layer_play` / `cat_layer_loop` pass on to it.

What loops is her mood: the queue asks its `choose_looping` handler at init and at the end of every loop with nothing queued, and the cat answers with `cat_state_get_mood` (her most pressing need, from the `MOOD_*` thresholds: sleeping while asleep, then thirsty, hungry, pooped, crying, sad, bored, sleepy, happy, else idle). Now and then on a dial wake-up while she's awake (1 in `CAT_WEATHER_CHANCE`), she plays hot or cold once.

### Menu

The menu is a list of items ([src/game/menu/base/menu_item.cpp](src/game/menu/base/menu_item.cpp): a title and an `on_select` handler), owned by the menu layer. The menu owns whether it's shown: while hidden, pressing or rolling the dial opens it (`menu_is_visible`); while it's shown, the menu layer reads the dial (rolling moves the highlight, pressing selects) and the top button. Five rows fit; with more, the list scrolls with the highlight and a scrollbar shows at the right edge.

The menu adds one item per `MenuAction` (wake her up, feed, give water, play with her, pet her, clean up, reset all), then "close menu" (the top button closes it too: the layer's `on_back`). Each item can have an `is_available` check, asked every time the menu opens: unavailable items stay in their place but are drawn faded (a checkerboard over the title) and the highlight skips them; the action items ask the game's `can_select` (wake up only while she's asleep; feed, water and play only while she's awake; clean up only when there's a mess). Selecting one calls the game's `did_select`, which calls the cat (`cat_wake_up`, `cat_feed`, `cat_give_water`, `cat_play`, `cat_pet`, `cat_clean`, `cat_reset`), then the menu hides. The cat has the state change the levels (`cat_state_feed`, …: eating also takes some water, eating and drinking fill the potty a bit, playing takes some food and water and adds some sleepiness) and queues eating / drinking / jumping / purring / happy; after playing, 1 in `CAT_PLAY_HOT_CHANCE` times she plays hot once.

### Intro

The first-run welcome ([src/game/intro/intro.cpp](src/game/intro/intro.cpp), a placeholder for now) covers the whole display the very first time (nothing in NVS namespace `intro`) and after "reset all": while it's up the game draws nothing else and the dial press that finishes it goes to it instead of the menu; then it's remembered as seen and the game draws again.

### Sleep screen

The runloop itself doesn't touch the screen. Before every sleep, `game_will_go_to_sleep` passes on to the parts and then to the sleep screen, which before an idle sleep clears the screen with a full refresh and draws the battery and the last frame of her mood (`cat_draw_mood`), so she stays on the e-ink while the board sleeps. Before a periodic sleep (after a timer wake-up) it redraws only if her mood, the battery bars or charging changed since it was drawn (what's shown is kept in RTC memory).

The sleep screen owns the battery ([src/game/battery/battery.cpp](src/game/battery/battery.cpp)): 10 bars at the top right, worked out from `power_get_level` (rounded up, so any charge shows a bar); while charging, just the outline with a lightning bolt taller than it on top (the level is unknown then). Its layer ([src/game/battery/base/battery_layer.cpp](src/game/battery/base/battery_layer.cpp)) draws them with the progress bar helper; the bolt is ASCII art there.

## Code style: modules with opaque types

Same conventions as the user's Pebble C projects (`pebble` skill, `c-modules.md`), adapted to Arduino. Write C-style code in C++ files (M5Unified is C++, so modules are `.cpp`).

```
animal.ino                 #include "src/base/app.h"; setup() → app_init(), loop() → app_loop(app); nothing else
src/base/app.cpp/.h        owns every module, connects their handlers
src/base/                  the foundation: app, device, clock, power, runloop
src/base/util.h            logging, guards, MIN/MAX/CLAMP
src/game/                  the game: owns stats, cat, menu, intro and the sleep screen
src/game/stats/            the stats
src/game/stats/base/       what they're built from: layer, item
src/game/cat/              the cat and its state
src/game/cat/base/         what they're built from: layer, property, frames, spritesheet, animation, animation queue
src/game/menu/             the menu
src/game/menu/base/        what it's built from: layer, item
src/game/intro/            the first-run welcome
src/game/intro/base/       what it's built from: layer
src/game/sleep/            what stays on the e-ink while the board sleeps; owns the battery
src/game/battery/          the battery on the sleep screen
src/game/battery/base/     what it's built from: layer
src/game/ui/               drawing helpers the parts share: progress bar
src/<folder>/<name>.cpp/.h one feature each (display, button, sleep, …)
```

All code lives in `src/` (Arduino compiles `src/` recursively; other subfolders are ignored). Include siblings as `"name.h"`, and across folders by relative path (`"../base/device.h"`, `"../base/util.h"`).

### Header

```cpp
#pragma once

#include <M5Unified.h>

typedef struct Ticker *TickerRef;   // opaque: struct is only defined in ticker.cpp

typedef void (*TickerHandler)(uint32_t now, void *context);

// What it wraps, when the handler runs, ownership and limits.
TickerRef ticker_init(uint32_t interval_ms, TickerHandler handler, void *context);
void ticker_deinit(TickerRef ticker);
```

- Handle type is `<Name>Ref`, a pointer to an incomplete `struct <Name>`. Callers never see fields.
- Functions are `<name>_<verb>`: `_init`, `_deinit`, `_get_<x>`, `_set_<x>`.
- Callbacks always carry a `void *context`, passed at init and handed back on every call.
  - One callback: `typedef void (*<Name>Handler)(..., void *context);`
  - Several: a struct of function pointers passed by value; any member may be NULL.
- UI components take one options struct by value, each field commented (units, constraints).
- Document non-obvious behaviour in the header comment: when handlers fire (and don't), what 0/NULL means.
- End the `_init` comment with who owns it, e.g. `// Owned by the game (game.h).` (or who creates it and who it's handed to).
- No classes, no `new`/`delete`, no exceptions, no STL in module APIs.

### Implementation

```cpp
#include "ticker.h"
#include "util.h"

struct Ticker {
  uint32_t interval_ms;
  uint32_t last_ms;
  TickerHandler handler;
  void *context;
};

static void prv_fire(TickerRef ticker) { ... }   // private: prv_ prefix

TickerRef ticker_init(uint32_t interval_ms, TickerHandler handler, void *context) {
  GUARD_OPTIONS(interval_ms > 0, "Ticker interval must be > 0");
  ALLOC_REF(TickerRef, ticker);
  ticker->interval_ms = interval_ms;
  ticker->handler = handler;
  ticker->context = context;
  return ticker;
}

void ticker_deinit(TickerRef ticker) {
  if (!ticker) {
    return;
  }
  free(ticker);
}
```

- Includes: own header first, then `util.h`, then library headers.
- Allocate with `ALLOC_REF(<Name>Ref, name)` (util.h): declares `name`, `calloc`s the struct zeroed, and logs and returns NULL if there's no memory. Allocate the struct first, before creating anything it holds. Structs hold only plain data and pointers.
- Validate options at the top of `_init` with `GUARD_OPTIONS(<what valid options look like>, fmt, ...)` (util.h; logs and returns NULL). When something created later in `_init` fails, clean up with the module's own `_deinit` and return NULL: `GUARD_INIT(game->cat, game_deinit, game)` (util.h). The struct is zeroed and every `_deinit` takes NULL, so it frees just what was created so far.
- Every public function is NULL-safe: `_deinit(NULL)` is a no-op, getters return 0/NULL, setters return.
- Setters return early when the value is unchanged; state setters call their change handler only on a real change.
- Call handlers only if non-NULL: `if (x->handler) x->handler(..., x->context);`
- Static functions use `prv_`, file-level statics use `s_`.
- Global hardware/services (display, buttons, RTC, `M5` itself) get one owning module. Modules keep no `static s_<name>` instance and don't refuse a second `_init`: its owner (`App`, or the module it belongs to, like `Device` owns `Clock`) creates it once and holds the only ref; say "create only one" in the header when a second would clash.
- Arduino has no event loop: modules that need time get a `<name>_update(ref)` called from `app_loop`, which drives their handlers.
- `App` holds every ref and converts between modules in its handlers. Deinit in reverse order of init.

### util.h

```cpp
#pragma once

#include <Arduino.h>

#define LOG_ERROR(fmt, ...) Serial.printf("[E] " fmt "\n", ##__VA_ARGS__)
#define LOG_INFO(fmt, ...) Serial.printf("[I] " fmt "\n", ##__VA_ARGS__)

#define GUARD_NOT_NULL(ptr, fmt, ...)                                                                                  \
  do {                                                                                                                 \
    if (!(ptr)) {                                                                                                      \
      LOG_ERROR(fmt, ##__VA_ARGS__);                                                                                   \
      return NULL;                                                                                                     \
    }                                                                                                                  \
  } while (0)

// At the top of an _init: unless the options are `valid`, logs fmt and returns NULL. `valid` is what good options
// look like, e.g. GUARD_OPTIONS(options.device && options.cat, "Demo needs a device and a cat").
#define GUARD_OPTIONS(valid, fmt, ...)                                                                                 \
  do {                                                                                                                 \
    if (!(valid)) {                                                                                                    \
      LOG_ERROR(fmt, ##__VA_ARGS__);                                                                                   \
      return NULL;                                                                                                     \
    }                                                                                                                  \
  } while (0)

// In an _init: declares `ref` of type `type` (a <Name>Ref) pointing at a new, zeroed struct; logs and returns NULL
// from the _init if there's no memory. It declares a variable, so use it as a statement of its own.
#define ALLOC_REF(type, ref)                                                                                           \
  type ref = (type)calloc(1, sizeof(*ref));                                                                            \
  GUARD_NOT_NULL(ref, "Failed to allocate " #ref)

// In an _init, after something it creates: unless `valid`, calls deinit(ref) and returns NULL from the _init. The
// struct is zeroed (ALLOC_REF) and every _deinit takes NULL, so deinit frees just what was created so far. Logs nothing
// (the failed _init has), e.g. GUARD_INIT(game->cat, game_deinit, game).
#define GUARD_INIT(valid, deinit, ref)                                                                                 \
  do {                                                                                                                 \
    if (!(valid)) {                                                                                                    \
      deinit(ref);                                                                                                     \
      return NULL;                                                                                                     \
    }                                                                                                                  \
  } while (0)

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef CLAMP
#define CLAMP(v, lo, hi) MIN(MAX(v, lo), hi)
#endif
```

### Formatting

`.clang-format`: LLVM base, `IndentWidth: 2`, `UseTab: Never`, `PointerAlignment: Right`, `ColumnLimit: 120`, `AllowShortFunctionsOnASingleLine: None`.
