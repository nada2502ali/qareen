// deps: ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
/* The Wi-Fi driver's start and stop take a lease, not an owner name.
 *
 * Why this suite exists: hb_hal_radio_wifi_start() and _stop() decided whether a caller might touch the driver by
 * comparing the live slot's owner string with the string it was handed, so a caller that spelled the holder's name
 * started Wi-Fi while holding nothing. That is the same defect the release path had before Q407 ("only the holder may
 * release" was a rule about spelling), left standing on the driver path, which is the path with the larger effect:
 * start and stop take the radio stack away from whoever does hold it.
 *
 * The case the owner named is the first one below: a caller that presents the right name and no lease is refused.
 * The rest are the ways a lease can be wrong - spent, forged, from an earlier grant of the same slot - because a gate
 * that only checks "a lease was passed" would accept all three.
 *
 * The red run. The pre-fix gate cannot be called from the host at all (its functions sat inside the device-only
 * block), so the red build compiles HEAD's hb_radio.c with the same host seam added and nothing else changed: the gate
 * is still owner_holds(), the signatures are still const char *. HB_OLD_OWNER_API selects that shape here, and the
 * first case then fails for the reason the fix exists. Green is this tree.
 */
#include <stdio.h>
#include <string.h>
#include "hb_hal.h"
#include "hb_gate.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

/* The host has no FreeRTOS; the arbiter's mutex is a no-op here, as in test_radio.c. */
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
int xSemaphoreTake(SemaphoreHandle_t m, uint32_t t) { (void)m; (void)t; return pdTRUE; }
int xSemaphoreGive(SemaphoreHandle_t m) { (void)m; return pdTRUE; }

/* Acquisition asks the gate; this suite is about the lease, so the answer is always yes. */
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t a)
{
    (void)e; (void)ip_be; (void)a;
    return HB_GATE_ALLOW;
}

/* The two call shapes. The name is passed in both, so the case text can say "with the right name and no lease"
 * and mean it: on the red build the name is what the function takes, on this tree the lease is what it takes and the
 * name is there only to show that knowing the name buys nothing. */
#ifdef HB_OLD_OWNER_API
static hb_result_t start_for(const char *who, const hb_lease_t *l) { (void)l; return hb_hal_radio_wifi_start(who); }
static hb_result_t stop_for(const char *who, const hb_lease_t *l) { (void)l; return hb_hal_radio_wifi_stop(who); }
#define DRIVER_CALLS() 0u
#else
extern uint32_t hb_host_wifi_driver_calls;
static hb_result_t start_for(const char *who, const hb_lease_t *l)
{
    (void)who; return hb_hal_radio_wifi_start(l);
}
static hb_result_t stop_for(const char *who, const hb_lease_t *l)
{
    (void)who; return hb_hal_radio_wifi_stop(l);
}
#define DRIVER_CALLS() (hb_host_wifi_driver_calls)
#endif

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* "The driver was not reached" is measured in this tree, where the seam counts the calls. The pre-fix source has no
 * seam - its driver calls are compiled out on the host - so that build cannot answer the question, and pretending it
 * did would put a passing check in a red run. The gate's answer is what both builds can measure, and it is the
 * subject. */
#ifndef HB_OLD_OWNER_API
#define DRIVER_IS(what, want) check(what, DRIVER_CALLS() == (want))
#else
#define DRIVER_IS(what, want) ((void)sizeof(want))
#endif

