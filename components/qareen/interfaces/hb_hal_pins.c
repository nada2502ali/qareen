// Who owns which pin.
//
// hb_hal_gpio_config() accepted any pin 0..48 and checked nothing, and the GPIO
// app offered pins {4,5,6,7} on every board. Those four are the keyboard matrix
// on a Cardputer, the panel's reset, chip select and data/command lines on a
// T-Display S3, the battery ADC and trackball input on a T-Deck: the same boot
// configures them for their real job and the app then drives them as if the
// header were empty. A permission says who the operator is, not what the pin is
// already doing (N1).
//
// So the board owns a table. Bring-up claims every pin the profile names, the
// HAL refuses a pin that is claimed, and the app is a client of the table: it
// offers the free ones and, when there are none, says which pins are held and by
// what. This file has no ESP-IDF dependency on purpose, so the host build can
// render the same list the device would show.
#include "hb_hal.h"
#include "hb_board_profile.h"
#include <stdio.h>
#include <string.h>
#ifdef HB_HOST_BUILD
#include <stdlib.h>
#endif

#define HB_PIN_TABLE 49
#define HB_PIN_OWNER_LEN 14

static char s_owner[HB_PIN_TABLE][HB_PIN_OWNER_LEN];

void hb_hal_pin_reset(void)
{
    memset(s_owner, 0, sizeof s_owner);
}

hb_result_t hb_hal_pin_claim(int pin, const char *owner)
{
    if (pin < 0 || pin >= HB_PIN_TABLE || !owner || !owner[0]) return HB_ERR_ARG;
    if (s_owner[pin][0]) return HB_ERR_BUSY;
    snprintf(s_owner[pin], sizeof s_owner[pin], "%s", owner);
    return HB_OK;
}

hb_result_t hb_hal_pin_release(int pin, const char *owner)
{
    if (pin < 0 || pin >= HB_PIN_TABLE || !owner) return HB_ERR_ARG;
    /* Only the holder can give a pin back, and the comparison is the owner
     * string, the way a pinmux compares it: a release by anyone else is refused
     * rather than silently freeing a pin another feature is using. */
    if (!s_owner[pin][0]) return HB_OK;
    if (strcmp(s_owner[pin], owner) != 0) return HB_ERR_BUSY;
    s_owner[pin][0] = 0;
    return HB_OK;
}

bool hb_hal_pin_claimed(int pin)
{
    return pin >= 0 && pin < HB_PIN_TABLE && s_owner[pin][0] != 0;
}

const char *hb_hal_pin_owner(int pin)
{
    return hb_hal_pin_claimed(pin) ? s_owner[pin] : NULL;
}

int hb_hal_pin_free(int *out, int max)
{
    int n = 0;
    for (int p = 0; p < HB_PIN_TABLE; p++) {
        if (s_owner[p][0]) continue;
        if (out && n < max) out[n] = p;
        n++;
    }
    return n;
}

int hb_hal_pin_claimed_list(int *pins, const char **owners, int max)
{
    int n = 0;
    for (int p = 0; p < HB_PIN_TABLE && n < max; p++) {
        if (!s_owner[p][0]) continue;
        if (pins) pins[n] = p;
        if (owners) owners[n] = s_owner[p];
        n++;
    }
    /* Terminate what was filled. The caller reads entry 0 whenever the list is
     * non-empty and used to read it unconditionally: with nothing claimed, that
     * slot held whatever was on the stack, and one render of the GPIO page with an
     * empty table followed the garbage pointer and died. A list function that
     * fills fewer entries than the caller asked for has to say where it stopped. */
    if (owners && n < max) owners[n] = NULL;
    if (pins && n < max) pins[n] = -1;
    return n;
}

/* Which pin a claimable role is on this board, or -1.
 *
 * None of the boards we build for has a spare header pin that the profile does
 * not already use: on a Cardputer the exposed pins are the keyboard matrix, on a
 * T-Display S3 they are the panel's reset, chip select and data/command lines, on
 * a T-Deck they are the battery ADC and the trackball. Saying so is the point -
 * -1 is an answer, and it is the honest one. A board that does expose a spare pin
 * adds it here against its own id, and nothing else in the tree changes. */
static int16_t role_pin(hb_pin_role_t r)
{
    (void)r;
    return -1;
}

const char *hb_role_name(hb_pin_role_t r)
{
    switch (r) {
    case HB_ROLE_GPIO_A: return "A";
    case HB_ROLE_GPIO_B: return "B";
    case HB_ROLE_GPIO_C: return "C";
    case HB_ROLE_GPIO_D: return "D";
    case HB_ROLE__COUNT: break;
    }
    return "?";
}

bool hb_hal_pin_role_exists(hb_pin_role_t r)
{
    return role_pin(r) >= 0;
}

hb_result_t hb_hal_pin_claim_role(hb_pin_role_t r, const char *owner, int *pin)
{
    if (pin) *pin = -1;
    if (r < 0 || r >= HB_ROLE__COUNT) return HB_ERR_ARG;
#ifdef HB_HOST_BUILD
    /* The harness knob. A board profile that names no GPIO role leaves app_gpio on
     * its "no free pin" page, so the Drive and Read callbacks cannot be entered by
     * any scene we have - which is how Q80 and Q81 stayed invisible. HB_FREE_PINS=1
     * gives the four GPIO roles pins 4..7 in the host build only; the device build
     * has no such path. */
    if (getenv("HB_FREE_PINS") && r >= HB_ROLE_GPIO_A && r <= HB_ROLE_GPIO_D) {
        const int hp = 4 + (int)(r - HB_ROLE_GPIO_A);
        const hb_result_t hc = hb_hal_pin_claim(hp, owner);
        if (hc == HB_OK && pin) *pin = hp;
        return hc;
    }
#endif
    const int p = role_pin(r);
    if (p < 0) return HB_ERR_NO_HW;
    const hb_result_t c = hb_hal_pin_claim(p, owner);
    if (c == HB_OK && pin) *pin = p;
    return c;
}

hb_result_t hb_hal_pin_release_role(hb_pin_role_t r, const char *owner)
{
    const int p = role_pin(r);
    if (p < 0) return HB_ERR_NO_HW;
    return hb_hal_pin_release(p, owner);
}
