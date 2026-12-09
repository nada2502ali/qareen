// deps: ../../components/qareen/src/core/hb_pinmap.c
// Q421 closed: a pin number that is inside the chip's range is not a pin the board can lend.
//
// The GPIO menu offered every pin from 0 to 48, so the flash's own lines, the strapping pins and the USB PHY were
// one press away from being driven. Each case below is a pin the pre-fix range check accepted and this rule refuses,
// with the group it belongs to; the free pins are here so a rule that refuses everything fails too.
#include <stdio.h>
#include <string.h>
#include "hb_pinmap.h"

static int passed, failed;
static void check(const char *what, int ok)
{
    if (ok) passed++;
    else { failed++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    struct { int pin; const char *why; } refused[] = {
        { 26, "the SPI flash" }, { 27, "the SPI flash" }, { 28, "the SPI flash" }, { 29, "the SPI flash" },
        { 30, "the SPI flash" }, { 31, "the SPI flash" }, { 32, "the SPI flash" },
        { 0, "a strapping pin, read at boot" }, { 3, "a strapping pin, read at boot" },
        { 45, "a strapping pin, read at boot" }, { 46, "a strapping pin, read at boot" },
        { 19, "the USB PHY" }, { 20, "the USB PHY" },
        { -1, "not a pin on this chip" }, { 49, "not a pin on this chip" },
    };
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        const char *why = NULL;
        char what[96];
        snprintf(what, sizeof what, "pin %d is refused as %s", refused[i].pin, refused[i].why);
        check(what, !hb_pin_drivable(refused[i].pin, &why) && why && !strcmp(why, refused[i].why));
    }
    const int free_pins[] = { 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 21, 22, 23, 24, 25,
                              33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 47, 48 };
    for (size_t i = 0; i < sizeof free_pins / sizeof free_pins[0]; i++) {
        const char *why = "unset";
        char what[64];
        snprintf(what, sizeof what, "pin %d is drivable", free_pins[i]);
        check(what, hb_pin_drivable(free_pins[i], &why) && why == NULL);
    }
    printf("pinmap: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
