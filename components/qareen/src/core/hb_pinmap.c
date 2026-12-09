#include "hb_pinmap.h"

/* The three groups that are the chip's own, not the board's:
 * - 26..32 are the SPI flash's lines (SPI0/SPI1) on every ESP32-S3 module.
 * - 0, 3, 45 and 46 are strapping pins, read at reset to choose the boot mode, the JTAG source and the VDD_SPI
 *   voltage. Driving one during boot changes how the chip comes up.
 * - 19 and 20 are the USB PHY's D- and D+, which is how the console is attached on these boards.
 * Each refusal names its group, so the caller can print why instead of a dead row. */
bool hb_pin_drivable(int pin, const char **why)
{
    const char *r = NULL;
    if (pin < 0 || pin > 48) r = "not a pin on this chip";
    else if (pin >= 26 && pin <= 32) r = "the SPI flash";
    else if (pin == 0 || pin == 3 || pin == 45 || pin == 46) r = "a strapping pin, read at boot";
    else if (pin == 19 || pin == 20) r = "the USB PHY";
    if (why) *why = r;
    return r == NULL;
}
