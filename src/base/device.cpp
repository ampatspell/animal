#include "device.h"
#include "util.h"
#include <M5Unified.h>
#include <esp_sleep.h>

#define SERIAL_BAUD 115200         // LOG_* output; M5Unified leaves Serial off unless asked
#define WAKE_PIN GPIO_NUM_38       // dial press (M5.BtnB), active low
#define POWER_HOLD_PIN GPIO_NUM_12 // keeps the CoreInk powered on battery; latched high through deep sleep

// Charging estimate (see device_is_charging); tune on the board with the BATTERY_LOG lines.
#define BATTERY_SAMPLE_MS 60000 // one voltage sample a minute
#define BATTERY_SAMPLES 5       // history kept: ~5 minutes
#define BATTERY_READS 8         // ADC reads averaged per sample
#define BATTERY_ON_USB_MV 4180  // at or above: on USB power, charging or topping off
#define BATTERY_RISE_MV 15      // a rise this big across the history means charging

#define DEVICE_FULL_REFRESH_PASSES 2 // see device_full_refresh: the first may show the previous screen

#define BATTERY_LOG 1 // log every sample
#define BUTTON_LOG 0  // log every button press and release

struct Device {
  DeviceWake wake;
  DeviceButtons buttons;
  ClockRef clock;
  int16_t battery_mv[BATTERY_SAMPLES]; // ring of voltage samples, mV
  uint8_t battery_count;               // samples taken, up to BATTERY_SAMPLES
  uint8_t battery_next;                // ring slot for the next sample
  uint32_t battery_sampled_ms;         // millis() of the last sample
};

// Averaged battery voltage in mV; <= 0 if it can't be read.
static int16_t prv_read_battery_mv(void) {
  int32_t sum = 0;
  for (int i = 0; i < BATTERY_READS; i++) {
    int16_t mv = M5.Power.getBatteryVoltage();
    if (mv <= 0) {
      return mv;
    }
    sum += mv;
  }
  return (int16_t)(sum / BATTERY_READS);
}

static int16_t prv_battery_newest(DeviceRef device) {
  return device->battery_mv[(device->battery_next + BATTERY_SAMPLES - 1) % BATTERY_SAMPLES];
}

static int16_t prv_battery_oldest(DeviceRef device) {
  return device->battery_mv[device->battery_count < BATTERY_SAMPLES ? 0 : device->battery_next];
}

static void prv_sample_battery(DeviceRef device) {
  device->battery_sampled_ms = millis();
  int16_t mv = prv_read_battery_mv();
  if (mv <= 0) {
    LOG_ERROR("Battery voltage can't be read");
    return;
  }
  device->battery_mv[device->battery_next] = mv;
  device->battery_next = (device->battery_next + 1) % BATTERY_SAMPLES;
  if (device->battery_count < BATTERY_SAMPLES) {
    device->battery_count++;
  }
#if BATTERY_LOG
  device_log_battery_state(device);
#endif
}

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
  prv_sample_battery(device);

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

int8_t device_get_battery_level(DeviceRef device) {
  if (!device) {
    return -1;
  }
  int32_t level = M5.Power.getBatteryLevel(); // negative on errors / unsupported boards
  if (level < 0) {
    return -1;
  }
  return (int8_t)CLAMP(level, 0, 100);
}

bool device_is_charging(DeviceRef device) {
  if (!device || device->battery_count == 0) {
    return false;
  }
  int16_t newest = prv_battery_newest(device);
  if (newest >= BATTERY_ON_USB_MV) {
    return true;
  }
  return device->battery_count >= 2 && newest - prv_battery_oldest(device) >= BATTERY_RISE_MV;
}

DeviceBatteryState device_get_battery_state(DeviceRef device) {
  if (!device) {
    return DeviceBatteryState{.voltage_mv = 0, .level = -1, .charging = false};
  }
  return DeviceBatteryState{
      .voltage_mv = device->battery_count > 0 ? prv_battery_newest(device) : (int16_t)0,
      .level = device_get_battery_level(device),
      .charging = device_is_charging(device),
  };
}

void device_log_battery_state(DeviceRef device) {
  if (!device) {
    return;
  }
  DeviceBatteryState state = device_get_battery_state(device);
  LOG_INFO("Battery %d mV, %d%%, charging: %s", state.voltage_mv, state.level, state.charging ? "yes" : "no");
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
  if (millis() - device->battery_sampled_ms >= BATTERY_SAMPLE_MS) {
    prv_sample_battery(device);
  }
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
  clock_deinit(device->clock);
  free(device);
}
