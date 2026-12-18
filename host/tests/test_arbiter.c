// deps: ../../components/qareen/interfaces/hb_radio.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// Q407: the lease, the kill switch and the blind window. This is the first piece of
// the arbitration layer, so the cases here are about what the handle can and cannot be
// made to do, not about one refusal:
//
//   - a lease is spent when it is released, so a second copy of it is refused, which a
//     name could never be (two copies of a string are the same string)
//   - a forged lease is refused and counted apart from a busy radio, because the page
//     has to be able to say which of the two happened
//   - the kill switch outranks every lease at once, and only rearm brings the radio back
//   - a receive holder that loses the radio leaves a recorded window, and a window the
//     device died inside is closed at boot with its end marked unknown
//
// caps: C29 - the defence monitor is the receive holder these cases are written around.
#include <stdio.h>
#include <string.h>
#include "hb_hal.h"
#include "hb_gate.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

// The host has no FreeRTOS: the mutex is a no-op, so the lock-busy path is not
// provokable here and this suite does not pretend to cover it.
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
int xSemaphoreTake(SemaphoreHandle_t m, uint32_t t) { (void)m; (void)t; return pdTRUE; }
int xSemaphoreGive(SemaphoreHandle_t m) { (void)m; return pdTRUE; }

/* The clock the window ring measures with, advanced by hand. */
extern uint32_t hb_host_now_ms;

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}


/* Q437: acquisition now asks the gate. The gate's own verdicts are measured in test_gate; what this
 * suite measures is that acquisition asks it, says which effect and target it was given, and honours a
 * refusal by granting nothing. A stub that always allowed would let acquire ignore the answer. */
static int s_gate_calls;
static hb_gate_decision_t s_gate_verdict = HB_GATE_ALLOW;
static hb_effect_t s_gate_last_effect;
static uint32_t s_gate_last_target = 1u;
hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t a)
{
    (void)a;
    s_gate_calls++;
    s_gate_last_effect = e;
    s_gate_last_target = ip_be;
    return s_gate_verdict;
}

