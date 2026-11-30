#include "device.h"
#include "power.h"
#include "util.h"
#include <M5Unified.h>

#define SERIAL_BAUD 115200         // LOG_* output; M5Unified leaves Serial off unless asked
#define WAKE_PIN GPIO_NUM_38       // dial press (M5.BtnB), active low
#define POWER_HOLD_PIN GPIO_NUM_12 // keeps the CoreInk powered on battery; latched high through deep sleep

struct Device {
  bool woke;
  ClockRef clock; // NULL if the RTC is missing
};

static DeviceRef s_device;

static void prv_wait_for_dial_release(void) {
  while (M5.BtnB.isPressed()) {
    M5.delay(10);
    M5.update();
  }
}

DeviceRef device_init(void) {
  if (s_device) {
    LOG_ERROR("Device already active");
    return NULL;
  }

  auto cfg = M5.config();
  cfg.serial_baudrate = SERIAL_BAUD;
  M5.begin(cfg);

  DeviceRef device = (DeviceRef)malloc(sizeof(struct Device));
  GUARD_NOT_NULL(device, "Failed to allocate Device");
  memset(device, 0, sizeof(struct Device));

  device->woke = power_woke_from_deep_sleep(POWER_HOLD_PIN);
  LOG_INFO("%s", device->woke ? "Waking from deep sleep" : "Starting");
  if (device->woke) {
    M5.update();
    prv_wait_for_dial_release(); // the press that woke us shouldn't count as a new one
  }

  device->clock = clock_init();
  clock_log(device->clock);

  s_device = device;
  return device;
}

bool device_get_woke(DeviceRef device) {
  if (!device) {
    return false;
  }
  return device->woke;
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

M5GFX *device_get_display(DeviceRef device) {
  if (!device) {
    return NULL;
  }
  return &M5.Display;
}

void device_full_refresh(DeviceRef device, DeviceDrawHandler draw, void *context) {
  if (!device) {
    return;
  }
  M5.Display.setEpdMode(epd_mode_t::epd_quality);
  M5.Display.startWrite();
  M5.Display.fillScreen(TFT_WHITE);
  if (draw) {
    draw(context);
  }
  M5.Display.endWrite();
  M5.Display.waitDisplay();
  M5.Display.setEpdMode(epd_mode_t::epd_fastest);
}

void device_update(DeviceRef device) {
  if (!device) {
    return;
  }
  M5.update();
}

void device_delay(DeviceRef device, uint32_t ms) {
  if (!device) {
    return;
  }
  M5.delay(ms);
}

bool device_sleep(DeviceRef device) {
  if (!device) {
    return false;
  }
  M5.Display.waitDisplay();
  prv_wait_for_dial_release();
  LOG_INFO("Deep sleep until the dial is pressed");
  Serial.flush(); // send the line before the UART powers down
  power_deep_sleep_until_low(WAKE_PIN, POWER_HOLD_PIN);
  LOG_ERROR("Deep sleep failed"); // only reached if the wake-up couldn't be armed
  return false;
}

void device_deinit(DeviceRef device) {
  if (!device) {
    return;
  }
  clock_deinit(device->clock);
  if (s_device == device) {
    s_device = NULL;
  }
  free(device);
}
