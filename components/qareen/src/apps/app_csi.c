#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_effect_id.h"
#include "hb_toolkit.h"
#include "hb_theme.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include "hb_log.h"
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
    /* The arbiter's way back, as on the defense page. */
    hb_hal_radio_reclaim("csi", "a capture run of this app ended without giving the radio back");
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
        if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "csi");
        return hb_app_refuse("the channel-state interface, which would not open");
    }
    s_pkts = 0;
    s_base = 0;
    s_running = true;
    if (s_spark) hb_spark_clear(s_spark);
    return HB_OK;
}

static void toggle_cb(lv_event_t *e);

static void root_deleted_cb(lv_event_t *e)
{
    (void)e;
    if (s_tick) { lv_timer_delete(s_tick); s_tick = NULL; }
    s_spark = s_state = s_read = s_base_lab = NULL;
}

/* A15: the stop path's answer, which used to be dropped. hb_hal_wifi_csi(false) can refuse, and the old code gave the
 * radio back and told the page STOPPED anyway - so the promiscuous filter kept running, the arbiter believed the radio
 * was free, and the next app could take it while this one was still reading frames. The Q85 shape, in the stop path.
 *
 * A refusal leaves the radio held and the page running, because both of those are still true: the filter is up. The
 * honest state is "could not stop", which the row word says, and the next start's reclaim is what clears a lease left
 * by a stop that could not be completed. */
static hb_result_t stop_csi(void)
{
    if (!s_running) return HB_OK;
    const hb_result_t r = hb_hal_wifi_csi("csi", false, NULL);
    if (r != HB_OK) {
        HB_LOGW("csi", "the interface would not close: %s - the radio stays held", hb_result_name(r));
        return r;
    }
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "csi");
    s_running = false;
    return HB_OK;
}

#ifdef HB_HOST_BUILD
/* A15: the state the stop path leaves, for a probe that drives the app's own start and stop. */
bool hb_app_csi_test_running(void) { return s_running; }
#endif

static void gone_cb(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    if (o == s_state) s_state = NULL;
    if (o == s_read) s_read = NULL;
    if (o == s_spark) s_spark = NULL;
}

static void page_fill(void);
static const char *row_word(uint32_t *col);

static void tick_cb(lv_timer_t *t)
{
    (void)t;
    if (!s_read) return;
    uint16_t m = s_metric;
    // The baseline follows the room slowly; a spike above twice the baseline is
    // reported as motion. Uncalibrated on purpose, and labelled that way.
    if (s_base == 0) s_base = m;
    else s_base = (uint16_t)((s_base * 15 + m) / 16);

    uint32_t col = HB_C_TXT2;
    const char *state = row_word(&col);

    /* The head's word and the row's are one fact: when the word changes the page is rebuilt so both say the same thing,
     * and when only the numbers change the two labels are written in place. */
    static const char *s_shown;
    if (!s_shown || strcmp(s_shown, state) != 0) {
        s_shown = state;
        page_fill();
        return;
    }
    if (s_state) { lv_label_set_text(s_state, state); lv_obj_set_style_text_color(s_state, hb_hex(col), 0); }
    if (s_read) {
        char b[64];
        /* Short enough for the row's value slot: the long form ("%u pkts   metric %u   baseline %u") ran 306 px in a
         * 230 px slot and check_layout read it as a value drawn outside its row and off the page. The three numbers are
         * the same three; the words around them move to the row's description. */
        snprintf(b, sizeof(b), "%u p / m%u / b%u", (unsigned)s_pkts, (unsigned)m, (unsigned)s_base);
        lv_label_set_text(s_read, b);
    }
    if (s_spark && s_running && s_pkts) hb_spark_push(s_spark, (int8_t)(m > 127 ? 127 : m));
}

static lv_obj_t *s_page;
static lv_obj_t *s_parent;

/* The state word for the sheet's head: the same three answers the row used to carry, in the slot the sheet puts a
 * page's state in. The row keeps the sentence; the head carries the word. */
/* The head's word is the page's own state - is it listening or not - and the row's is what it reads. Two facts, so
 * they are two words: a head that repeated the row's "still" would say nothing about whether the radio is on. */
static const char *state_word(void)
{
    return s_running ? "RUNNING" : "STOPPED";
}

/* The row's value: the same four answers the tick produces, short enough for the slot, and the colour each one earns.
 * "No frames yet" is the normal state of a page that has just opened - not a fault - so it takes the tree's unsettled
 * colour rather than the warning one; motion is the only one that is worth a colour of its own, and it is a shape, not
 * a fault, so it is the accent and not the danger colour. */
