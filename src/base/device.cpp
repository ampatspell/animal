#include "device.h"
#include "util.h"
#include <M5Unified.h>
#include <esp_sleep.h>

#define SERIAL_BAUD 115200         // LOG_* output; M5Unified leaves Serial off unless asked
#define WAKE_PIN GPIO_NUM_38       // dial press (M5.BtnB), active low
#define POWER_HOLD_PIN GPIO_NUM_12 // keeps the CoreInk powered on battery; latched high through deep sleep

// Charging estimate (see device_is_charging); tune on the board with the BATTERY_LOG lines.
// One voltage sample a minute while awake, and one on every boot (a timer wake-up every 10 minutes while asleep) if
// the newest is a minute old.
#define BATTERY_SAMPLE_MS 60000
// On boot, a sample this much short of a minute old counts as a minute old: the clock has whole seconds.
#define BATTERY_BOOT_SLACK_MS 5000
// Charging: the voltage rose by BATTERY_RISE_MV since the newest sample at least BATTERY_RISE_WINDOW_S older (5
// minutes while awake, the one before the sleep while asleep). Compared with a recent sample, not the oldest kept, so
// a drop after unplugging ends it at the next sample.
#define BATTERY_RISE_WINDOW_S 300
#define BATTERY_RISE_MV 15
// Charging too at or above this: on USB the reading is ~4.30-4.32 V, a full battery off USB settles at ~4.23 V (it
// reads above this for a few minutes after unplugging).
#define BATTERY_ON_USB_MV 4280
// The charge, linear between these (a full battery rests at ~4.23 V on this board).
#define BATTERY_EMPTY_MV 3300
#define BATTERY_FULL_MV 4200
// A history whose newest sample is older than this is dropped: more than the runloop's 10 minutes between timer
// wake-ups, so it carries on through them, but not through a long time without (sleep off, or no wake-ups).
#define BATTERY_STALE_S 1500
#define BATTERY_SAMPLES 8 // history kept: enough to reach BATTERY_RISE_WINDOW_S back at a sample a minute
#define BATTERY_READS 8   // ADC reads averaged per sample

#define DEVICE_FULL_REFRESH_PASSES 2 // see device_full_refresh: the first may show the previous screen

#define BATTERY_LOG 1 // log every sample
#define BUTTON_LOG 0  // log every button press and release

// One battery voltage sample.
typedef struct {
  int16_t mv; // mV
  uint32_t s; // clock_get_seconds when it was taken; 0: unknown
} BatterySample;

// The battery voltage samples, for device_is_charging. Kept in RTC memory, so the history carries on through deep sleep
// (every wake-up restarts the sketch), and a rise shows up while the board sleeps too. Zeroed on power-on and reset.
typedef struct {
  BatterySample samples[BATTERY_SAMPLES]; // ring
  uint8_t count;                          // samples taken, up to BATTERY_SAMPLES
  uint8_t next;                           // ring slot for the next sample
} BatteryHistory;

RTC_DATA_ATTR static BatteryHistory s_battery_history;

struct Device {
  DeviceWake wake;
  DeviceButtons buttons;
  ClockRef clock;
  BatteryHistory *battery;     // s_battery_history
  uint32_t battery_sampled_ms; // millis() of the newest sample (earlier than boot if it was taken before a sleep)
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

// The sample `back` before the newest (0: the newest). There must be more than `back` samples.
static BatterySample prv_battery_sample(DeviceRef device, uint8_t back) {
  BatteryHistory *history = device->battery;
  return history->samples[(history->next + 2 * BATTERY_SAMPLES - 1 - back) % BATTERY_SAMPLES];
}

static void prv_sample_battery(DeviceRef device) {
  device->battery_sampled_ms = millis();
  int16_t mv = prv_read_battery_mv();
  if (mv <= 0) {
    LOG_ERROR("Battery voltage can't be read");
    return;
  }
  BatteryHistory *history = device->battery;
  history->samples[history->next] = BatterySample{.mv = mv, .s = clock_get_seconds(device->clock)};
  history->next = (history->next + 1) % BATTERY_SAMPLES;
  if (history->count < BATTERY_SAMPLES) {
    history->count++;
  }
#if BATTERY_LOG
  device_log_battery_state(device);
#endif
}

// On boot: carries on with the history from before the sleep. Takes a sample now only if the newest is about a minute
// old (BATTERY_BOOT_SLACK_MS) or there is none; otherwise schedules the next one a minute after it. Drops a stale
// history first.
static void prv_start_battery(DeviceRef device) {
  BatteryHistory *history = device->battery;
  uint32_t now_s = clock_get_seconds(device->clock);
  uint32_t newest_s = history->count > 0 ? prv_battery_sample(device, 0).s : 0;
  if (history->count > 0 && (now_s == 0 || newest_s == 0 || now_s < newest_s || now_s - newest_s > BATTERY_STALE_S)) {
    *history = BatteryHistory{}; // can't tell how old it is, or too old to say anything about now
  }
  uint32_t age_ms = history->count > 0 ? (now_s - newest_s) * 1000 : BATTERY_SAMPLE_MS;
  if (age_ms + BATTERY_BOOT_SLACK_MS >= BATTERY_SAMPLE_MS) {
    prv_sample_battery(device);
  } else {
    device->battery_sampled_ms = millis() - age_ms; // the next sample in device_update, a minute after the newest
#if BATTERY_LOG
    device_log_battery_state(device);
#endif
  }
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
  device->battery = &s_battery_history;
  prv_start_battery(device);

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
  int32_t mv = device->battery->count > 0 ? prv_battery_sample(device, 0).mv : prv_read_battery_mv();
  if (mv <= 0) {
    return -1;
  }
  int32_t level = (mv - BATTERY_EMPTY_MV) * 100 / (BATTERY_FULL_MV - BATTERY_EMPTY_MV);
  return (int8_t)CLAMP(level, 0, 100);
}

bool device_is_charging(DeviceRef device) {
  if (!device || device->battery->count == 0) {
    return false;
  }
  BatterySample newest = prv_battery_sample(device, 0);
  if (newest.mv >= BATTERY_ON_USB_MV) {
    return true;
  }
  if (newest.s == 0) {
    return false; // the clock isn't set: can't tell how far apart the samples are
  }
  for (uint8_t back = 1; back < device->battery->count; back++) {
    BatterySample older = prv_battery_sample(device, back);
    if (older.s == 0 || older.s > newest.s) {
      return false;
    }
    if (newest.s - older.s >= BATTERY_RISE_WINDOW_S) {
      return newest.mv - older.mv >= BATTERY_RISE_MV;
    }
  }
  return false; // no sample old enough yet
}

DeviceBatteryState device_get_battery_state(DeviceRef device) {
  if (!device) {
    return DeviceBatteryState{.voltage_mv = 0, .level = -1, .charging = false};
  }
  return DeviceBatteryState{
      .voltage_mv = device->battery->count > 0 ? prv_battery_sample(device, 0).mv : (int16_t)0,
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
