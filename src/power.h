#pragma once

#include <driver/gpio.h>

// Light-sleeps the CPU until `pin` reads low (an active-low button such as the CoreInk dial). RAM, timers and the
// e-ink image survive; returns once woken. Let the display finish refreshing first (M5.Display.waitDisplay()).
// If the pin is already low it returns almost immediately, so wait for the button's release before calling.
void power_light_sleep_until_low(gpio_num_t pin);
