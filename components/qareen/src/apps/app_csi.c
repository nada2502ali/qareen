#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_effect_id.h"
#include "hb_toolkit.h"
#include "hb_theme.h"
#include <stdio.h>
#include <string.h>

// Channel state information as a motion sensor: a still room gives a flat
// amplitude profile across the subcarriers, a person moving through the path
// changes it. Receive only. Nothing here is calibrated, and the screen says so:
// the threshold is a shape, not a measurement, until it has been set in a still
// room on a real board.

static volatile uint32_t s_pkts;
static volatile uint16_t s_metric;      // 0..1000, mean absolute deviation
static uint16_t s_base;                 // slow baseline, updated from the UI
static bool s_running;
/* Q407: a lease, not a name. */
static hb_lease_t s_lease;
static bool s_held;
static lv_obj_t *s_spark, *s_state, *s_read, *s_base_lab;
// The tick that writes those labels. It is a timer, and a timer is not a child of
// anything: it kept firing every 500 ms at labels the framework had already
// deleted when the app was left, which is a write into freed objects (Q15).
static lv_timer_t *s_tick;

static void csi_cb(const int8_t *buf, uint16_t len, int8_t rssi)
{
    (void)rssi;
    // Runs in the Wi-Fi task: no allocation, no logging, no LVGL, one pass to the
    // mean and one to the deviation.
    int32_t sum = 0;
    for (uint16_t i = 0; i < len; i++) sum += buf[i];
    int32_t mean = len ? sum / (int32_t)len : 0;
    int32_t dev = 0;
    for (uint16_t i = 0; i < len; i++) {
        int32_t d = buf[i] - mean;
        dev += d < 0 ? -d : d;
    }
    int32_t m = len ? dev / (int32_t)len : 0;
    if (m > 1000) m = 1000;
    s_metric = (uint16_t)m;
    s_pkts++;
}

