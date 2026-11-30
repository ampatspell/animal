#include "demo.h"
#include "util.h"
#include <Arduino.h>

#define DEMO_FRAME_MS 400 // per frame; the CoreInk panel refreshes at most every ~320 ms
#define DEMO_LOOPS 2      // times each animation plays before the next one starts
#define DEMO_SIZE (GB_CAT_FRAME_WIDTH * 2) // frames are drawn at 2x
#define DEMO_STRIDE (DEMO_SIZE / 8)
#define DEMO_TOP 12       // the frame's top edge on the display
#define DEMO_NAME_TOP 150 // animation name, text size 2 (16 px tall)
#define DEMO_INFO_TOP 172 // "3/14", "paused": text size 1 (8 px tall)

// The animation on screen, kept in RTC memory through deep sleep (back to 0 on a cold boot).
RTC_DATA_ATTR static uint8_t s_animation;

// A nibble with every bit doubled (0b0101 -> 0b00110011), for scaling 1-bit rows up 2x.
static const uint8_t s_doubled[16] = {0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F,
                                      0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};

struct Demo {
  DeviceRef device;
  uint8_t animation;                       // GbCatAnimation on screen
  uint8_t frame;                           // its frame on screen
  uint8_t loops;                           // times it has played through
  bool paused;                             // automatic advance off
  bool started;                            // drawn at least once
  uint32_t drawn_ms;                       // millis() when the frame was drawn
  uint8_t pixels[DEMO_STRIDE * DEMO_SIZE]; // the frame at 2x, for drawBitmap
};

// Scales a frame up 2x into pixels (every pixel becomes 2 x 2). Rows MSB-first, 1 = black.
static void prv_scale(const uint8_t *frame, uint8_t *pixels) {
  for (int y = 0; y < GB_CAT_FRAME_HEIGHT; y++) {
    const uint8_t *in = frame + y * GB_CAT_FRAME_STRIDE;
    uint8_t *out = pixels + 2 * y * DEMO_STRIDE;
    for (int x = 0; x < GB_CAT_FRAME_STRIDE; x++) {
      out[2 * x] = s_doubled[in[x] >> 4];
      out[2 * x + 1] = s_doubled[in[x] & 0x0F];
    }
    memcpy(out + DEMO_STRIDE, out, DEMO_STRIDE);
  }
}

// Draws the current frame and, with label, the name and number under it, in one partial refresh.
static void prv_draw(DemoRef demo, bool label) {
  M5GFX *display = device_get_display(demo->device);
  int32_t center = display->width() / 2;
  prv_scale(gb_cat_frames[demo->animation][demo->frame], demo->pixels);

  display->startWrite();
  display->drawBitmap(center - DEMO_SIZE / 2, DEMO_TOP, demo->pixels, DEMO_SIZE, DEMO_SIZE, TFT_BLACK, TFT_WHITE);
  if (label) {
    display->fillRect(0, DEMO_NAME_TOP, display->width(), display->height() - DEMO_NAME_TOP, TFT_WHITE);
    display->setTextColor(TFT_BLACK, TFT_WHITE);
    display->setTextDatum(textdatum_t::top_center);
    display->setTextSize(2);
    display->drawString(gb_cat_animation_names[demo->animation], center, DEMO_NAME_TOP);
    char info[24];
    snprintf(info, sizeof(info), "%d/%d%s", demo->animation + 1, (int)GB_CAT_ANIMATION_COUNT,
             demo->paused ? "  paused" : "");
    display->setTextSize(1);
    display->drawString(info, center, DEMO_INFO_TOP);
  }
  display->endWrite(); // the panel refreshes what changed
  demo->drawn_ms = millis();
}

// Starts animation from its first frame and draws it with its label.
static void prv_show(DemoRef demo, uint8_t animation) {
  demo->animation = animation;
  demo->frame = 0;
  demo->loops = 0;
  s_animation = animation;
  LOG_INFO("Demo: %s (%d/%d)", gb_cat_animation_names[animation], animation + 1, (int)GB_CAT_ANIMATION_COUNT);
  prv_draw(demo, true);
}

static uint8_t prv_next(uint8_t animation) {
  return (uint8_t)((animation + 1) % GB_CAT_ANIMATION_COUNT);
}

static uint8_t prv_previous(uint8_t animation) {
  return (uint8_t)((animation + GB_CAT_ANIMATION_COUNT - 1) % GB_CAT_ANIMATION_COUNT);
}

DemoRef demo_init(DemoOptions options) {
  if (!options.device) {
    LOG_ERROR("Demo needs a device");
    return NULL;
  }

  DemoRef demo = (DemoRef)malloc(sizeof(struct Demo));
  GUARD_NOT_NULL(demo, "Failed to allocate Demo");
  memset(demo, 0, sizeof(struct Demo));
  demo->device = options.device;

  return demo;
}

void demo_update(DemoRef demo) {
  if (!demo) {
    return;
  }
  if (!demo->started) {
    demo->started = true;
    prv_show(demo, s_animation < GB_CAT_ANIMATION_COUNT ? s_animation : 0);
    return;
  }

  const DeviceButtons *buttons = device_get_buttons(demo->device);
  if (buttons->up->wasPressed()) {
    prv_show(demo, prv_previous(demo->animation));
    return;
  }
  if (buttons->down->wasPressed()) {
    prv_show(demo, prv_next(demo->animation));
    return;
  }
  if (buttons->press->wasPressed()) {
    demo->paused = !demo->paused;
    demo->loops = 0;
    LOG_INFO("Demo: %s", demo->paused ? "paused" : "playing");
    prv_draw(demo, true);
    return;
  }

  if (millis() - demo->drawn_ms < DEMO_FRAME_MS) {
    return;
  }
  demo->frame = (demo->frame + 1) % GB_CAT_FRAME_COUNT;
  if (demo->frame == 0 && !demo->paused && ++demo->loops >= DEMO_LOOPS) {
    prv_show(demo, prv_next(demo->animation));
    return;
  }
  prv_draw(demo, false);
}

void demo_deinit(DemoRef demo) {
  if (!demo) {
    return;
  }
  free(demo);
}
