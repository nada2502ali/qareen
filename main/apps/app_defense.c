#include "hb_apps.h"
#include "hb_claim.h"
#include "hb_hal.h"
#include "hb_log.h"
#include <stdio.h>
#include <string.h>

#define MAX_SSID 10
static volatile uint32_t s_deauth, s_beacon, s_frames, s_twin;
static char s_ssid[MAX_SSID][33];
static uint8_t s_bssid[MAX_SSID][6];
static volatile int s_nssid;
static bool s_monitoring;
static lv_obj_t *s_list;
static lv_timer_t *s_poll;

// Runs in the Wi-Fi task: counters and fixed buffers only, no allocation,
// no logging, no LVGL.
static void frame_cb(const uint8_t *f, int len, int8_t rssi)
{
    (void)rssi;
    if (len < 24) return;
    s_frames++;
    uint16_t fc = (uint16_t)(f[0] | (f[1] << 8));
    uint8_t type = (fc >> 2) & 3, sub = (fc >> 4) & 0xF;
    if (type != 0) return;

    if (sub == 12 || sub == 10) { s_deauth++; return; }   // deauth / disassoc
    if (sub != 8 || len < 38) return;                      // beacon
    s_beacon++;

    const uint8_t *bssid = f + 16;
    int i = 36;
    while (i + 1 < len) {
        uint8_t id = f[i], l = f[i + 1];
        if (i + 2 + l > len) break;
        if (id == 0 && l > 0 && l <= 32) {
            char name[33];
            memcpy(name, &f[i + 2], l);
            name[l] = 0;
            for (int k = 0; k < s_nssid; k++) {
                if (strcmp(s_ssid[k], name) == 0) {
                    // Same SSID from a second BSSID: the shape of an evil twin.
                    // It is a candidate, not a finding, and the row says so.
                    if (memcmp(s_bssid[k], bssid, 6) != 0) s_twin++;
                    return;
                }
            }
            if (s_nssid < MAX_SSID) {
                strncpy(s_ssid[s_nssid], name, 32);
                s_ssid[s_nssid][32] = 0;
                memcpy(s_bssid[s_nssid], bssid, 6);
                s_nssid++;
            }
            return;
        }
        i += 2 + l;
    }
}

static void start_monitor(void)
{
    if (s_monitoring) return;
    if (hb_hal_radio_acquire("defense", HB_RADIO_MONITOR) != HB_OK) {
        HB_LOGW("defense", "radio busy: %s", hb_hal_radio_owner());
        return;
    }
    s_deauth = s_beacon = s_frames = s_twin = 0;
    s_nssid = 0;
    if (hb_hal_wifi_promiscuous(true, frame_cb) == HB_OK) {
        s_monitoring = true;
        HB_LOGI("defense", "passive monitor started");
    } else {
        hb_hal_radio_release("defense");
    }
}

static void stop_monitor(void)
{
    if (!s_monitoring) return;
    hb_hal_wifi_promiscuous(false, NULL);
    hb_hal_radio_release("defense");
    s_monitoring = false;
}

static void refresh(void)
{
    if (!s_list) return;
    lv_obj_clean(s_list);
    char b[40];
    snprintf(b, sizeof(b), "%s", s_monitoring ? "MONITORING" : "stopped");
    hb_app_row(s_list, "State", b, s_monitoring ? HB_C_OK : HB_C_DISABLED);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_frames);
    hb_app_row(s_list, "Frames seen", b, HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_beacon);
    hb_app_row(s_list, "Beacons", b, HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_deauth);
    hb_app_row(s_list, "Deauth / disassoc", b, s_deauth ? HB_C_DANGER : HB_C_TXT);
    snprintf(b, sizeof(b), "%lu", (unsigned long)s_twin);
    hb_app_row(s_list, "Same SSID, 2nd BSSID", b, s_twin ? HB_C_WARN : HB_C_TXT);
    hb_app_row(s_list, "Claim", hb_claim_label(hb_claim_from_rules(s_deauth > 0 ? 1 : 0, s_deauth > 0)),
               s_deauth ? HB_C_WARN : HB_C_DISABLED);
    // Stated limits, not hidden internals: 13 channels at a 400 ms dwell is a
    // 5.2 s cycle. The 27 percent lives in the footnote so the claim row is
    // never the one that gets pushed off the panel.
    hb_app_row(s_list, "Sweep cycle", "13 ch x 400 ms = 5.2 s", HB_C_TXT2);
    for (int i = 0; i < s_nssid && i < 4; i++)
        hb_app_row(s_list, s_ssid[i], "beacon", HB_C_TXT2);
}

static void poll_cb(lv_timer_t *t) { (void)t; refresh(); }

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    if (s_monitoring) stop_monitor();
    else start_monitor();
    refresh();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    lv_obj_t *p = hb_app_panel(parent, "WIRELESS DEFENSE", 240);
    lv_obj_t *body = lv_obj_create(p);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, lv_pct(100), 200);
    lv_obj_align(body, LV_ALIGN_TOP_LEFT, 0, 20);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 2, 0);
    s_list = body;

    hb_app_note(parent, "Receive only. These are the frames this radio can hear: it cannot see a network "
                        "it is out of range of, and it does not transmit anything. A 1 s burst is heard on "
                        "about 27% of sweeps at the stated dwell.", HB_C_TXT2);

    lv_obj_t *bar = hb_app_panel(parent, NULL, 44);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    hb_button(bar, "START / STOP", HB_C_OK, toggle_cb, NULL);
    s_poll = lv_timer_create(poll_cb, 600, NULL);
    refresh();
    return body;
}

static hb_result_t start(void) { start_monitor(); return HB_OK; }
static void stop(void)
{
    stop_monitor();
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
}

static const hb_app_t APP = {
    .id = "defense", .name = "Defense Center", .summary = "Rogue AP and deauth anomaly watch",
    .cat = HB_CAT_DEFENSIVE, .perms = HB_PERM_NET_READ, .icon = "defense",
    .start = start, .stop = stop, .view = view,
};

void hb_app_defense_register(void) { hb_app_register(&APP); }
