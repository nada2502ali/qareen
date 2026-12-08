// deps: ../../components/qareen/src/core/hb_lock.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// libs: mbedcrypto
// Q320: state_save() discarded all three of its results.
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

    printf("test_lock_state_persist: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
