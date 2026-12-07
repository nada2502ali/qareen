#pragma once
#include "hb_types.h"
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

hb_result_t hb_netmgr_join(const char *ssid, const char *pass);
hb_result_t hb_netmgr_forget(void);
bool hb_netmgr_joined(void);
const char *hb_netmgr_ip(void);
