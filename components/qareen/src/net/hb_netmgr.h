#pragma once
#include "hb_types.h"
#include "hb_effect.h"
#include <stdbool.h>
#include <stddef.h>

// The management surface. Off by default, and when it is on it answers only to a
// token that was generated on this device: there are no default credentials in
// the build, and no page is served without the token.
void hb_netmgr_init(void);

hb_result_t hb_netmgr_ap_start(void);
void hb_netmgr_ap_stop(void);
bool hb_netmgr_ap_running(void);
const char *hb_netmgr_ap_ssid(void);
const char *hb_netmgr_ap_pass(void);   // shown on the device screen, never logged
const char *hb_netmgr_token(void);

// File transfer is a separate switch and starts off. Status needs only the token.
bool hb_netmgr_xfer_enabled(void);
hb_result_t hb_netmgr_set_xfer(bool on);

/* The AP and the transfer switch as gated effect bodies, so the console and the
 * Settings screen run one implementation through one gate. */
hb_result_t hb_netmgr_effect_ap_on(void *ctx, hb_effect_proof_t *p);
hb_result_t hb_netmgr_effect_ap_off(void *ctx, hb_effect_proof_t *p);
hb_result_t hb_netmgr_effect_xfer_on(void *ctx, hb_effect_proof_t *p);
hb_result_t hb_netmgr_effect_xfer_off(void *ctx, hb_effect_proof_t *p);

hb_result_t hb_netmgr_join(const char *ssid, const char *pass);
/* Q422 closed: join the access point that was picked, not whatever answers to its name. A scan hands back a BSSID and an
 * SSID; joining by SSID alone lets the driver choose, so the AP whose channel, security and signal the person was
 * looking at is not necessarily the AP they associate with - and on a network with a twin, that is the attack the
 * Defense page exists to name. The SSID stays as the hint the driver matches against. */
hb_result_t hb_netmgr_join_bssid(const char *ssid, const char *pass, const uint8_t bssid[6]);
hb_result_t hb_netmgr_forget(void);
bool hb_netmgr_joined(void);
const char *hb_netmgr_ip(void);
