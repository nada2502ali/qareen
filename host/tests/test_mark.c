// deps: (none)
/* The mark's frame rule, held to every frame with no display.
 *
 * The mark draws the accent in its own pass, and an alert frame cuts that pass to paper. The rule is two lines
 * and it used to live at each call site as a colour name, which is why the boot picture and the mark could draw
 * the same frame two ways. These checks fail if the rule stops being a function of the frame: the pre-fix
 * behaviour - the accent whatever the frame - is the red case, and it is the one line the report shows failing.
 */
#include <stdio.h>
#include <stdint.h>
#include "hb_mark.h"

/* The default palette's pair, as hb_theme.h defines it: paper HB_C_BG, accent HB_C_CYAN. Repeated here so the
 * suite depends on nothing but the header, and a change to either token is a change this suite must be told
 * about rather than one it silently follows. */
#define PAPER  0x080B09u
#define ACCENT 0xB0FC3Au

static int passed, failed;

static void ck(uint32_t got, uint32_t want, const char *what, uint32_t paper, uint32_t accent,
               hb_mark_frame_t frame)
{
    if (got == want) { passed++; return; }
    failed++;
    printf("FAIL %s (frame=%d paper=%06X accent=%06X got=%06X want=%06X)\n", what, (int)frame,
           (unsigned)paper, (unsigned)accent, (unsigned)got, (unsigned)want);
}

int main(void)
{
    /* A clean frame draws the accent. */
    ck(hb_mark_edge_of(PAPER, ACCENT, HB_MARK_CLEAN), ACCENT, "clean frame draws the accent", PAPER, ACCENT,
       HB_MARK_CLEAN);
    /* An alert frame draws paper, and it is the paper of the pair it was given - not a constant somewhere. */
    ck(hb_mark_edge_of(PAPER, ACCENT, HB_MARK_ON_ALERT), PAPER, "alert frame cuts the accent to paper", PAPER,
       ACCENT, HB_MARK_ON_ALERT);

    /* The rule follows the frame and the pair, for pairs that are not the default: a board whose palette is
     * nothing like this one gets the same rule, which is what makes this the board's palette and not a colour. */
    ck(hb_mark_edge_of(0x101010u, 0x00FF00u, HB_MARK_CLEAN), 0x00FF00u, "another palette, clean", 0x101010u,
       0x00FF00u, HB_MARK_CLEAN);
    ck(hb_mark_edge_of(0x101010u, 0x00FF00u, HB_MARK_ON_ALERT), 0x101010u, "another palette, alert", 0x101010u,
       0x00FF00u, HB_MARK_ON_ALERT);
    /* The pair is swapped deliberately: a rule that returned "the other colour" instead of "paper on alert"
     * passes every check above and fails this one. */
    ck(hb_mark_edge_of(0x00FF00u, 0x101010u, HB_MARK_ON_ALERT), 0x00FF00u, "alert takes paper, not the second",
       0x00FF00u, 0x101010u, HB_MARK_ON_ALERT);
    /* Both frames are answered, and only the two values exist: a third frame would need a rule for it. */
    ck(hb_mark_edge_of(PAPER, ACCENT, HB_MARK_CLEAN) != hb_mark_edge_of(PAPER, ACCENT, HB_MARK_ON_ALERT), 1,
       "the two frames do not draw the same colour", PAPER, ACCENT, HB_MARK_CLEAN);

    printf("suite test_mark: %s  %d passed, %d failed\n", failed ? "FAIL" : "ok", passed, failed);
    return failed ? 1 : 0;
}
