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

`src/clock.cpp` keeps wall time on the battery-backed RTC (`M5.Rtc`, runs through sleep and power-off). Uploading sets it: `tools/stamp_time.sh` writes the local time (+`UPLOAD_LAG`, default 25 s for build + flash) to `src/build_time.h` (git-ignored), and on the first boot after that upload the firmware sets the RTC and remembers the stamp in NVS so later boots keep the running time. The VS Code extension runs the script via `prebuild` in `.vscode/arduino.yaml` on uploads only; when uploading with `arduino-cli`, run `./tools/stamp_time.sh` before compiling. Without `build_time.h` the RTC is never set. Serial logs (`LOG_*`) are at 115200 baud.

## Art

The cat's poses come from the sprite sheet `tools/reference/cat-sheet.png` (12 x 8 cells of 32 x 32: walk cycles front/side/back, sitting front/side/back, lying, curled up). [tools/cat_frames.py](tools/cat_frames.py) renders every frame at display resolution and writes `src/cat_frames.h` (enum, sizes, `extern` declarations) and `src/cat_frames.cpp` (the data) — generated and committed; don't edit by hand. Frames are 160 x 160, 1-bit, 3200 bytes each (~166 KB for 13 x 4); `cat.cpp` draws them 1:1 with `drawBitmap`.

```bash
uv run tools/cat_frames.py                                          # regenerate src/cat_frames.{h,cpp}
uv run tools/cat_frames.py --preview /path/to/preview.png           # + contact sheet of every frame (2x)
uv run tools/cat_frames.py --preview /path/to/preview.png --only sad  # preview just these; writes no code
```

Look at the preview after every art change before building; the script warns when a frame touches the edge (cropped).

How a pose is rendered (`pose()`): the sheet cell is mapped to colour classes, the inner layer of double-thick outlines becomes dark fur, it's upscaled 8x with EPX (pixel-art smoothing) and area-sampled to `S` = 5x the sheet (sitting cat ~70 x 95 px, about half the screen). Outer contour >= `CONTOUR` px, inner lines thinned by `LINE_THIN`, grey fur as 4x4 Bayer dither (`SHADE` levels out of 16). Eyes are found on the sheet and redrawn round with a highlight; expressions (`eyes_happy`, `eyes_closed`, `eyes_squeezed`, `eyes_lidded`, `brows`, `mouth_open`, `tears`) draw over them; sleeping poses use `eyes_happy(..., SLEEP_EYES)` (purring's ^ ^, lighter) with `put(..., eyes_from=<eyes-open twin>)`, since the sheet's closed eyes are too faint to detect. Loaf and curled-up cells (`CLEAN_HEAD_CELLS`) get a clean head from `Frame.head()`: below the eye line is redrawn with two tucked paws and a rounded chin, using the sitting head's proportions (`HEAD_*`); `face_points()` gives the matching nose/mouth/chin anchors. To rotate a finished cat (rolling), render it with `cat_image()` and transpose. Props are vector shapes drawn 4x supersampled (`Frame`), with dither fills for greys.

Poses are named sheet cells (`SIT_FRONT`, `SIT_BACK`, `WALK_BACK`, `CURLED_ASLEEP`, `LOAF_FRONT`, …; `(row, col, hflip, vflip, facing, quarter_turns)`). `f.put(spec, cx, dx, dy)` stands a pose on `FLOOR` with a dithered shadow; use the back-view cells too (sad turns its back, wet walks away). Animations are listed in `ANIMATIONS`, `FRAME_COUNT` (4) frames each; the header gets a `CatAnimation` enum and names from that list.

### Game Boy-style cat

A second, separate cat: a 64 x 64 chibi tabby drawn entirely by [tools/gb_cat.py](tools/gb_cat.py) from vector parts (no reference sheet), 1-bit with outlines and Bayer dither. Each state in `STATES` is a function of the frame number (`FRAMES` = 5). The script writes `tools/reference/gb-cat-sheet.png` (one row per state) and `src/gb_cat_frames.{h,cpp}` (`GbCatAnimation`, `gb_cat_frames`, 512 bytes a frame) — generated and committed; don't edit by hand. [src/demo.cpp](src/demo.cpp) plays every animation on the device at 2x (dial up/down: previous/next, press: pause).

```bash
uv run tools/gb_cat.py                                   # regenerate the sheet and src/gb_cat_frames.{h,cpp}
uv run tools/gb_cat.py --gif /path/to/anim.gif           # + every state animating side by side
uv run tools/gb_cat.py --preview /path/to/preview.png    # + labelled 3x contact sheet
```

## Code style: modules with opaque types

Same conventions as the user's Pebble C projects (`pebble` skill, `c-modules.md`), adapted to Arduino. Write C-style code in C++ files (M5Unified is C++, so modules are `.cpp`).

```
animal.ino        #include "src/app.h"; setup() → app_init(), loop() → app_loop(app); nothing else
src/app.cpp/.h    owns every module, connects their handlers
src/<name>.cpp/.h one feature each (display, button, sleep, …)
src/util.h        logging, guards, MIN/MAX/CLAMP
```

All code lives in `src/` (Arduino compiles `src/` recursively; other subfolders are ignored). Include siblings inside `src/` as `"name.h"`.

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
  if (interval_ms == 0) {
    LOG_ERROR("Ticker interval must be > 0");
    return NULL;
  }
  TickerRef ticker = (TickerRef)malloc(sizeof(struct Ticker));
  GUARD_NOT_NULL(ticker, "Failed to allocate Ticker");
  memset(ticker, 0, sizeof(struct Ticker));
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
- Allocate with `malloc` + `GUARD_NOT_NULL` + `memset(…, 0, …)` (cast the `malloc` result; this is C++). Structs hold only plain data and pointers.
- Validate options at the top of `_init` with `LOG_ERROR` and `return NULL`; free partial allocations on failure.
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
