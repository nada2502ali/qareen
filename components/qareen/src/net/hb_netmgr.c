#include "hb_netmgr.h"
#include "hb_config.h"
#include "hb_effect.h"
#include "hb_web.h"
#include "hb_hal.h"
#include "hb_log.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include <string.h>
#include <stdio.h>

static char s_ssid[24], s_pass[20], s_token[20];
static bool s_ap, s_joined, s_xfer, s_wifi_ok;
/* The audit of 18 Dec, item 1: the mode call takes a lease and used to throw the handle away, so nothing in this
 * file could give it back and a successful join held the radio for the rest of the boot. The access point keeps
 * its lease for as long as it is serving; the join is an operation and gives its lease back when the association
 * has been asked for. */
static hb_lease_t s_ap_lease;
static char s_ip[16] = "--";

static void gen_hex(char *out, size_t bytes, const char *alphabet)
{
    static const char *hexd = "0123456789abcdef";
    for (size_t i = 0; i < bytes; i++) {
        uint32_t r = esp_random();
        out[i] = alphabet ? alphabet[r % strlen(alphabet)] : hexd[r & 0xF];
    }
    out[bytes] = 0;
}

void hb_netmgr_init(void)
{
    // A device that has never been configured has no token and no password until
    // this runs, and both are random per device: nothing to guess, nothing shared
    // between units.
    hb_config_get_str("ap_token", s_token, sizeof(s_token), "");
    hb_config_get_str("ap_pass", s_pass, sizeof(s_pass), "");
    /* The driver comes up here, at boot, before anything asks it a question. It
     * used to be initialised by the Wi-Fi app's first scan, so esp_wifi_get_mac
     * below and the Settings AP toggle both ran against an uninitialised driver:
     * the AP could not start until someone opened the Wi-Fi app and scanned once
     * (Q16). One driver init, no radio activity. */
    const hb_result_t wr = hb_hal_wifi_ready();
    s_wifi_ok = (wr == HB_OK);
    if (!s_wifi_ok) HB_LOGE("net", "wifi driver did not come up (%d): the AP will refuse", (int)wr);
    uint8_t mac[6] = { 0 };
    // Through the HAL: the radio gate says only interfaces/ touches the driver, and
    // this file used to reach it three times while the gate stayed green (Q111).
    hb_hal_wifi_mac(true, mac);
    snprintf(s_ssid, sizeof(s_ssid), "QAREEN-%02X%02X", mac[4], mac[5]);
    /* The two secrets are generated only now, after the driver is up. They used to
     * be generated at the top of init, at the moment in the boot when the entropy
     * source is least certain, and they are the only thing between the access point
     * and the file surface (Q95). A value that already exists is kept. */
    /* A first boot where the driver does not come up must not mint the two secrets:
     * esp_random's strength before the radio is up is the premise behind the ordering
     * below, and that premise is an IDF implementation fact this tree has NOT verified.
     * The ordering is right either way, so the safe half is taken: no secrets on a
     * failed-radio boot, and the AP start path retries the whole init when it is asked
     * to start. If the radio never comes up the AP refuses and says so, which is the
     * honest state for a device with no access point. */
    if (!s_wifi_ok && (strlen(s_token) < 8 || strlen(s_pass) < 8)) {
        HB_LOGE("net", "no access secrets minted: the radio did not come up, so the "
                       "entropy source this relies on has not been established");
    } else if (strlen(s_token) < 8) {
        gen_hex(s_token, 16, NULL);
        hb_config_set_str("ap_token", s_token);
        HB_LOGI("net", "generated a new access token");
    }
    if (s_wifi_ok && strlen(s_pass) < 8) {
        // No 0/O/1/l: this gets read off a screen and typed by a person.
        gen_hex(s_pass, 12, "abcdefghjkmnpqrstuvwxyz23456789");
        hb_config_set_str("ap_pass", s_pass);
        HB_LOGI("net", "generated a new access point password");
    }
    s_xfer = hb_config_get_bool("xfer_on", false);
    HB_LOGI("net", "ap ssid %s, transfer %s", s_ssid, s_xfer ? "enabled" : "off");
}

