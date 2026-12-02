#include "device.h"
#include "util.h"
#include <M5Unified.h>
#include <esp_sleep.h>

#define SERIAL_BAUD 115200         // LOG_* output; M5Unified leaves Serial off unless asked
#define WAKE_PIN GPIO_NUM_38       // dial press (M5.BtnB), active low
#define POWER_HOLD_PIN GPIO_NUM_12 // keeps the CoreInk powered on battery; latched high through deep sleep

#define DEVICE_FULL_REFRESH_PASSES 2 // see device_full_refresh: the first may show the previous screen

#define BUTTON_LOG 0 // log every button press and release

struct Device {
  DeviceWake wake;
  DeviceButtons buttons;
  ClockRef clock;
  PowerRef power; // owned by the device
};

#if BUTTON_LOG
static void prv_log_button(m5::Button_Class *button, const char *name) {
  if (button->wasPressed()) {
    LOG_INFO("Button %s pressed", name);
  }
  if (button->wasReleased()) {
    LOG_INFO("Button %s released", name);
  }
}
#endif

static void prv_wait_for_dial_release(void) {
  while (M5.BtnB.isPressed()) {
    M5.delay(10);
    M5.update();
  }
}

// Deep-sleeps until the dial is pressed (WAKE_PIN low) or wake_after_s passes (0: no timer); never returns if it
// worked: waking restarts the sketch. POWER_HOLD_PIN stays latched high while asleep so a board on battery doesn't
// switch itself off. Let the display finish and the dial be released first, or it wakes immediately. Returns if the
// wake-up can't be armed.
static void prv_deep_sleep(uint32_t wake_after_s) {
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  if (esp_sleep_enable_ext0_wakeup(WAKE_PIN, 0) != ESP_OK) {
    LOG_ERROR("GPIO%d can't wake from deep sleep", (int)WAKE_PIN);
    return;
  }
  if (wake_after_s > 0 && esp_sleep_enable_timer_wakeup((uint64_t)wake_after_s * 1000000ULL) != ESP_OK) {
    LOG_ERROR("Can't arm the %lu s wake-up timer", (unsigned long)wake_after_s);
    return;
  }
  gpio_hold_en(POWER_HOLD_PIN);
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}

// Call early on boot (after M5.begin()): releases the latch prv_deep_sleep put on POWER_HOLD_PIN so it can be
// driven again. Returns what woke this boot.
static DeviceWake prv_woke_from_deep_sleep(void) {
  gpio_hold_dis(POWER_HOLD_PIN);
  gpio_deep_sleep_hold_dis();
  switch (esp_sleep_get_wakeup_cause()) {
  case ESP_SLEEP_WAKEUP_EXT0:
    return DEVICE_WAKE_BUTTON;
  case ESP_SLEEP_WAKEUP_TIMER:
    return DEVICE_WAKE_TIMER;
  default:
    return DEVICE_WAKE_NONE;
  }
}

DeviceRef device_init(void) {
  auto cfg = M5.config();
  cfg.serial_baudrate = SERIAL_BAUD;
  // Only a cold boot clears the e-ink (M5.begin does it with a full, flashing refresh). A timer wake-up mustn't touch
  // it, and after a dial wake-up it shows what was drawn before the idle sleep (the game redraws over it).
  cfg.clear_display = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED;
  M5.begin(cfg);
  M5.Display.setEpdMode(epd_mode_t::epd_fastest);

  ALLOC_REF(DeviceRef, device);
  device->buttons = DeviceButtons{
      .up = &M5.BtnA,
      .press = &M5.BtnB,
      .down = &M5.BtnC,
      .top = &M5.BtnEXT,
      .power = &M5.BtnPWR,
  };
  device->wake = prv_woke_from_deep_sleep();

  if (device->wake == DEVICE_WAKE_BUTTON) {
    M5.update();
    prv_wait_for_dial_release(); // the press that woke us shouldn't count as a new one
  }

  device->clock = clock_init();
  GUARD_INIT(device->clock, device_deinit, device);

  clock_log(device->clock);
  device->power = power_init(PowerOptions{.clock = device->clock});
  GUARD_INIT(device->power, device_deinit, device);

  return device;
}

DeviceWake device_get_wake(DeviceRef device) {
  if (!device) {
    return DEVICE_WAKE_NONE;
  }
  return device->wake;
}

ClockRef device_get_clock(DeviceRef device) {
  if (!device) {
    return NULL;
  }
  return device->clock;
}

PowerRef device_get_power(DeviceRef device) {
  if (!device) {
    return NULL;
  }
  return device->power;
}

const DeviceButtons *device_get_buttons(DeviceRef device) {
  if (!device) {
    return NULL;
  }
  return &device->buttons;
}

M5GFX *device_get_display(DeviceRef device) {
  if (!device) {
    return NULL;
  }
  return &M5.Display;
}

DeviceSize device_get_display_size(DeviceRef device) {
  if (!device) {
    return DeviceSize{};
  }
  return DeviceSize{.width = (uint16_t)M5.Display.width(), .height = (uint16_t)M5.Display.height()};
}

void device_full_refresh(DeviceRef device, DeviceDrawHandler draw, void *context) {
  if (!device) {
    return;
  }
  M5.Display.waitDisplay(); // let a fast refresh still on its way finish first
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  // Twice: the fast mode alternates between the panel's two frame buffers, and on the switch to quality the driver has
  // to guess which one the panel is on; when it guesses wrong, the first quality refresh shows the other buffer (the
  // screen from before). Once in quality mode the panel uses one buffer, so the second refresh always shows this one.
  for (uint8_t pass = 0; pass < DEVICE_FULL_REFRESH_PASSES; pass++) {
    M5.Display.startWrite();
    M5.Display.fillScreen(TFT_WHITE);
    if (draw) {
      draw(context);
    }
    M5.Display.endWrite();
    M5.Display.waitDisplay();
  }
  M5.Display.setEpdMode(epd_mode_t::epd_fastest);
}

void device_fastest_refresh(DeviceRef device) {
  if (!device) {
    return;
  }
  M5.Display.setEpdMode(epd_mode_t::epd_fastest);
}

void device_update(DeviceRef device) {
  if (!device) {
    return;
  }
  M5.update();
#if BUTTON_LOG
  prv_log_button(device->buttons.up, "up");
  prv_log_button(device->buttons.press, "press");
  prv_log_button(device->buttons.down, "down");
  prv_log_button(device->buttons.top, "top");
  prv_log_button(device->buttons.power, "power");
#endif
  power_update(device->power);
}

void device_delay(DeviceRef device, uint32_t ms) {
  if (!device) {
    return;
  }
  M5.delay(ms);
}

bool device_deep_sleep(DeviceRef device, uint32_t wake_after_s) {
  if (!device) {
    return false;
  }
  M5.Display.waitDisplay();
  prv_wait_for_dial_release();
  Serial.flush(); // send the line before the UART powers down
  prv_deep_sleep(wake_after_s);
  LOG_ERROR("Deep sleep failed"); // only reached if the wake-up couldn't be armed
  return false;
}

void device_deinit(DeviceRef device) {
  if (!device) {
    return;
  }
  power_deinit(device->power);
  clock_deinit(device->clock);
  free(device);
}
