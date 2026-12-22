// deps: ../../components/qareen/src/core/hb_lock.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// libs: mbedcrypto
// The lockout the device actually runs, not just the schedule it computes.
//
// Q285 closed: test_lock_backoff held hb_lock_backoff_s to its shape, and nothing held
// hb_lock_verify to calling it with the right round. That is the same gap Q18 was:
// the arithmetic was right and the argument was the try counter that the next line
// clears. This suite walks the real path - set a PIN, fail five times, read the
// wait the device reports - through three rounds, and holds the pure decision as
// well, so a caller that passes a constant round fails here rather than on a card.
#include <stdio.h>
#include <string.h>
#include "hb_lock.h"

/* The stub's own knob, from stub_hal.c: a store that never came up. */
void stub_config_set_ready(bool ready);
#include "hb_log.h"

static int s_pass, s_fail;

static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

/* A wait of w seconds is reported as w, or w-1 if the millisecond tick moved between
 * the lockout and the read. Anything outside that is a different schedule. */
static bool wait_is(uint32_t got, uint32_t want) { return got <= want && got + 1 >= want; }

int main(void)
{
    hb_log_init();
    hb_log_set_persist(false);

    /* The pure decision: the schedule, its end, and the round it hands on. */
    check("round 0 waits 30 s", hb_lock_lockout(0, 1000).wait_s == 30, true);
    check("round 0 ends 30 s after now", hb_lock_lockout(0, 1000).until_ms == 31000, true);
    check("round 0 hands on round 1", hb_lock_lockout(0, 1000).round_next == 1, true);
    check("round 2 waits 120 s", hb_lock_lockout(2, 0).wait_s == 120, true);
    check("round 5 waits 900 s", hb_lock_lockout(5, 0).wait_s == 900, true);
    check("round 6 stays at the cap", hb_lock_lockout(6, 0).wait_s == 900, true);
    check("round 255 does not wrap", hb_lock_lockout(255, 0).round_next == 255, true);
    check("round 254 hands on 255", hb_lock_lockout(254, 0).round_next == 255, true);

    /* The path the device runs. A wrong PIN five times exhausts the tries; the wait
     * it reports has to be this round's, and the correct PIN has to be refused while
     * it lasts - a wait nobody consults is a wait that is not there. */
    check("a PIN can be set", hb_lock_set("4823") == HB_OK, true);
    check("the lock reports itself set", hb_lock_is_set(), true);

    /* Q309 closed, the failing direction first: a set over an existing PIN is refused, and the
     * PIN that was there still verifies. Without the guard hb_lock_set returned HB_OK and
     * overwrote the salt and hash, which is the bypass the recovery document denied. */
    check("a second set over an existing PIN is refused", hb_lock_set("9999") == HB_ERR_STATE, true);
    check("the refused set did not replace the PIN", hb_lock_verify("4823"), true);
    check("the PIN the refused set named does not open the lock", hb_lock_verify("9999"), false);

    /* The other direction: with the lock cleared, a set succeeds - so the refusal is about
     * the state and not about set being broken. */
    check("clearing drops the PIN", hb_lock_clear() == HB_OK, true);
    check("the lock reports itself clear", hb_lock_is_set(), false);
    check("a set with no PIN present succeeds", hb_lock_set("1357") == HB_OK, true);
    check("the PIN just set is the one that opens it", hb_lock_verify("1357"), true);

    /* Back to 4823 for the lockout walk below, by the route the console makes a person
     * take: clear, then set. */
    check("clear-then-set is how a PIN changes", hb_lock_clear() == HB_OK && hb_lock_set("4823") == HB_OK, true);
    check("the changed PIN verifies", hb_lock_verify("4823"), true);

    const uint32_t want[3] = { 30, 60, 120 };
    for (int round = 0; round < 3; round++) {
        for (int i = 0; i < HB_LOCK_MAX_TRIES; i++) {
            check("a wrong PIN is refused", hb_lock_verify("0000"), false);
        }
        char name[96];
        const uint32_t w = hb_lock_wait_s();
        snprintf(name, sizeof name, "round %d reports a %u s wait (got %u)", round, (unsigned)want[round],
                 (unsigned)w);
        check(name, wait_is(w, want[round]), true);
        snprintf(name, sizeof name, "round %d refuses the correct PIN while it waits", round);
        check(name, hb_lock_verify("4823"), false);
        s_wait_until_ms = 0;   /* the wait has run out; walk to the next round */
    }

    /* A correct PIN ends the schedule: no wait, and the next exhaustion starts at 30 s
     * again rather than at the round the last lockout left behind. */
    check("the correct PIN is accepted after the wait", hb_lock_verify("4823"), true);
    check("no wait is left after a correct PIN", hb_lock_wait_s() == 0, true);
    for (int i = 0; i < HB_LOCK_MAX_TRIES; i++) hb_lock_verify("0000");
    {
        const uint32_t w = hb_lock_wait_s();
        char name[96];
        snprintf(name, sizeof name, "the schedule starts at 30 s again (got %u)", (unsigned)w);
        check(name, wait_is(w, 30), true);
    }

    /* Q315, the failing direction first: the count that makes guessing expensive was in RAM, so
     * unplugging the device started the search again from zero. hb_lock_init() is the module's
     * own load path, which is what a reboot runs. */
    check("cleared for the persistence walk", hb_lock_clear() == HB_OK, true);
    check("a PIN is set for the persistence walk", hb_lock_set("4823") == HB_OK, true);
    check("two wrong tries are counted", hb_lock_verify("0000") == false && hb_lock_verify("0000") == false, true);
    hb_lock_init();                                     /* reboot */
    check("the try count survives a reboot", hb_lock_tries_left() == HB_LOCK_MAX_TRIES - 2, true);

    for (int i = 0; i < HB_LOCK_MAX_TRIES - 2; i++) hb_lock_verify("0000");
    {
        const uint32_t waiting = hb_lock_wait_s();
        check("exhausting the tries starts a wait", waiting > 0, true);
        hb_lock_init();                                 /* reboot in the middle of the wait */
        const uint32_t after = hb_lock_wait_s();
        char name[96];
        snprintf(name, sizeof name, "the wait survives a reboot (%u s, was %u)", (unsigned)after, (unsigned)waiting);
        check(name, wait_is(after, waiting), true);
    }
    check("the correct PIN is refused while the restored wait runs", hb_lock_verify("4823"), false);

    /* The other direction: a correct PIN clears what was written, and a reboot then restores
     * nothing. */
    s_wait_until_ms = 0;
    check("the correct PIN is accepted once the wait has run out", hb_lock_verify("4823"), true);
    hb_lock_init();                                     /* reboot */
    check("after a correct PIN a reboot restores no tries", hb_lock_tries_left() == HB_LOCK_MAX_TRIES, true);
    check("after a correct PIN a reboot restores no wait", hb_lock_wait_s() == 0, true);

    /* A4: a store that never came up is not a device with no PIN. hb_config_get_str answers HB_OK for every path when
     * it is given a default - including the path where the store did not open - so the lock's unreadable branch read
     * the getter's answer and could not run. The store's readiness is asked directly now, and this is the state the
     * device had no way to reach: it must ask for a PIN rather than open. */
    {
        stub_config_set_ready(false);
        hb_lock_init();
        check("a store that will not read makes the lock unreadable", hb_lock_store_unreadable(), true);
        check("and the lock is set, so the device asks rather than opens", hb_lock_is_set(), true);
        stub_config_set_ready(true);
        hb_lock_init();
        check("a store that reads again is not unreadable", hb_lock_store_unreadable(), false);
    }

    printf("lock wiring: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