hb_result_t hb_netmgr_ap_start(void)
{
    if (s_ap) return HB_OK;
    /* Boot normally has the driver up already; this is the path where it did not,
     * and the answer is reported rather than leaving the toggle to redraw as OFF
     * with nothing said. */
    if (!s_wifi_ok) {
        const hb_result_t wr = hb_hal_wifi_ready();
        s_wifi_ok = (wr == HB_OK);
        if (!s_wifi_ok) {
            HB_LOGE("net", "AP refused: wifi driver is not up");
            return wr;
        }
    }
    /* Q156 closed: the retry above can bring the driver up on a boot that minted no secrets, and
     * this function then configured the AP with an empty password (WIFI_AUTH_OPEN) and served
     * with an empty token. Two secrets that come from the same two config reads must not fail
     * together into "open": without both, there is no access point. */
    if (strlen(s_token) < 8 || strlen(s_pass) < 8) {
        HB_LOGE("net", "AP refused: this boot has no access secrets (the radio came up after "
                       "the point they are minted) - restart the device");
        return HB_ERR_STATE;
    }
    const hb_result_t mr = hb_hal_radio_wifi_mode("netmgr", HB_EFFECT_WIFI_AP, WIFI_MODE_APSTA, &s_ap_lease);
    if (mr != HB_OK) {
        /* Two different refusals, and the person is owed the one that happened. A gate refusal used to be
         * reported as a busy radio with an empty owner name, which sent the operator to a screen that could
         * not help them: no token changes a permission that was never granted. */
        if (mr == HB_ERR_PERM) {
            /* N1: this line named a bit for every gate refusal, including the scope and image ones, so an
             * operator reading the log was sent to a permission that was not the reason. The gate records its
             * decision and this prints it. */
            HB_LOGW("net", "AP refused by the gate: %s",
                    hb_hal_radio_refusal() ? hb_hal_radio_refusal() : "no decision recorded");
            return HB_ERR_PERM;
        }
        HB_LOGE("net", "AP refused: the radio is held by %s", hb_hal_radio_owner());
        return HB_ERR_BUSY;
    }
    /* A failed configuration write after a successful acquire leaves the radio held by
     * an AP that never started, so the acquire is given back on this path (Q105). */
    bool held = true;
    if (hb_hal_wifi_ap_config(s_ssid, s_pass, 6, 1) != HB_OK) {
        hb_hal_radio_give_back(&s_ap_lease, &held, "netmgr");
        return HB_ERR;
    }
    /* The driver is already started when the HAL initialised it, and starting it
     * again reports ESP_ERR_WIFI_STATE, which is not a failure here. A start that
     * fails is a lease given back: this path used to return with the radio still
     * held by an access point that never came up (audit item 2). */
    if (hb_hal_radio_wifi_start(&s_ap_lease) != HB_OK) {
        HB_LOGE("net", "AP start failed: the radio is not ours to start");
        hb_hal_radio_give_back(&s_ap_lease, &held, "netmgr");
        return HB_ERR;
    }
    s_ap = true;
    HB_LOGI("net", "management AP up, one client, WPA2");
    return HB_OK;
}

void hb_netmgr_ap_stop(void)
{
    if (!s_ap) return;
    /* Every lease this owner holds, not the first live slot: a join made while the access point was up nests a
     * second one, and a stop that spent one of two left the other with no caller left to release it (audit
     * item 3). The driver stop is the arbiter's own call, which is where the same rule lives. */
    hb_hal_radio_wifi_stop(&s_ap_lease);
    hb_hal_radio_release_owner("netmgr");
    s_ap = false;
    HB_LOGI("net", "management AP down");
}

bool hb_netmgr_ap_running(void) { return s_ap; }
const char *hb_netmgr_ap_ssid(void) { return s_ssid; }
const char *hb_netmgr_ap_pass(void) { return s_pass; }
const char *hb_netmgr_token(void) { return s_token; }
bool hb_netmgr_xfer_enabled(void) { return s_xfer; }

