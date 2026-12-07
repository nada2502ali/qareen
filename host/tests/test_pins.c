// deps: ../../components/qareen/interfaces/hb_hal_pins.c
// A pin belongs to the board.
//
// Before N1 there was no table: hb_hal_gpio_config() accepted any pin 0..48 and
// the GPIO app offered the literal {4,5,6,7} on every board, which are the
// keyboard matrix on a Cardputer and the panel's reset, chip select and
// data/command lines on a T-Display S3. These assertions are the invariant the
// table exists for: a second claim is refused, a release by anyone but the holder
// is refused, and a role the board does not offer answers "no such pin".
#include <stdio.h>
#include <string.h>
#include "hb_hal.h"
#include "hb_board_profile.h"

static int s_pass, s_fail;

static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

int main(void)
{
    hb_hal_pin_reset();
    check("a fresh table has every pin free", hb_hal_pin_claimed(37) == false, true);

    // The board takes the pin at bring-up.
    check("the board claims its pin", hb_hal_pin_claim(37, "panel cs") == HB_OK, true);
    check("the pin reads as claimed", hb_hal_pin_claimed(37), true);
    check("the holder is named", strcmp(hb_hal_pin_owner(37), "panel cs") == 0, true);

    // A feature asking for the same pin is refused, and not silently handed it.
    check("a second claim is refused", hb_hal_pin_claim(37, "gpio") == HB_ERR_BUSY, true);
    check("the holder did not change", strcmp(hb_hal_pin_owner(37), "panel cs") == 0, true);

    // Only the holder can give it back.
    check("a stranger cannot release it", hb_hal_pin_release(37, "gpio") == HB_ERR_BUSY, true);
    check("still claimed after a refused release", hb_hal_pin_claimed(37), true);
    check("the holder can release it", hb_hal_pin_release(37, "panel cs") == HB_OK, true);
    check("free again", hb_hal_pin_claimed(37) == false, true);
    check("and claimable by a feature", hb_hal_pin_claim(37, "gpio") == HB_OK, true);
    check("released by its new holder", hb_hal_pin_release(37, "gpio") == HB_OK, true);

    // A role the board does not offer is an answer, not a crash and not a guess.
    int pin = 99;
    check("no free role on this board",
          hb_hal_pin_claim_role(HB_ROLE_GPIO_A, "gpio", &pin) == HB_ERR_NO_HW, true);
    check("a missing role leaves the pin unset", pin == -1, true);
    check("the role is not claimed either", hb_hal_pin_role_exists(HB_ROLE_GPIO_A), false);
    check("every role answers the same way", hb_hal_pin_role_exists(HB_ROLE_GPIO_D), false);

    // The lists the app reads: free count and who holds what.
    hb_hal_pin_reset();
    hb_hal_pin_claim(1, "i2c scl");
    hb_hal_pin_claim(2, "i2c sda");
    int free_pins[64];
    check("free count excludes the claimed", hb_hal_pin_free(free_pins, 64) == 47, true);
    int pins[8];
    const char *owners[8];
    check("claimed list counts them", hb_hal_pin_claimed_list(pins, owners, 8) == 2, true);
    check("claimed list names the holder", strcmp(owners[0], "i2c scl") == 0, true);
    check("claimed list gives the pin", pins[1] == 2, true);

    // Out of range is an argument error, not a claim on pin 0.
    check("pin -1 is refused", hb_hal_pin_claim(-1, "gpio") == HB_ERR_ARG, true);
    check("pin 49 is refused", hb_hal_pin_claim(49, "gpio") == HB_ERR_ARG, true);
    check("an empty owner is refused", hb_hal_pin_claim(3, "") == HB_ERR_ARG, true);

    // A caller reads entry 0 without first asking how many entries came back. With
    // nothing claimed, that slot used to hold whatever the stack had, and the GPIO
    // page followed it and died. The list now writes a terminator where it stopped.
    hb_hal_pin_reset();
    int none_pins[8] = { 0 };
    const char *none_owners[8] = { NULL };
    check("empty claimed list counts 0",
          hb_hal_pin_claimed_list(none_pins, none_owners, 8) == 0, true);
    check("empty claimed list writes a terminator", none_owners[0] == NULL, true);
    hb_hal_pin_claim(4, "spi mosi");
    check("one entry is followed by a terminator",
          hb_hal_pin_claimed_list(none_pins, none_owners, 8) == 1 && none_owners[1] == NULL, true);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
