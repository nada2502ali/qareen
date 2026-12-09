// deps: (none: the hold state machine is included as source, and it has no dependencies of its own)
/* The HOLD gesture: the encoder key held down goes back, and a tap does not.
 *
 * The case that matters is the second one. On a device where the knob is the only control, a back that fires on a
 * tap throws the operator out of the screen they were working on, and that failure looks like the gesture working -
 * which is worse than no back at all. So the short press is tested first and at three lengths, and the threshold is
 * read from the header rather than assumed, so planting it at zero reddens these cases instead of leaving them
 * green over a gesture that fires on everything. */
#include <stdio.h>
#include "../../components/qareen/src/ui/hb_hold.h"
#include "../../components/qareen/src/ui/hb_hold.c"

static int failures, checks;

static void check(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

/* Hold the key from t0 for `len` ms, ticking every 10 ms, and count the ticks that complete the gesture. */
static int press_for(uint32_t t0, uint32_t len)
{
    hb_hold_t h;
    hb_hold_init(&h);
    int fires = 0;
    for (uint32_t t = t0; t <= t0 + len; t += 10)
        if (hb_hold_step(&h, true, t, false)) fires++;
    (void)hb_hold_step(&h, false, t0 + len + 10, false);   /* released */
    return fires;
}

/* The same press, but someone else owns it for the whole of it: a keypad, a field with focus, the lock. */
static int press_for_owned(uint32_t t0, uint32_t len)
{
    hb_hold_t h;
    hb_hold_init(&h);
    int fires = 0;
    for (uint32_t t = t0; t <= t0 + len; t += 10)
        if (hb_hold_step(&h, true, t, true)) fires++;
    return fires;
}

int main(void)
{
    /* A tap does not go back: 10 ms, a fifth of a second, and just under the threshold. */
    check("a 10 ms tap does not fire", press_for(0, 10) == 0);
    check("a 200 ms press does not fire", press_for(0, 200) == 0);
    check("a press one tick short of the threshold does not fire", press_for(0, HB_HOLD_MS - 10) == 0);

    /* A press that is not the gesture's never fires, however long it is held: a field with focus being typed into, a
     * keypad that owns the key, the lock. This is the case the edit-mode regression was found by. */
    check("a hold while a field has focus does nothing", press_for_owned(0, 3000) == 0);
    check("a hold while a field has focus does nothing even at ten times the threshold",
          press_for_owned(0, HB_HOLD_MS * 10) == 0);

    /* And when the press stops being someone else's, its clock starts then - not from the original press. */
    {
        hb_hold_t h;
        hb_hold_init(&h);
        int fires = 0;
        for (uint32_t t = 0; t <= 500; t += 10) fires += hb_hold_step(&h, true, t, true);
        for (uint32_t t = 510; t <= 510 + HB_HOLD_MS - 10; t += 10) fires += hb_hold_step(&h, true, t, false);
        check("a press that was someone else's has not fired early", fires == 0);
        fires += hb_hold_step(&h, true, 510 + HB_HOLD_MS, false);
        check("the clock starts when the press becomes the gesture's", fires == 1);
    }

    /* A hold fires, exactly once, however long it is held. */
    check("a hold to the threshold fires", press_for(0, HB_HOLD_MS) == 1);
    check("a hold held past the threshold fires once", press_for(0, HB_HOLD_MS * 3) == 1);

    /* The clock starts at the press, not at the first tick after it. */
    {
        hb_hold_t h;
        hb_hold_init(&h);
        int fires = 0;
        for (uint32_t t = 5000; t <= 5000 + HB_HOLD_MS; t += 10) fires += hb_hold_step(&h, true, t, false);
        check("the threshold is measured from the press, not from zero", fires == 1);
    }

    /* One press, one back: a second press after a release fires again, and only after its own threshold. */
    {
        hb_hold_t h;
        hb_hold_init(&h);
        int first = 0, second_early = 0, second = 0;
        for (uint32_t t = 0; t <= HB_HOLD_MS; t += 10) first += hb_hold_step(&h, true, t, false);
        (void)hb_hold_step(&h, false, HB_HOLD_MS + 10, false);
        for (uint32_t t = HB_HOLD_MS + 20; t <= HB_HOLD_MS + 20 + 200; t += 10)
            second_early += hb_hold_step(&h, true, t, false);
        for (uint32_t t = HB_HOLD_MS + 220; t <= HB_HOLD_MS + 20 + HB_HOLD_MS; t += 10)
            second += hb_hold_step(&h, true, t, false);
        check("the first hold fires", first == 1);
        check("a second press is not already past its threshold", second_early == 0);
        check("the second hold fires on its own clock", second == 1);
    }

    /* Progress: what the arc draws. Nothing pressed reads 0; a press reads the time it has been down. */
    {
        hb_hold_t h;
        hb_hold_init(&h);
        check("nothing pressed reads zero progress", hb_hold_held(&h, 1234) == 0);
        (void)hb_hold_step(&h, true, 1000, false);
        check("progress is the time since the press", hb_hold_held(&h, 1400) == 400);
        (void)hb_hold_step(&h, false, 1400, false);
        check("progress reads zero once released", hb_hold_held(&h, 1400) == 0);
    }

    /* A tick counter that wraps must not read as an instant hold. */
    {
        hb_hold_t h;
        hb_hold_init(&h);
        int fires = 0;
        (void)hb_hold_step(&h, true, 0xFFFFFF00u, false);
        fires += hb_hold_step(&h, true, 0x00000100u, false);   /* 512 ms later, across the wrap */
        fires += hb_hold_step(&h, true, 0x00000200u, false);   /* 768 ms, still short */
        check("a wrapped tick counter does not fire early", fires == 0);
        fires += hb_hold_step(&h, true, 0x00000320u, false);   /* 800 ms */
        check("a wrapped tick counter fires at the threshold", fires == 1);
    }

    printf("test_hold: %d passed, %d failed\n", checks - failures, failures);
    return failures != 0;
}