/* Q373 closed: the write's result was discarded and the switch moved in RAM regardless, so a store that
 * refused it left the console reporting a transfer page that would not be there after the next boot - and
 * the effect's "read-back" proof read s_xfer, the flag this function had just set, so it confirmed the
 * assignment and nothing else. The store is written first, read back, and s_xfer moves only when the store
 * holds the value: a switch that did not persist now fails here instead of at the next power-on. */
hb_result_t hb_netmgr_set_xfer(bool on)
{
    if (hb_config_set_bool("xfer_on", on) != HB_OK) {
        HB_LOGE("net", "the transfer switch did not reach the store: left %s", s_xfer ? "on" : "off");
        return HB_ERR;
    }
    if (!hb_netmgr_xfer_stored(on)) {
        HB_LOGE("net", "the store took the write and does not hold it: transfer left %s",
                s_xfer ? "on" : "off");
        return HB_ERR;
    }
    s_xfer = on;
    HB_LOGI("net", "file transfer %s", on ? "enabled" : "disabled");
    return HB_OK;
}

hb_result_t hb_netmgr_join(const char *ssid, const char *pass)
{
    return hb_netmgr_join_bssid(ssid, pass, NULL);
}

hb_result_t hb_netmgr_join_bssid(const char *ssid, const char *pass, const uint8_t bssid[6])
{
    if (!ssid || !ssid[0]) return HB_ERR_ARG;
    hb_lease_t lease;
    const hb_result_t took = hb_hal_radio_wifi_mode("netmgr", HB_EFFECT_WIFI_JOIN,
                                                    s_ap ? WIFI_MODE_APSTA : WIFI_MODE_STA, &lease);
    if (took != HB_OK) {
        /* Two different refusals, and the person is owed the one that happened: the
         * gate refused the join, or another owner holds the radio. Reporting a
         * gate refusal as "busy" sends the operator to the wrong screen. */
        if (took == HB_ERR_PERM) {
            HB_LOGW("net", "join refused by the gate: %s",
                    hb_hal_radio_refusal() ? hb_hal_radio_refusal() : "no decision recorded");
            return HB_ERR_PERM;
        }
        HB_LOGW("net", "join refused: the radio is held by %s", hb_hal_radio_owner());
        return HB_ERR_BUSY;
    }
    /* Every path out of this function gives the lease back: the join is an operation, not a hold. It used to
     * return on the successful path with the lease still in the arbiter and no handle anywhere in the tree, so
     * every later radio use was refused until the device was rebooted (audit item 1); and the two failure paths
     * returned without giving it back at all (audit item 2). */
    bool held = true;
    /* Same reason as the AP path: a failed configuration write must not leave the radio
     * held by a join that never happened (Q105). */
    if (hb_hal_wifi_sta_config(ssid, pass, bssid) != HB_OK) {
        hb_hal_radio_give_back(&lease, &held, "netmgr");
        return HB_ERR;
    }
    /* The join's own lease, not the access point's: this start is the join's operation, and the lease it presents is
     * the one it took one line above and gives back one line below. */
    if (hb_hal_radio_wifi_start(&lease) != HB_OK) {
        hb_hal_radio_give_back(&lease, &held, "netmgr");
        return HB_ERR;
    }
    hb_hal_radio_give_back(&lease, &held, "netmgr");
    hb_config_set_str("sta_ssid", ssid);
    s_joined = true;
    HB_LOGI("net", "joining %s (%02x:%02x:%02x:%02x:%02x:%02x)", ssid,
            bssid ? bssid[0] : 0, bssid ? bssid[1] : 0, bssid ? bssid[2] : 0,
            bssid ? bssid[3] : 0, bssid ? bssid[4] : 0, bssid ? bssid[5] : 0);
    return HB_OK;
}

hb_result_t hb_netmgr_forget(void)
{
    hb_config_set_str("sta_ssid", "");
    s_joined = false;
    return HB_OK;
}

