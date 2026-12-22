// deps: ../../components/qareen/src/net/hb_netmgr.c ../../components/qareen/src/core/hb_effect.c ../tests/stub_net_hal.c ../tests/stub_hal.c ../tests/stub_log.c
// Item 9b: the access point's two causes, two codes, and the half state that is not an effect.
//
// The 18 Dec audit, items 1 and 2, are here too: a join takes a lease through the arbiter's mode call and gave it
// back on no path at all, and both failure paths returned with the lease still held. The stub now hands out a real
// lease and takes it back once, so "netmgr gives the radio back" is a fact this suite measures rather than a
// sentence in a comment.
//
// hb_netmgr_effect_ap_on() used to answer `(ap_start() == HB_OK && web_start() == HB_OK) ? HB_OK : HB_ERR_STATE`, so a
// radio that would not come up and a file server that would not start arrived at the surface as one number. It now
// returns the access point's own code and HB_ERR_WEB for the web server, and it gives the access point back when the
// server fails - a failure that leaves the thing it failed to do half done reads as ON while serving nothing.
//
// The web server is the variable here, so it is this suite's own definition rather than the device's: the question is
// what hb_netmgr does with an answer, not what the server does.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_netmgr.h"
#include "hb_effect.h"
#include "hb_types.h"
#include "esp_wifi.h"

/* N1: hb_netmgr.c prints the gate's own decision at a refusal; this suite drives the AP without a gate. */
const char *hb_hal_radio_refusal(void) { return "refused: stubbed"; }
int hb_hal_radio_refusal_decision(void) { return 0; }
static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* The web server: the variable. */
static hb_result_t s_web = HB_OK;
static int s_web_starts, s_web_stops;
hb_result_t hb_web_start(void) { s_web_starts++; return s_web; }
void hb_web_stop(void) { s_web_stops++; }
esp_err_t esp_wifi_get_mac(wifi_interface_t iface, uint8_t mac[6]);
/* The stub's counters, so the cases below can say what netmgr did with the lease it was granted. */
extern int s_leases_out, s_leases_back;
void stub_net_hal_reset_leases(void);
void stub_net_hal_wifi_start(hb_result_t r);

int main(void)
{
    printf("test_netmgr_ap: two causes, two codes\n");
    /* The access secrets the module refuses without: a device that minted none serves an open network with an empty
     * token, which is the state Q156 closed. The suite gives it both so the subject is the two codes, not the secrets. */
    hb_config_set_str("ap_token", "0123456789abcdef");
    hb_config_set_str("ap_pass", "abcdefgh1234");
    hb_netmgr_init();
    hb_effect_proof_t proof;

    /* The good path: the access point comes up, the server comes up, and the proof says so. */
    memset(&proof, 0, sizeof proof);
    check("the access point comes up and the server starts", hb_netmgr_effect_ap_on(NULL, &proof) == HB_OK);
    check("and the access point is running", hb_netmgr_ap_running());
    check("and the proof reads back that it is up", proof.proved && strstr(proof.value, "ap_running=1") != NULL);
    (void)hb_netmgr_ap_stop();

    /* The web server fails: its own code, and the access point given back. This is the half state nothing has watched
     * since it was fixed. */
    s_web = HB_ERR_WEB;
    memset(&proof, 0, sizeof proof);
    check("a failed server is HB_ERR_WEB, its own code", hb_netmgr_effect_ap_on(NULL, &proof) == HB_ERR_WEB);
    check("and the access point is given back", !hb_netmgr_ap_running());
    check("and the proof reads back that it went down", !proof.proved && strstr(proof.value, "ap_running=0") != NULL);
    s_web = HB_OK;

    /* --- audit item 1: a join gives its lease back ------------------------------------------------ */
    stub_net_hal_reset_leases();
    check("a join the driver accepts succeeds", hb_netmgr_join_bssid("NET", NULL, NULL) == HB_OK);
    check("and it took exactly one lease", s_leases_out == 1);
    check("and it gave it back: a join is an operation, not a hold", s_leases_back == 1);

    /* --- audit item 2: the start failure path gives the lease back -------------------------------- */
    stub_net_hal_reset_leases();
    stub_net_hal_wifi_start(HB_ERR);
    check("a join the driver will not start fails", hb_netmgr_join_bssid("NET", NULL, NULL) == HB_ERR);
    check("and the lease it took is given back", s_leases_out == 1 && s_leases_back == 1);
    stub_net_hal_wifi_start(HB_OK);

    /* --- audit item 2, the access point's start path ---------------------------------------------- */
    stub_net_hal_reset_leases();
    stub_net_hal_wifi_start(HB_ERR);
    check("an access point the driver will not start fails", hb_netmgr_ap_start() == HB_ERR);
    check("and its lease is given back", s_leases_out == 1 && s_leases_back == 1);
    check("and the access point does not report itself up", !hb_netmgr_ap_running());
    stub_net_hal_wifi_start(HB_OK);

    /* --- the access point that does come up keeps its lease until it is stopped ------------------- */
    stub_net_hal_reset_leases();
    check("the access point comes up again", hb_netmgr_ap_start() == HB_OK);
    check("and it keeps the lease while it serves", s_leases_out == 1 && s_leases_back == 0);
    hb_netmgr_ap_stop();
    check("and stopping it gives the lease back", s_leases_back == 1);

    printf("test_netmgr_ap: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