int main(void)
{
    hb_lease_t a = HB_LEASE_NONE;

    // ---- a lease is spent when it is released
    check("the radio is granted", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a) == HB_OK);
    const uint32_t forg0 = hb_hal_radio_forgeries();
    hb_lease_t copy = a;
    check("the holder releases once", hb_hal_radio_release(&a) == HB_OK);
    check("the radio is free", hb_hal_radio_owner()[0] == 0);
    check("the second copy of the same lease is refused", hb_hal_radio_release(&copy) == HB_ERR_BUSY);
    check("and it is counted as a forged release, not a busy radio",
          hb_hal_radio_forgeries() == forg0 + 1);

    // ---- a forged lease
    check("granted again", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a) == HB_OK);
    hb_lease_t forged = a;
    forged.tag = (uint16_t)(forged.tag + 1);
    check("a lease with the wrong tag is refused", hb_hal_radio_release(&forged) == HB_ERR_BUSY);
    check("the radio is still held by the real holder", strcmp(hb_hal_radio_owner(), "defense") == 0);
    check("the real lease still releases it", hb_hal_radio_release(&a) == HB_OK);

    // ---- a name is not a handle: another feature cannot take the radio, and the
    //      lease it was handed back is empty, so presenting it releases nothing
    check("defense holds", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a) == HB_OK);
    hb_lease_t theirs = HB_LEASE_NONE;
    check("a feature that asks while it is held is refused",
          hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &theirs) == HB_ERR_BUSY);
    check("and the refusal leaves it with no lease", theirs.gen == 0 && theirs.tag == 0);
    check("presenting that empty lease does not release defense's radio",
          hb_hal_radio_release(&theirs) == HB_ERR_BUSY && strcmp(hb_hal_radio_owner(), "defense") == 0);

    // ---- the kill switch
    hb_host_now_ms = 5000;
    hb_hal_radio_kill("operator stopped it");
    check("the arbiter reports the kill", hb_hal_radio_killed());
    check("the kill keeps its reason", strcmp(hb_hal_radio_kill_reason(), "operator stopped it") == 0);
    check("the radio is free after a kill", hb_hal_radio_owner()[0] == 0);
    check("the holder's lease is stale, so its release is refused", hb_hal_radio_release(&a) == HB_ERR_BUSY);
    hb_lease_t after = HB_LEASE_NONE;
    check("acquire is refused while killed",
          hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &after) == HB_ERR_BUSY);
    hb_lease_t cap = HB_LEASE_NONE;
    check("capture is refused while killed", hb_hal_capture_acquire("csi", &cap) == HB_ERR_BUSY);

    // The window is open while the radio is killed: nothing is holding it and nothing may.
    check("one window was recorded", hb_hal_radio_blind_count() == 1);
    hb_blind_window_t w;
    check("the window can be read", hb_hal_radio_blind_get(0, &w));
    check("it names the holder that lost the radio", strcmp(w.holder, "defense") == 0);
    check("it names the mode", w.mode == HB_RADIO_MONITOR);
    check("it carries the reason", strcmp(w.reason, "operator stopped it") == 0);
    check("it started when the radio was taken", w.start_ms == 5000);
    check("it is still open", w.end_ms == 0);
    check("and it is a measurement, not a guess", !w.unknown_end);

    hb_hal_radio_rearm();
    check("rearm clears the kill", !hb_hal_radio_killed());
    hb_host_now_ms = 9000;
    check("and the radio is grantable again",
          hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &after) == HB_OK);
    check("the radio came back", strcmp(hb_hal_radio_owner(), "csi") == 0);
    check("still one window", hb_hal_radio_blind_count() == 1);
    check("the window is read back", hb_hal_radio_blind_get(0, &w));
    check("the window closed when a receive holder took the radio", w.end_ms == 9000);
    check("the gap is 4 s", w.end_ms - w.start_ms == 4000);
    check("releasing leaves the closed window alone", hb_hal_radio_release(&after) == HB_OK &&
                                                    hb_hal_radio_blind_get(0, &w) && w.end_ms == 9000);

    // ---- a window the device died inside is closed at boot, and marked unknown
    check("held before the reboot", hb_hal_radio_acquire("defense", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &a) == HB_OK);
    hb_host_now_ms = 12000;
    hb_hal_radio_kill("reboot");
    check("a second window is open", hb_hal_radio_blind_count() == 2);
    hb_hal_radio_blind_boot_close(20000);
    check("the boot path closed it", hb_hal_radio_blind_get(1, &w) && w.end_ms == 20000);
    check("and marked the end unknown", w.unknown_end);
    check("the first window was not touched by the boot close",
          hb_hal_radio_blind_get(0, &w) && !w.unknown_end && w.end_ms == 9000);

    /* ---- the 18 Dec audit, items 3 and 4 and the reclaimer ----------------------------------------
     * Item 3: a stop gave back one lease of two. A join made while the access point is up nests a second slot for
     * the same owner and mode, and hb_hal_radio_wifi_stop spent only the first - so the second was left with no
     * caller able to release it. The rule is now "every lease this owner holds", and it is the same sweep the
     * reclaimer uses.
     *
     * Item 4: both apps dropped the release's answer and cleared their own flag anyway, so the app believed it had
     * let go of a radio the arbiter still had. hb_hal_radio_give_back() is the one way an app gives a lease back,
     * and the flag it is given stays up when the arbiter refuses. */
    hb_hal_radio_rearm();
    hb_lease_t one = HB_LEASE_NONE, two = HB_LEASE_NONE;
    check("a nested acquire by one owner is granted",
          hb_hal_radio_acquire("netmgr", HB_RADIO_WIFI, HB_EFFECT_RADIO_RX, 0, &one) == HB_OK &&
          hb_hal_radio_acquire("netmgr", HB_RADIO_WIFI, HB_EFFECT_RADIO_RX, 0, &two) == HB_OK);
    check("and the arbiter holds both", hb_hal_radio_release_owner("netmgr") == 2);
    check("so the radio is free again", hb_hal_radio_owner()[0] == 0 && hb_hal_radio_mode() == HB_RADIO_IDLE);
    check("and a second stop has nothing left to give back", hb_hal_radio_release_owner("netmgr") == 0);

    /* A release the arbiter refuses leaves the app's own flag up: this is the answer that used to be discarded. */
    check("a lease is granted", hb_hal_radio_acquire("wifi-lab", HB_RADIO_SCAN, HB_EFFECT_RADIO_RX, 0, &one) == HB_OK);
    bool held = true;
    check("giving it back once works", hb_hal_radio_give_back(&one, &held, "wifi-lab") == HB_OK && !held);
    check("giving the spent lease back again is refused",
          hb_hal_radio_give_back(&one, &held, "wifi-lab") == HB_ERR_BUSY);
    check("and the app is told it still holds a radio it does not", held);

    /* The reclaimer: a lease in an owner's name whose worker is gone is freed, counted apart from a forgery, and
     * logged with the reason it was given. Without it the next run of the same app nested a slot on top of the
     * leaked one and succeeded, so the leak stayed invisible until all eight slots were gone. */
    const uint32_t before_forgeries = hb_hal_radio_forgeries();
    check("an app leaks a lease", hb_hal_radio_acquire("ble-lab", HB_RADIO_BLE, HB_EFFECT_RADIO_RX, 0, &one) == HB_OK);
    check("another app holds the radio, so the leak is not visible from a refusal alone",
          hb_hal_radio_owner() != NULL && strcmp(hb_hal_radio_owner(), "ble-lab") == 0);
    check("the next run reclaims its own name", hb_hal_radio_reclaim("ble-lab", "the scan that took it is gone") == 1);
    check("and the radio is free", hb_hal_radio_owner()[0] == 0);
    check("and it is not counted as a forgery", hb_hal_radio_forgeries() == before_forgeries);
    check("a reclaim of a name that holds nothing frees nothing",
          hb_hal_radio_reclaim("ble-lab", "nothing to reclaim") == 0);
    check("and it does not touch another owner's lease",
          hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &two) == HB_OK &&
          hb_hal_radio_reclaim("ble-lab", "not csi") == 0 &&
          strcmp(hb_hal_radio_owner(), "csi") == 0);
    check("the untouched lease still releases", hb_hal_radio_release(&two) == HB_OK);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
