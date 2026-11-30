#include "power.h"
#include "util.h"
#include <esp_sleep.h>

void power_deep_sleep_until_low(gpio_num_t pin, gpio_num_t hold_pin) {
  if (esp_sleep_enable_ext0_wakeup(pin, 0) != ESP_OK) {
    LOG_ERROR("GPIO%d can't wake from deep sleep", (int)pin);
    return;
  }
  if (hold_pin != GPIO_NUM_NC) {
    gpio_hold_en(hold_pin);
    gpio_deep_sleep_hold_en();
  }
  esp_deep_sleep_start();
}

bool power_woke_from_deep_sleep(gpio_num_t hold_pin) {
  if (hold_pin != GPIO_NUM_NC) {
    gpio_hold_dis(hold_pin);
    gpio_deep_sleep_hold_dis();
  }
  return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0;
}