bool hb_netmgr_joined(void) { return s_joined; }
const char *hb_netmgr_ip(void) { return s_ip; }

/* --- the management AP and the transfer switch, as gated effects -----------
 * The console reached these through hb_effect_run_gated() and the Settings screen
 * called hb_netmgr_ap_start() and hb_web_start() straight from a button handler:
 * one tap brought up a WPA2 access point and a file server with no authorisation,
 * no record and no permission check, while the console refused the same action
 * without a token. The bodies live here so both surfaces run the same code, and
 * each carries the read-back proof the console already had. */
hb_result_t hb_netmgr_effect_ap_on(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    /* Two causes, two codes. This was `(ap_start() == HB_OK && web_start() == HB_OK) ? HB_OK : HB_ERR_STATE`, so a
     * radio held by another app, a boot with no access secrets, a driver that never came up and a file server that
     * would not start all arrived at the surface as one number - and a surface cannot print a reason that was
     * destroyed before it arrived (item 9b). The access point's own failures already have their own codes
     * (HB_ERR_BUSY names the holder, HB_ERR_STATE the missing secrets, whatever the driver answered), so they are
     * returned as they are; the file server failing is HB_ERR_WEB, its own code, because it is a different repair. */
    const hb_result_t ap = hb_netmgr_ap_start();
    char v[48];
    if (ap != HB_OK) {
        snprintf(v, sizeof v, "ap_running=%d", hb_netmgr_ap_running() ? 1 : 0);
        hb_effect_proof_set(p, false, "read-back", v);
        return ap;
    }
    const hb_result_t web = hb_web_start();
    if (web != HB_OK) {
        /* A half-applied effect is not an effect. The access point came up and the file server did not, so the device
         * would serve nothing while the toggle read ON and the record said ap_running=1 - a failure that leaves the
         * thing it failed to do half done. The AP is given back before the failure is returned, and the proof carries
         * the read-back that shows it went down. */
        hb_netmgr_ap_stop();
        snprintf(v, sizeof v, "ap_running=%d", hb_netmgr_ap_running() ? 1 : 0);
        hb_effect_proof_set(p, false, "read-back", v);
        return HB_ERR_WEB;
    }
    snprintf(v, sizeof v, "ap_running=%d", hb_netmgr_ap_running() ? 1 : 0);
    hb_effect_proof_set(p, hb_netmgr_ap_running(), "read-back", v);
    return HB_OK;
}

hb_result_t hb_netmgr_effect_ap_off(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    hb_web_stop();
    hb_netmgr_ap_stop();
    char v[48];
    snprintf(v, sizeof v, "ap_running=%d", hb_netmgr_ap_running() ? 1 : 0);
    hb_effect_proof_set(p, !hb_netmgr_ap_running(), "read-back", v);
    return HB_OK;
}

/* Q373 closed: both proofs read hb_netmgr_xfer_enabled() - the static hb_netmgr_set_xfer() had just written -
 * so a store that dropped the write still produced a green proof, and the switch came back off at the next
 * boot with a record saying it had been observed. The observation is the store, read with the opposite value
 * as the default: a key that is not there reads as the switch it was not asked for, which is a failed proof
 * rather than a silent pass. The effect's own result is part of it too, so a refusal cannot read as proof. */
hb_result_t hb_netmgr_effect_xfer_on(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    const hb_result_t r = hb_netmgr_set_xfer(true);
    const bool stored = hb_netmgr_xfer_stored(true);
    char v[40];
    snprintf(v, sizeof v, "store_xfer=%d", stored ? 1 : 0);
    hb_effect_proof_set(p, r == HB_OK && stored, "read-back", v);
    return r;
}

hb_result_t hb_netmgr_effect_xfer_off(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    const hb_result_t r = hb_netmgr_set_xfer(false);
    const bool stored = hb_netmgr_xfer_stored(false);
    char v[40];
    snprintf(v, sizeof v, "store_xfer=%d", stored ? 1 : 0);
    hb_effect_proof_set(p, r == HB_OK && stored, "read-back", v);
    return r;
}
