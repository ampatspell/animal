#pragma once

#include <driver/gpio.h>
#include <stdbool.h>

// Deep-sleeps until `pin` reads low (an active-low RTC GPIO, such as the CoreInk dial press on GPIO38); never
// returns: waking restarts the sketch from setup(), with RAM lost except RTC_DATA_ATTR variables. The e-ink keeps
// its image. `hold_pin` (the CoreInk's power hold, GPIO12) stays latched high while asleep so a board running on
// battery doesn't switch itself off; pass GPIO_NUM_NC for none. Let the display finish refreshing first
// (M5.Display.waitDisplay()), and wait for the button's release, or the pin wakes it immediately.
void power_deep_sleep_until_low(gpio_num_t pin, gpio_num_t hold_pin);

// Call early on boot (after M5.begin()): releases the latch power_deep_sleep_until_low put on `hold_pin`, so the pin
// can be driven again. Returns true if this boot is a wake-up from that sleep (the pin went low).
bool power_woke_from_deep_sleep(gpio_num_t hold_pin);
