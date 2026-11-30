#include "power.h"
#include "util.h"
#include <esp_sleep.h>

void power_light_sleep_until_low(gpio_num_t pin) {
  gpio_wakeup_enable(pin, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  if (esp_light_sleep_start() != ESP_OK) {
    LOG_ERROR("Light sleep failed");
  }
  gpio_wakeup_disable(pin);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
}