/* Q364 closed: as in app_defense, a refusal here used to be dropped and the app marked running over it. */
static hb_result_t start_csi(void)
{
    if (s_running) return HB_OK;
    const hb_result_t ar = hb_hal_radio_acquire("csi", HB_RADIO_MONITOR, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (ar != HB_OK) {
        /* Q777: same as the defense page - a refusal has no holder, so it is reported in the gate's words. */
        char what[96];
        if (ar == HB_ERR_BUSY) snprintf(what, sizeof(what), "the radio, held by %s", hb_hal_radio_owner());
        else snprintf(what, sizeof(what), "%s", hb_hal_radio_refusal() ? hb_hal_radio_refusal() : hb_result_name(ar));
        return hb_app_refuse(what);
    }
    s_held = true;
    if (hb_hal_wifi_csi("csi", true, csi_cb) != HB_OK) {
        if (s_held) { hb_hal_radio_release(&s_lease); s_held = false; }
        return hb_app_refuse("the channel-state interface, which would not open");
    }
    s_pkts = 0;
    s_base = 0;
    s_running = true;
    if (s_spark) hb_spark_clear(s_spark);
    return HB_OK;
}

static void root_deleted_cb(lv_event_t *e)
{
    (void)e;
    if (s_tick) { lv_timer_delete(s_tick); s_tick = NULL; }
    s_spark = s_state = s_read = s_base_lab = NULL;
}

static void stop_csi(void)
{
    if (!s_running) return;
    hb_hal_wifi_csi("csi", false, NULL);
    if (s_held) { hb_hal_radio_release(&s_lease); s_held = false; }
    s_running = false;
}

static void gone_cb(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    if (o == s_state) s_state = NULL;
    if (o == s_read) s_read = NULL;
    if (o == s_spark) s_spark = NULL;
}

static void tick_cb(lv_timer_t *t)
{
    (void)t;
    if (!s_read) return;
    uint16_t m = s_metric;
    // The baseline follows the room slowly; a spike above twice the baseline is
    // reported as motion. Uncalibrated on purpose, and labelled that way.
    if (s_base == 0) s_base = m;
    else s_base = (uint16_t)((s_base * 15 + m) / 16);

    const char *state;
    uint32_t col;
    if (!s_running) { state = "stopped"; col = HB_C_DISABLED; }
    else if (s_pkts == 0) { state = "no frames: nothing heard"; col = HB_C_WARN; }
    else if (s_base > 0 && m > (uint16_t)(s_base * 2) && m > 40) { state = "motion"; col = HB_C_WARN; }
    else { state = "still"; col = HB_C_OK; }

    if (s_state) { lv_label_set_text(s_state, state); lv_obj_set_style_text_color(s_state, hb_hex(col), 0); }
    if (s_read) {
        char b[64];
        snprintf(b, sizeof(b), "%u pkts   metric %u   baseline %u", (unsigned)s_pkts, (unsigned)m, (unsigned)s_base);
        lv_label_set_text(s_read, b);
    }
    if (s_spark && s_running && s_pkts) hb_spark_push(s_spark, (int8_t)(m > 127 ? 127 : m));
}

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    if (s_running) stop_csi();
    else start_csi();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape. The chart and the caveat
    // live in the list rather than above it: on a 240x240 board three stacked
    // blocks pushed the button off the page, and a button nobody can reach is a
    // feature nobody has.
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button(bar, "START / STOP", HB_C_OK, toggle_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "CSI MOTION", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_style_pad_row(body, 4, 0);
    lv_obj_move_to_index(p, 0);

    s_state = hb_app_row(body, "State", "stopped", HB_C_DISABLED);
    s_state = lv_obj_get_child(s_state, 1);
    s_read = hb_app_row(body, "Reading", "--", HB_C_TXT2);
    s_read = lv_obj_get_child(s_read, 1);
    // As wide as the body it sits in, measured, not the 700 px the panel used to
    // clip: a chart wider than its box is a chart drawn over the edge.
    lv_coord_t sw = lv_obj_get_content_width(body);
    if (sw <= 0) sw = lv_display_get_horizontal_resolution(lv_obj_get_display(body)) - 40;
    s_spark = hb_spark(body, (uint16_t)sw, 40, 0, 127);
    /* Q616: the timer's pointers must not outlive the labels they name. root_deleted_cb fires when the page's root is
     * destroyed, and a page that is rebuilt under a press frees its rows without destroying the root - the 500 ms tick
     * then wrote through a label that was gone (a crash the driven probe found on this page, and the same shape on
     * device). Each object clears its own pointer when it dies, so no path has to remember. */
    lv_obj_add_event_cb(s_state, gone_cb, LV_EVENT_DELETE, NULL);
    lv_obj_add_event_cb(s_read, gone_cb, LV_EVENT_DELETE, NULL);
    lv_obj_add_event_cb(s_spark, gone_cb, LV_EVENT_DELETE, NULL);
    hb_app_note(body, "Receive only. The metric is the mean deviation of the subcarrier amplitudes: a shape, not a "
                       "measurement. The threshold is uncalibrated until it is set in a still room on a real board, so "
                       "treat 'motion' as 'the channel changed', and nothing more.", HB_C_TXT2);

    /* One timer, whatever the number of visits: a second view() replaces the first
     * timer instead of adding another. */
    if (s_tick) { lv_timer_delete(s_tick); s_tick = NULL; }
    s_tick = lv_timer_create(tick_cb, 500, NULL);
    /* And a path that never reaches stop() still cleans up: the timer dies with
     * the page it writes to. */
    lv_obj_add_event_cb(parent, root_deleted_cb, LV_EVENT_DELETE, NULL);
    (void)s_base_lab;
    hb_app_body_fit(body);
    return body;
}

static hb_result_t start(void) { return start_csi(); }
static void stop(void)
{
    // The page is about to be emptied, so the timer that writes to it goes first.
    if (s_tick) { lv_timer_delete(s_tick); s_tick = NULL; }
    stop_csi();
}

static const hb_app_t APP = {
    .id = "csi", .name = "Movement", .summary = "Motion from channel state, receive only",
    .cat = HB_CAT_DEFENSIVE, .perms = HB_PERM_NET_READ, .icon = "monitor",
    .start = start, .stop = stop, .view = view,
};

void hb_app_csi_register(void) { hb_app_register(&APP); }
