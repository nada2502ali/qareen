// deps: ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// caps: C04 — this suite names the claim it proves the logic of.
// The arbiter's rules, on the host, because they are the rules that keep one
// feature from turning another feature's capture off (Q86) and that decide what a
// release by a stranger does (Q87). The device compiles the same file.
//
// Q407 changed the handle from a name to a lease. The rules did not change; what
// changed is that a caller can no longer become the owner by spelling the owner's
// name, so the cases below hold a lease and present it. The new behaviour - kill,
// rearm, forgery counting and the blind window ring - is test_arbiter.c, because a
// suite that grows past one subject stops being a suite.
//
// Not covered here: the mutex failing to be taken. There is no way to make a host
// semaphore time out, so Q87's retry-and-report path is proved by reading it and by
// the device build, and this suite says so rather than implying otherwise.
#include <stdio.h>
#include <string.h>
#include "hb_hal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// The host has no FreeRTOS, so the arbiter's mutex is a no-op here. That is also
// why the "lock busy" path cannot be provoked in this suite.
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
int xSemaphoreTake(SemaphoreHandle_t m, uint32_t t) { (void)m; (void)t; return pdTRUE; }
int xSemaphoreGive(SemaphoreHandle_t m) { (void)m; return pdTRUE; }

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    hb_lease_t a = HB_LEASE_NONE, b = HB_LEASE_NONE;

    // ---- the radio itself
    check("a free radio is granted", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, &a) == HB_OK);
    check("the grant fills the lease", a.gen != 0 && a.tag != 0);
    check("the owner is named", strcmp(hb_hal_radio_owner(), "defense") == 0);
    const uint32_t r0 = hb_hal_radio_refusals();
    check("a second owner is refused", hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, &b) == HB_ERR_BUSY);
    check("the refusal is counted", hb_hal_radio_refusals() == r0 + 1);
    check("the refusal did not steal the radio", strcmp(hb_hal_radio_owner(), "defense") == 0);
    check("a lease this arbiter never granted cannot release it", hb_hal_radio_release(&b) == HB_ERR_BUSY);
    check("the radio is still held", strcmp(hb_hal_radio_owner(), "defense") == 0);
    hb_lease_t a2 = HB_LEASE_NONE;
    check("a nested acquire is granted", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, &a2) == HB_OK);
    check("the first release keeps it", hb_hal_radio_release(&a) == HB_OK &&
                                        strcmp(hb_hal_radio_owner(), "defense") == 0);
    check("the second release frees it", hb_hal_radio_release(&a2) == HB_OK &&
                                         hb_hal_radio_owner()[0] == 0);
    check("a different mode from the same owner is refused",
          hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, &a) == HB_OK &&
          hb_hal_radio_acquire("defense", HB_RADIO_SCAN, &b) == HB_ERR_BUSY);
    check("released again", hb_hal_radio_release(&a) == HB_OK);
    check("a NULL owner is an argument error", hb_hal_radio_acquire(NULL, HB_RADIO_MONITOR, &a) == HB_ERR_ARG);
    check("a NULL lease is an argument error", hb_hal_radio_release(NULL) == HB_ERR_ARG);
    check("a NULL out is an argument error", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, NULL) == HB_ERR_ARG);

    // ---- capture: the one promiscuous bit
    const uint32_t c0 = hb_hal_capture_refusals();
    hb_lease_t cap = HB_LEASE_NONE, cap2 = HB_LEASE_NONE;
    check("capture is granted to the first owner", hb_hal_capture_acquire("csi", &cap) == HB_OK);
    check("capture names its owner", strcmp(hb_hal_capture_owner(), "csi") == 0);
    check("a second feature is refused capture",
          hb_hal_capture_acquire("defense", &cap2) == HB_ERR_BUSY);
    check("the capture refusal is counted", hb_hal_capture_refusals() == c0 + 1);
    check("a lease this arbiter never granted cannot turn capture off",
          hb_hal_capture_release(&cap2) == HB_ERR_BUSY);
    check("capture is still on for its owner", strcmp(hb_hal_capture_owner(), "csi") == 0);
    check("the owner can turn capture off", hb_hal_capture_release(&cap) == HB_OK);
    check("capture is off", hb_hal_capture_owner()[0] == 0);
    check("the next feature can take it", hb_hal_capture_acquire("defense", &cap) == HB_OK);
    check("and gives it back", hb_hal_capture_release(&cap) == HB_OK);
    check("an empty owner is refused", hb_hal_capture_acquire("", &cap) == HB_ERR_ARG);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
