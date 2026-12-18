// deps: ../../components/qareen/src/core/hb_caps.c ../../components/qareen/boards/hb_board_profile.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
/* What the harness says a board has, against what that board's manifest says.
 *
 * Why this file exists: the render harness used to answer from its own table, s_host[], and that table had drifted
 * from the manifests in four of six rows. check_board_manifest.py compared membership, so the drift passed every
 * gate while frames were drawn of parts a board does not have and withheld rows it does have. The table is gone and
 * the answer now comes from the generated profile table; this suite is the behavioural half - it asks the same
 * question the launcher asks, with HB_BOARD set, and compares the answer to the manifest's own bits.
 *
 * The expected values below are the manifests' bits as of this change, and the manifest is their owner: when a
 * manifest changes, this file changes with it, which is the point of naming the claim in a test rather than reading
 * it twice. The comments say which manifest line each expectation is, so a reader can check one against the other.
 *
 * What it cannot see: whether a manifest's bits are true of the board. Only the board can say that.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hb_caps.h"
#include "hb_board_profile.h"

static int checks, failures;

static void expect(const char *what, int ok)
{
    checks++;
    if (!ok) { printf("  FAIL %s\n", what); failures++; }
}

static const hb_caps_t *for_board(const char *id)
{
    setenv("HB_BOARD", id, 1);
    return hb_caps_active();
}

int main(void)
{
    /* boards/manifests/cardputer.json: keyboard, SD and battery. No IR part is declared, and the harness used to
     * give it one - which drew the IR page on a board whose manifest says it has no IR. */
    const hb_caps_t *cap = for_board("cardputer");
    expect("cardputer: the panel is the manifest's 240x135", cap && cap->width == 240 && cap->height == 135);
    expect("cardputer: the keyboard is claimed", hb_caps_has(HB_DEV_KEYBOARD));
    expect("cardputer: no IR part is claimed - no manifest declares one on this board", !hb_caps_has(HB_DEV_IR));

    /* boards/manifests/t-embed-cc1101.json: CC1101, PN532, IR, encoder, SD and the BQ27220 fuel gauge the vendor
     * names (docs/BOARD_PINS_SOURCES.md). The harness was AHEAD here: it claimed the battery and the gauge while
     * the manifest claimed neither, so a copy of the manifest over the harness would have deleted a true row. */
    for_board("t-embed-cc1101");
    expect("t-embed-cc1101: the CC1101 is claimed", hb_caps_has(HB_DEV_CC1101));
    expect("t-embed-cc1101: the fuel gauge is claimed", hb_caps_has(HB_DEV_FUEL_GAUGE));
    expect("t-embed-cc1101: no battery divider is claimed - this variant has no batt_adc",
           !hb_caps_has(HB_DEV_BATTERY));

    /* boards/manifests/t-display-s3.json: SD and battery. The harness withheld the battery the manifest declares. */
    for_board("t-display-s3");
    expect("t-display-s3: the battery is claimed", hb_caps_has(HB_DEV_BATTERY));
    expect("t-display-s3: no radio is claimed", !hb_caps_has(HB_DEV_CC1101) && !hb_caps_has(HB_DEV_SX1262));

    /* boards/manifests/t-embed.json: encoder, SD, battery - and no radio at all. */
    for_board("t-embed");
    expect("t-embed: the encoder is claimed", hb_caps_has(HB_DEV_ENCODER));
    expect("t-embed: no radio is claimed", !hb_caps_has(HB_DEV_CC1101) && !hb_caps_has(HB_DEV_PN532));

    /* boards/manifests/t-deck.json: SX1262, keyboard, trackball, SD, battery. The T-Deck claims an SX1262 and no
     * CC1101, which is what item 6 of the audit is about: the CC1101 probe must not read a register at the SX1262's
     * chip select and call the answer a radio. */
    cap = for_board("t-deck");
    expect("t-deck: the panel is the manifest's 320x240", cap && cap->width == 320 && cap->height == 240);
    expect("t-deck: the SX1262 is claimed", hb_caps_has(HB_DEV_SX1262));
    expect("t-deck: no CC1101 is claimed", !hb_caps_has(HB_DEV_CC1101));

    /* An app's availability is the same predicate, so the drift was visible to a person as an app on the launcher
     * rather than as a bit: the Cardputer drew an IR app the manifest says it cannot have. */
    for_board("cardputer");
    expect("cardputer: the IR app is not offered", !hb_caps_app_available("ir"));
    for_board("t-embed-cc1101");
    expect("t-embed-cc1101: the IR app is offered", hb_caps_app_available("ir"));

    /* The table the harness reads is the one boardgen.py writes, so a board it does not know is a refusal and not a
     * substitution (Q232). The refusal exits the process, so it is checked by the python check that plants it. */

    if (!failures) printf("test_board_caps: %d checks, 0 failed\n", checks);
    return failures ? 1 : 0;
}
