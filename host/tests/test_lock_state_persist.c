// deps: ../../components/qareen/src/core/hb_lock.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// libs: mbedcrypto
// Q320 closed: state_save() discarded all three of its results.
//
// The lock keeps its try count, its round and the wait left in the config so the lockout survives a
// restart. Every write's result was thrown away, so a config write that failed left the RAM correct
// and the flash stale - and after a restart the lockout read as it was before, with nothing said.
//
// The failing direction is the one that matters and it needs a config that can fail: stub_hal's
// hb_config_set_i32 fails the Nth call, so this suite fails the third of the three specifically. The
// first two land, the third does not, and hb_lock_set() must say so rather than return HB_OK.
#include <stdio.h>
#include <string.h>
#include "hb_lock.h"
#include "hb_types.h"
#include "hb_config.h"

void stub_config_erase(void);

extern int stub_config_fail_set_i32_at;

static int s_pass, s_fail;
static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s: got %d want %d\n", name, (int)got, (int)want); }
}

int main(void)
{
    stub_config_erase();
    hb_lock_init();

    /* All three land: the counters are there to be read back. */
    check("a PIN can be set", hb_lock_set("1234") == HB_OK, true);
    check("the try count was written", hb_config_get_i32("lock_tries", -1) == 0, true);
    check("the round count was written", hb_config_get_i32("lock_rounds", -1) == 0, true);
    check("the wait was written", hb_config_get_i32("lock_wait_s", -1) == 0, true);

    /* Now fail the third write only. The PIN is set; the wait does not land; the caller must not be
     * told the whole thing succeeded. */
    stub_config_erase();
    hb_lock_init();
    stub_config_fail_set_i32_at = 3;
    const hb_result_t r = hb_lock_set("5678");
    stub_config_fail_set_i32_at = 0;
    printf("hb_lock_set with the third config write failing returned %d\n", (int)r);
    check("a counter that did not persist is reported", r == HB_OK, false);
    check("the two writes before it still landed", hb_config_get_i32("lock_tries", -1) == 0, true);
    check("the third one did not", hb_config_get_i32("lock_wait_s", -1) == -1, true);

    /* Q385 closed: hb_lock_clear() discarded both writes and cleared the RAM anyway, so a store that refused them left the
     * PIN in flash while the device said it was removed - the operator told the lock was gone and the next boot asking
     * for it. The second of the two writes fails here: the clear must report failure, the PIN must still be set, and
     * the store must still hold a salt and a hash that agree, because one write landing alone refuses every PIN
     * including the right one. */
    {
        extern void stub_config_fail_set_str_next(void);
        extern int stub_config_fail_set_str_at;
        stub_config_erase();
        hb_lock_init();
        check("a PIN can be set before the clear", hb_lock_set("4321") == HB_OK, true);
        check("and it is set", hb_lock_is_set(), true);
        stub_config_fail_set_str_next();
        stub_config_fail_set_str_next();   /* the salt lands, the hash does not */
        const hb_result_t c = hb_lock_clear();
        stub_config_fail_set_str_at = 0;
        printf("hb_lock_clear with the second write failing returned %d\n", (int)c);
        check("a clear whose write did not land is not reported as cleared", c == HB_OK, false);
        check("the PIN is still set", hb_lock_is_set(), true);
        check("and the right PIN still opens the lock", hb_lock_verify("4321"), true);
        check("while a wrong one does not", hb_lock_verify("1234"), false);
        check("the clear reports the same after a restart",
              (hb_lock_init(), hb_lock_is_set()), true);
        check("and the right PIN still opens it after a restart", hb_lock_verify("4321"), true);
    }

    /* Q642's question, measured rather than read: does the counter that makes guessing expensive
     * survive the power going off? A lockout that a reboot resets is decorative - guess five, pull the
     * plug, guess five. The store here is the RAM map, so what this measures is the firmware's own
     * path: what state_save() writes on a failure and what state_load() reads back at init, which is
     * exactly what a boot does against NVS. */
    {
        stub_config_erase();
        hb_lock_init();
        check("persist: a PIN can be set", hb_lock_set("1379") == HB_OK, true);
        check("persist: five tries to begin with", hb_lock_tries_left() == 5, true);
        check("persist: a wrong PIN is refused", hb_lock_verify("0000"), false);
        check("persist: and costs a try", hb_lock_tries_left() == 4, true);
        (void)hb_lock_verify("0000");
        (void)hb_lock_verify("0000");
        check("persist: three wrong attempts leave two", hb_lock_tries_left() == 2, true);

        /* The power cycle. hb_lock_init() is the boot path: it reads the config and nothing else. */
        hb_lock_init();
        check("persist: the try count survives a restart", hb_lock_tries_left() == 2, true);
        check("persist: a reboot does not hand back the tries", hb_lock_tries_left() == 5, false);
        check("persist: the right PIN still opens it after the restart", hb_lock_verify("1379"), true);
        check("persist: and a correct PIN clears the count", hb_lock_tries_left() == 5, true);

        /* To the lockout, and then a restart: the wait must repeat, not vanish. */
        for (int i = 0; i < 5; i++) (void)hb_lock_verify("0000");
        check("persist: five wrong attempts start a wait", hb_lock_wait_s() > 0, true);
        const uint32_t w = hb_lock_wait_s();
        hb_lock_init();
        check("persist: the wait survives a restart", hb_lock_wait_s() > 0, true);
        check("persist: and a restart does not shorten it", hb_lock_wait_s() + 2 >= w, true);
        check("persist: the right PIN is refused during the wait", hb_lock_verify("1379"), false);
    }

    printf("test_lock_state_persist: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
