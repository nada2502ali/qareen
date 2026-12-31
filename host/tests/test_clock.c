// deps: ../../components/qareen/src/core/hb_sys.c ../../components/qareen/src/core/hb_time.c ../../components/qareen/src/core/hb_log.c ../tests/stub_config_ram.c ../../components/qareen/boards/hb_board_profile.c ../../components/qareen/interfaces/hb_hal_host.c ../../components/qareen/src/core/hb_ble_adv.c ../../components/qareen/interfaces/hb_hal_pins.c ../../components/qareen/interfaces/hb_board_claims.c ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_pn532.c ../render/stubs_time.c ../render/stub_sha256.c ../../components/qareen/src/core/hb_region.c
// Q280: the clock's rule, on the host, where it had never run.
//
// hb_sys.c and hb_time.c were both excluded from the host build, so nothing that ran ever decided
// whether the device knew the date. The render harness answered for them with a literal "14:07" and
// a hard-coded clock_set = false, which is why a frame could show the strip drawing a time beside a
// settings row saying there was none, and why that frame could not prove anything about the code.
//
// The three assertions are the rule Q268 asks for. On 2a2ba90 the first and third fail; the second
// passes for the wrong reason (nothing guards the function at all, so it always draws a time), and
// that is why it is written to be checked after the first.
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "hb_sys.h"
#include "hb_time.h"
#include "hb_gate.h"
#include "esp_sntp.h"

/* hb_log.c needs the three FreeRTOS calls; this suite carries its own, as test_log.c does. */
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
int xSemaphoreTake(SemaphoreHandle_t s, uint32_t t) { (void)s; (void)t; return pdTRUE; }
int xSemaphoreGive(SemaphoreHandle_t s) { (void)s; return pdTRUE; }
/* hb_sys.c asks the board whether it has an IR front end. This suite measures the clock; the IR driver is not linked,
 * because linking it pulls the effect gate and the IR module behind it for a question about a timestamp. */
bool hb_hal_ir_present(void) { return false; }

extern void qshim_pin_time(time_t t);
extern void qshim_set_sync_status(int st);

static int s_pass, s_fail;
static void check(const char *name, bool got, bool want)
{
    if (got == want) s_pass++;
    else { s_fail++; printf("FAIL %s\n", name); }
}


/* Q437: acquisition asks the gate. This suite measures the clock and the time source, not the gate's
 * verdicts, and on the host the device's scope state is always absent, so the decision has to be a
 * variable here. The gate's own suite measures the real one. */
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t a)
{
    (void)e; (void)ip_be; (void)a;
    return HB_GATE_ALLOW;
}

int main(void)
{
    /* 1970-01-01 14:07 UTC. The harness must not read this machine's clock or its zone: TZ is
     * pinned here for the same reason the shim pins the epoch. */
    setenv("TZ", "UTC", 1);
    tzset();
    qshim_pin_time((time_t)(14 * 3600 + 7 * 60));

    hb_time_init();
    const char *strip = hb_sys_time_str();
    check("an undisciplined clock draws no time", strcmp(strip, "--:--") == 0, true);
    /* Q448 closed: the date half of the same rule, which had no assertion anywhere until now. hb_sys_date_str()
     * is what hb_evidence.c stamps a case id with, and its rule is the time's rule: an undisciplined clock
     * names no day. A stub registration in the evidence suites claimed this suite covered it; it did not. */
    check("an undisciplined clock names no date", strcmp(hb_sys_date_str(), "--") == 0, true);

    hb_sys_init();
    hb_sys_tick();
    /* The cross-surface assertion used to live here and could not fail: once screen_settings.c asks
     * hb_sys_time_str() too, "the strip and the settings row agree" compares that function with itself,
     * and removing the guard from it leaves the comparison passing while both surfaces draw a wrong
     * time. The agreement is a fact about drawn text, so it is checked where the text is drawn:
     * host/render/check_time_surfaces.py reads the status strip and the Clock row out of the frame and
     * compares them, in both clock states. This suite keeps the rules a function can hold on its own. */

    /* No network: the state must not move. */
    hb_time_poll(false);
    check("no network leaves it monotonic", hb_time_clock() == HB_CLOCK_MONOTONIC, true);

    /* The network answers: now there is a time, and both surfaces draw it. */
    hb_time_poll(true);
    qshim_set_sync_status(SNTP_SYNC_STATUS_COMPLETED);
    hb_time_poll(true);
    /* hb_sys_tick() is throttled to ~1 Hz (hb_sys.c:68) and hb_sys_init() ticks once, so a second tick reads
     * the state init left behind. This suite used to sleep 1.1 s to get past the window, and that never worked:
     * esp_timer_get_time() in this build does not follow wall time, so the throttle could not expire however
     * long the suite waited, and the check read clock_set=0 while hb_time_clock() was already SNTP - it failed
     * on every run since the digest producer broke the link that hid it. hb_sys_reread() is the function that
     * means "read every figure again now", which is what this check wants; nothing here depends on a wall clock. */
    hb_sys_reread();
    check("the sync state is reachable", hb_time_clock() == HB_CLOCK_SNTP, true);
    check("a synced clock draws a time", strcmp(hb_sys_time_str(), "--:--") != 0, true);
    check("a synced clock draws the pinned time", strcmp(hb_sys_time_str(), "14:07") == 0, true);
    check("a synced clock names the pinned date", strcmp(hb_sys_date_str(), "700101") == 0, true);
    check("the state reports a set clock after a sync",
          strcmp(hb_sys_state()->clock_set ? hb_sys_time_str() : "--", "14:07") == 0, true);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
