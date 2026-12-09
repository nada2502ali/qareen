#pragma once
#include <stdbool.h>
#include <stddef.h>

/* Q421 closed: the pins a board cannot lend to an application.
 *
 * hb_hal_gpio_config()/write()/read() refused only pin < 0 or pin > 48, which is the shape of a pin number and not
 * a question about the board: the SPI flash, the strapping pins and the USB PHY are inside that range, and driving
 * any of them from a menu row takes the device's own boot or storage away from it. The rule lives here rather than
 * in the device HAL so a host suite can hold it.
 *
 * What this does not cover: the pins a particular board's manifest claims (keyboard, panel, radio) are a board
 * question and stay with hb_hal_pin_claimed(); and GPIO 33-37 depend on whether the module carries octal PSRAM,
 * which differs between modules of the same chip, so they are not asserted here. */
bool hb_pin_drivable(int pin, const char **why);
