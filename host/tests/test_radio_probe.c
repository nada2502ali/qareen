// deps: (none: the routing rule is an inline in the profile header, read as source through a tiny program)
/* Which probe may read at the radio's chip select.
 *
 * Why this file exists: a manifest carries one radio_cs. On the T-Deck that pin is the SX1262's chip select, and the
 * CC1101 probe read a VERSION register there and accepted a plausible byte - so it measured a different chip and
 * would have called the answer a CC1101 the day the SX1262 probe let the board confirm. The rule is one inline
 * function, hb_radio_is_cc1101(), and this suite is what holds it to the boards the tree actually declares.
 *
 * The cases are the manifests, not inventions: t-embed-cc1101 claims a CC1101, t-deck claims an SX1262, t-embed
 * claims neither, and a board claiming both is a manifest this rule cannot resolve - one chip select, two chips -
 * so it answers no rather than picking one.
 */
#include <stdio.h>
#include "hb_board_profile.h"

static int checks, failures;

static void expect(const char *what, int got, int want)
{
    checks++;
    if (got != want) { printf("  FAIL %s (got %d, wanted %d)\n", what, got, want); failures++; }
}

int main(void)
{
    /* boards/manifests/t-embed-cc1101.json: HB_DEV_CC1101 | HB_DEV_PN532 | HB_DEV_IR | HB_DEV_ENCODER | HB_DEV_SD
     * | HB_DEV_FUEL_GAUGE */
    expect("t-embed-cc1101: the CC1101 probe may read at radio_cs",
           hb_radio_is_cc1101(HB_DEV_CC1101 | HB_DEV_PN532 | HB_DEV_IR | HB_DEV_ENCODER | HB_DEV_SD | HB_DEV_FUEL_GAUGE), 1);

    /* boards/manifests/t-deck.json: HB_DEV_SX1262 | HB_DEV_KEYBOARD | HB_DEV_TRACKBALL | HB_DEV_SD | HB_DEV_BATTERY */
    expect("t-deck: the CC1101 probe must not read at the SX1262's chip select",
           hb_radio_is_cc1101(HB_DEV_SX1262 | HB_DEV_KEYBOARD | HB_DEV_TRACKBALL | HB_DEV_SD | HB_DEV_BATTERY), 0);

    /* boards/manifests/t-embed.json: HB_DEV_ENCODER | HB_DEV_SD | HB_DEV_BATTERY - no radio at all */
    expect("t-embed: no radio is claimed, so no radio probe reads",
           hb_radio_is_cc1101(HB_DEV_ENCODER | HB_DEV_SD | HB_DEV_BATTERY), 0);

    expect("a board claiming both parts at one chip select is refused, not resolved",
           hb_radio_is_cc1101(HB_DEV_CC1101 | HB_DEV_SX1262), 0);

    expect("a board claiming nothing has no radio to probe", hb_radio_is_cc1101(0), 0);

    if (!failures) printf("test_radio_probe: %d checks, 0 failed\n", checks);
    return failures ? 1 : 0;
}