static const char *row_word(uint32_t *col)
{
    if (!s_running) { *col = HB_C_DISABLED; return "STOPPED"; }
    if (s_pkts == 0) { *col = HB_C_TXT2; return "NO FRAMES YET"; }
    if (s_base > 0 && s_metric > (uint16_t)(s_base * 2) && s_metric > 40) { *col = HB_C_WARN; return "MOTION"; }
    *col = HB_C_OK;
    return "STILL";
}

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);

    s_state = s_read = s_spark = NULL;
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > DEFENSE > MOVEMENT", "MOVEMENT", state_word());
    s_page = pg.page;
    lv_obj_t *body = pg.body;

    /* What it reads, and what it has read. Both are labels the 500 ms tick writes; each clears its own pointer when it
     * dies, so a rebuild under a press cannot leave the tick writing into a freed object (Q15, Q616). */
    {
        uint32_t col = HB_C_TXT2;
        const char *w = row_word(&col);
        lv_obj_t *r = hb_sheet_row_static(body, "STATE", "Whether the channel is still, changed, or silent", w, col, false);
        /* The value label, not the child at index 1: the row's children are name, description, value, and counting
         * them wrote the live state into the description slot - which is how "no frames: nothing heard" appeared
         * where the sentence belongs, at the left, in the warning colour. */
        s_state = hb_sheet_row_value(r);
        if (s_state) lv_obj_add_event_cb(s_state, gone_cb, LV_EVENT_DELETE, NULL);
    }
    {
        lv_obj_t *r = hb_sheet_row_static(body, "READING", "packets / metric / baseline", "--", HB_C_TXT2, false);
        s_read = hb_sheet_row_value(r);
        if (s_read) lv_obj_add_event_cb(s_read, gone_cb, LV_EVENT_DELETE, NULL);
    }

    /* The trace, as wide as the body it sits in: a chart wider than its box is a chart drawn over the edge. */
    {
        lv_coord_t sw = lv_obj_get_content_width(body);
        if (sw <= 0) sw = W - 40;
        s_spark = hb_spark(body, (uint16_t)sw, 40, 0, 127);
        if (s_spark) {
            lv_obj_add_event_cb(s_spark, gone_cb, LV_EVENT_DELETE, NULL);
            if (s_running && s_pkts) hb_spark_push(s_spark, (int8_t)(s_metric > 127 ? 127 : s_metric));
        }
    }

    /* The press is a row, the sheet's shape for an action; the footer carries words about gestures. */
    {
        lv_obj_t *t = hb_sheet_row(body, "START / STOP", "Takes the radio for receive only", s_running ? "STOP" : "START",
                                   s_running ? HB_C_WARN : HB_C_OK, true);
        if (t) {
            lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(t, toggle_cb, LV_EVENT_CLICKED, NULL);
        }
    }

    {
        lv_obj_t *w = hb_label(body, "Receive only. The metric is the mean deviation of the subcarrier amplitudes: a "
                                     "shape, not a measurement. The threshold is uncalibrated until it is set in a still "
                                     "room on a real board, so treat 'motion' as 'the channel changed', and nothing more.",
                               HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(w, lv_pct(100));
        lv_obj_set_style_pad_left(w, 2, 0);
        lv_obj_set_style_pad_top(w, 2, 0);
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
    (void)H;
}

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    /* A15: a stop that was refused leaves the page running, and page_fill draws that state rather than a STOPPED the
     * filter contradicts. */
    if (s_running) (void)stop_csi();
    else start_csi();
    page_fill();
}

static lv_obj_t *view(lv_obj_t *parent)
{
    /* The sheet's page covers the app's own chrome: its head is the only header. page_fill builds the page through
     * hb_sheet_page_begin, so this returns that page rather than drawing a second one around it. */
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    lv_obj_add_event_cb(parent, root_deleted_cb, LV_EVENT_DELETE, NULL);
    if (s_tick) { lv_timer_delete(s_tick); s_tick = NULL; }
    page_fill();
    s_tick = lv_timer_create(tick_cb, 500, NULL);
    return s_page;
}

static hb_result_t start(void) { return start_csi(); }
static void stop(void)
{
    // The page is about to be emptied, so the timer that writes to it goes first.
    if (s_tick) { lv_timer_delete(s_tick); s_tick = NULL; }
    (void)stop_csi();   /* A15: a refusal keeps the radio held and says so in the log; the reclaim on the next start
                         * is what clears a lease left by a stop that could not complete. */
}

/* Q886: no permission, because this page reads no IP network. It listens to channel state through the radio's own
 * capture and holds a monitor lease; nothing it does opens a socket. The bit it used to hold stays in the table,
 * unconsumed, until A5's socket layer declares it. */
static const hb_app_t APP = {
    .id = "csi", .name = "Movement", .summary = "Motion from channel state, receive only",
    .cat = HB_CAT_DEFENCE, .perms = 0, .icon = "monitor",
    .start = start, .stop = stop, .view = view,
};

hb_result_t hb_app_csi_register(void) { return hb_app_register(&APP); }
