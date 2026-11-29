# animal

Arduino sketch for the **M5Stack CoreInk** (ESP32-PICO-D4, 1.54" 200x200 e-ink). Board: `esp32:esp32:m5stack_coreink`, libraries: M5Unified + M5GFX.

## Build

`arduino-cli` isn't on PATH; use the one bundled with the Arduino IDE:

```bash
"/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli" compile \
  --fqbn "esp32:esp32:m5stack_coreink:PartitionScheme=default,CPUFreq=240,FlashMode=qio,FlashFreq=80,FlashSize=4M,UploadSpeed=1500000,LoopCore=1,EventsCore=1,DebugLevel=none,EraseFlash=none" \
  --build-path build .
```

## Art

Cat frames are drawn in code by [tools/cat_frames.py](tools/cat_frames.py) and written to `src/cat_frames.h` (generated, committed; don't edit by hand). Black lines on white, 1-bit, 100x100 px per frame.

```bash
uv run tools/cat_frames.py --preview /path/to/preview.png   # regenerate + preview on a 200x200 screen
```

Look at the preview after every art change before building.

**Every cat state follows `tools/reference/cat.png`** (git-ignored; Simon's Cat-style): head and body one rounded blob in 3/4 view, pointed ear mid-top + squarish ear top-right, big oval eyes with dot pupils, small mouth loop, front-leg lines, scalloped toes, fluffy tail lying on the ground to the left, hatched ground. Draw it, don't trace it. States change eyes, mouth, tail and props (hearts, Zzz…), never the silhouette; reuse `draw_cat()`.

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
- Global hardware/services (display, buttons, RTC, `M5` itself) get one owning module; keep the active instance in a `static s_<name>` and refuse a second `_init`.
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