int main(void)
{
    const uint32_t refusals0 = hb_hal_radio_refusals();

    /* ---- the case the owner named: the right name, no lease. */
    const hb_lease_t none = HB_LEASE_NONE;
    const uint32_t calls0 = DRIVER_CALLS();
    check("a caller with the holder's name and no lease is refused",
          start_for("netmgr", &none) == HB_ERR_BUSY);
    DRIVER_IS("and the driver was not reached", calls0);
    check("the refusal is counted", hb_hal_radio_refusals() == refusals0 + 1);

    /* ---- a real lease does open the driver, and closing it stops it. */
    hb_lease_t lease = HB_LEASE_NONE;
    check("the holder takes the radio",
          hb_hal_radio_acquire("netmgr", HB_RADIO_WIFI, HB_EFFECT_RADIO_RX, 0, &lease) == HB_OK);
    const uint32_t calls1 = DRIVER_CALLS();
    check("a lease this arbiter granted starts the driver", start_for("netmgr", &lease) == HB_OK);
    DRIVER_IS("the driver was called once", calls1 + 1);
    check("the same lease stops the driver", stop_for("netmgr", &lease) == HB_OK);
    DRIVER_IS("the driver was called twice", calls1 + 2);

    /* ---- spent: given back, then presented again. */
    check("the holder gives the lease back", hb_hal_radio_release(&lease) == HB_OK);
    const uint32_t calls2 = DRIVER_CALLS();
    check("a spent lease is refused", start_for("netmgr", &lease) == HB_ERR_BUSY);
    DRIVER_IS("and the driver was not reached", calls2);

    /* ---- forged: a lease built by hand for a slot that is not live. */
    hb_lease_t forged = HB_LEASE_NONE;
    forged.slot = 0;
    forged.gen = 1;
    forged.tag = 1;
    check("a forged lease is refused", start_for("netmgr", &forged) == HB_ERR_BUSY);
    DRIVER_IS("and the driver was not reached", calls2);

    /* ---- the case that tells the two gates apart. Another feature holds the radio, so the name the caller
     * presents is the name of the live holder: the old gate read that as permission and drove the driver under
     * somebody else's capture. */
    hb_lease_t defense = HB_LEASE_NONE;
    check("another feature holds the radio",
          hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &defense) == HB_OK);
    const uint32_t calls_def = DRIVER_CALLS();
    check("a caller presenting the live holder's name and no lease is refused",
          start_for("defense", &none) == HB_ERR_BUSY);
    check("and the same for stop", stop_for("defense", &none) == HB_ERR_BUSY);
    DRIVER_IS("and the driver was not reached", calls_def);
    check("while the holder's own lease still starts it", start_for("defense", &defense) == HB_OK);
    check("and the holder gives the radio back", hb_hal_radio_release(&defense) == HB_OK);

    /* ---- from an earlier grant of the same slot: the generation moved on. */
    hb_lease_t first = HB_LEASE_NONE, second = HB_LEASE_NONE;
    check("the radio is taken again", hb_hal_radio_acquire("netmgr", HB_RADIO_WIFI, HB_EFFECT_RADIO_RX, 0, &first) == HB_OK);
    check("and given back", hb_hal_radio_release(&first) == HB_OK);
    check("and taken once more", hb_hal_radio_acquire("netmgr", HB_RADIO_WIFI, HB_EFFECT_RADIO_RX, 0, &second) == HB_OK);
    const uint32_t calls3 = DRIVER_CALLS();
    check("a lease from an earlier grant of the same slot is refused",
          start_for("netmgr", &first) == HB_ERR_BUSY);
    DRIVER_IS("and the driver was not reached", calls3);
    check("while the current lease still starts it", start_for("netmgr", &second) == HB_OK);
    hb_hal_radio_release(&second);

    /* ---- stop is gated the same way, not only start. A stop a stranger can call is the radio taken away. */
    hb_lease_t third = HB_LEASE_NONE;
    check("the radio is taken for the stop cases",
          hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &third) == HB_OK);
    const uint32_t calls4 = DRIVER_CALLS();
    check("a stop with no lease is refused", stop_for("defense", &none) == HB_ERR_BUSY);
    DRIVER_IS("and the driver was not reached", calls4);
    check("a stop with the holder's own lease goes through", stop_for("defense", &third) == HB_OK);
    DRIVER_IS("the driver was called once", calls4 + 1);
    hb_hal_radio_release(&third);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
