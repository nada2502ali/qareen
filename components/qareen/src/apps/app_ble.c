#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_effect_id.h"
#include "hb_gate.h"
#include "hb_task.h"
#include "hb_app.h"
#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_toolkit.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

/* BLE, drawn the way the sheet draws it (docs/DESIGN/sheet, screen 7 ADVERTISERS NEARBY). The page is the sheet's
 * scan run: the count at the top with the elapsed time under it in words, one row per advertiser carrying its
 * address prefix and its signal strength with a four-bar meter, the STOP row at the foot of the list and BACK as
 * the last row of the viewport. The app scans and lists; it has no connect path and no pairing path, so the page
 * offers neither and no row pretends to.
 *
 * Nothing on this page is invented. The count is the number of rows drawn, the dBm is what the scan returned, the
 * bars are that dBm in four steps, and the address prefix is the first two bytes the advertiser sent. */

static hb_task_t s_task;
/* Q407: the radio is held by a lease, and the owner string is only a label. */
static hb_lease_t s_lease;
static bool s_held;
static volatile bool s_dirty, s_busy;
/* The 18 Dec audit, item 13: a stop is a request, not an outcome. The flag used to drop the moment the row was pressed,
 * while the worker was still inside its eight-second scan and still held the radio - so the page drew "LAST SCAN n S"
 * over a scan that was running, and the next Scan press answered "Scan did not start" about a scan that had never
 * stopped. Wi-Fi already keeps the flag until the worker clears it; this is the same rule. */
static volatile bool s_stopping;
/* Q725: see app_wifi.c - a scan that finished is not a crash. */
static volatile bool s_completed;
static lv_timer_t *s_poll;
static lv_obj_t *s_page;
static uint32_t s_started_ms;   /* when the running scan started, for the elapsed words */
static uint32_t s_last_ms;      /* how long the last finished scan ran */
static bool s_ran_once;
/* A display fact only. The strings are static and the worker never touches LVGL. */
static const char *volatile s_scan_refusal;

/* Q400: a task that ended is not a task that crashed. Asked on the way out, and it reads the
 * cancel flag: a stop the operator asked for raises nothing. */
static void task_exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel && !s_completed) hb_app_note_crash("ble");
}

static void work(void *arg)
{
    (void)arg;
    s_completed = false;
    s_scan_refusal = NULL;
    /* The arbiter's way back, as in app_wifi: a live lease in this app's name here is a previous run's, and
     * nesting a new slot on top of it is how a leak stays hidden. */
    hb_hal_radio_reclaim("ble-lab", "a scan of this app ended without giving the radio back");
    const hb_result_t acquired = hb_hal_radio_acquire("ble-lab", HB_RADIO_BLE, HB_EFFECT_RADIO_RX, 0, &s_lease);
    if (acquired != HB_OK) {
        s_scan_refusal = acquired == HB_ERR_PERM
            ? hb_gate_decision_short((hb_gate_decision_t)hb_hal_radio_refusal_decision())
            : acquired == HB_ERR_BUSY ? "radio busy" : "Scan did not start";
        s_dirty = true;
        s_busy = false;
        s_completed = true;
        return;
    }
    s_held = true;
    size_t n = 0;
    const hb_result_t scanned = hb_hal_ble_scan(8000, &n);
    /* The answer is read: a release the arbiter refuses leaves s_held true (audit item 4). */
    if (s_held) hb_hal_radio_give_back(&s_lease, &s_held, "ble-lab");
    s_last_ms = lv_tick_elaps(s_started_ms);
    s_ran_once = scanned == HB_OK;
    if (!s_ran_once) s_scan_refusal = "Scan failed";
    s_dirty = true;
    s_busy = false;
    s_stopping = false;   /* the stop the operator asked for is over when the worker says so, not when it was pressed */
    s_completed = true;
}

/* One row of the page, whether it is a device, the STOP row or the pinned BACK: same paint, same border, same
 * focus colour, so the three cannot drift apart. */
static void stop_cb(lv_event_t *e)
{
    (void)e;
    /* Cancel only, here as in Wi-Fi: the worker holds the lease and is the one that gives it back. A stop from the
     * page cancels the scan; the list stays on the glass, which is what the row promises. */
    if (!s_busy) return;
    hb_task_cancel(&s_task);
    s_stopping = true;
    s_scan_refusal = "stopping: radio released when the scan ends";
    s_dirty = true;
}

static void scan_cb(lv_event_t *e)
{
    (void)e;
    /* A press while a scan is running says so in Wi-Fi's words rather than falling through to the refusal a failed
     * start writes - "Scan did not start" was a sentence about a scan that was already going. */
    if (s_busy) { s_scan_refusal = "scan already running"; s_dirty = true; return; }
    s_scan_refusal = NULL;
    s_busy = true;
    s_started_ms = lv_tick_get();
    /* The result is read: a refused start used to leave the page scanning forever, because the app set its own flag
     * and never asked whether the task existed (Q12). */
    hb_task_set_exit(&s_task, task_exited, NULL);
    if (hb_task_start(&s_task, "ble_scan", work, NULL, 6144, 4) != HB_OK) {
        s_scan_refusal = "Scan did not start";
        s_busy = false;
    }
    s_dirty = true;
}

/* The words under the count. They say what is true of the scan right now: running, finished with a time, or not
 * started. A scan that never ran has no elapsed time to show, and inventing one would be a reading the app did not
 * take. */
static void elapsed_words(char *out, size_t cap)
{
    const unsigned long el = (unsigned long)(lv_tick_elaps(s_started_ms) / 1000u);
    /* No elapsed time before a second has passed: "SCANNING 0 S" reads as a measurement that was taken, and none
     * had been. */
    if (s_busy && el == 0) snprintf(out, cap, "SCANNING");
    else if (s_busy) snprintf(out, cap, "SCANNING %lu S", el);
    else if (s_ran_once) snprintf(out, cap, "LAST SCAN %lu S", (unsigned long)(s_last_ms / 1000u));
    else snprintf(out, cap, "NOT SCANNED YET");
}

static lv_obj_t *s_parent;
static lv_obj_t *s_stop_row;   /* the one row a press acts on, so a rebuild can put the ring back on it */

/* The head's word for the state the page is in: the words the count line and the refusal already used, shortened to the
 * slot the other pages fill. */
static const char *state_word_ble(void)
{
    if (s_busy) return s_stopping ? "STOPPING" : "SCANNING";
    if (s_scan_refusal) return "REFUSED";
    if (s_ran_once) return "IDLE";
    return "NOT SCANNED";
}

static void page_fill(void)
{
    if (!s_parent) return;
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);

    hb_ble_dev_t d[24];
    const bool busy = s_busy;
    const char *refusal = s_scan_refusal;
    /* A readable table is not proof of a completed scan. In particular the host fixture can supply rows even when the
     * boot gate refused the action. */
    const bool show_results = !busy && !refusal && s_ran_once;
    const size_t n = show_results ? hb_hal_ble_results(d, 24) : 0;

    /* The page's sentence: the refusal if the scan was refused, otherwise the words the page has always put under the
     * count. The count itself is a row, because it is a number and a number gets a row. */
    char words[24];
    elapsed_words(words, sizeof words);
    const char *line = refusal ? refusal : words;
    const uint32_t line_col = refusal ? HB_C_WARN : HB_C_TXT2;
    int16_t band_h = 0;
    {
        lv_point_t sz;
        lv_txt_get_size(&sz, line, hb_font_for_cell(5), 0, 0, (lv_coord_t)(W - 14), LV_TEXT_FLAG_NONE);
        band_h = (int16_t)(sz.y + 5);
        const int16_t one = (int16_t)hb_sheet_say_h();
        if (band_h < one) band_h = one;
    }
    hb_sheet_page_reserve(band_h);

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > RADIO > BLE", "ADVERTISERS NEARBY", state_word_ble());
    s_page = pg.page;
    lv_obj_t *body = pg.body;

    {
        lv_obj_t *b = hb_label(pg.page, line, line_col, hb_font_for_cell(5));
        lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(b, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(b, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(b, 2, 0);
        lv_obj_set_style_pad_top(b, 1, 0);
        hb_sheet_say_note(line);
    }

    /* The count. Drawn only once a scan has completed: a zero before the first scan is a measurement nobody took. */
    if (show_results) {
        char found[8];
        snprintf(found, sizeof found, "%u", (unsigned)n);
        hb_sheet_row_static(body, "FOUND", NULL, found, n ? HB_C_OK : HB_C_TXT2, false);
    }
    /* One row per advertiser. The row carries the two facts the scan returned - who and how loud - and the address
     * prefix under the name. The four-bar meter the hand-drawn row carried is gone: a sheet row has no meter, and the
     * dBm beside it is the same fact in a number a person can compare.
     *
     * OPEN, for the next pass: the Wi-Fi networks page (app_wifi.c, page_fill) still draws that meter beside the same
     * dBm, because that page kept its own drawing for the shaped names. Two lists that both show signal strength will
     * disagree the first time both have entries - one with bars, one without. The answer is a meter as a widget above
     * the rows on both pages, or neither; it is not to be settled by giving this page a meter back inside its rows. */
    for (size_t i = 0; i < n && i < 24; i++) {
        char det[32], val[12];
        snprintf(det, sizeof det, "ADVERTISING - %02X:%02X", d[i].addr[0], d[i].addr[1]);
        snprintf(val, sizeof val, "%d dBm", (int)d[i].rssi);
        const uint32_t col = d[i].rssi > -60 ? HB_C_OK : d[i].rssi > -75 ? HB_C_WARN : HB_C_DANGER;
        hb_sheet_row_static(body, d[i].adv.name[0] ? d[i].adv.name : "unknown device", det, val, col, false);
    }
    /* A scan that found nothing says so where the rows would be, in the same words the app used before this page
     * existed, rather than leaving an empty box that reads as a list still loading. */
    if (show_results && !n) hb_sheet_row_static(body, "No devices seen yet.", NULL, "", HB_C_TXT2, false);

    /* The one press on the page. It stays on the glass whatever the scan found, because it is how a person stops one. */
    s_stop_row = hb_sheet_row(body, "STOP THE SCAN", NULL, "STOP", s_busy ? HB_C_BLUE : HB_C_TXT2, true);
    if (s_stop_row) {
        lv_obj_add_flag(s_stop_row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_stop_row, stop_cb, LV_EVENT_CLICKED, NULL);
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static void refresh(void)
{
    if (!s_parent) return;
    /* The ring is rebuilt with the page, so the row it was on is put back after the rebuild: the page is redrawn once a
     * second while a scan runs, and a rebuild that dropped the dial would send it back to the top of the page every
     * second. */
    lv_group_t *grp = hb_ui_group();
    const bool was_stop = grp && s_stop_row && lv_group_get_focused(grp) == s_stop_row;
    page_fill();
    if (was_stop && grp && s_stop_row) {
        /* Putting the ring back where the person left it is not a request to move the page. LVGL answers a focus change
         * by animating the body to bring the focused row into view, and this page rebuilds itself once a second while a
         * scan runs: the page was drawn at its end, 24 px down, with its first row above the body's own top edge, on the
         * 135 px panel (cardputer 30-ble, 31-ble-stopped). The ring is restored, and the offset the page was at is
         * restored with it, animation cancelled so the two cannot disagree. */
        lv_obj_t *body = lv_obj_get_parent(s_stop_row);
        const int32_t keep = body ? lv_obj_get_scroll_y(body) : 0;
        lv_group_focus_obj(s_stop_row);
        if (body) {
            lv_anim_del(body, NULL);
            lv_obj_scroll_to_y(body, keep, LV_ANIM_OFF);
            lv_obj_update_layout(body);
        }
    }
}

static void poll_cb(lv_timer_t *t)
{
    (void)t;
    /* The elapsed words move once a second while a scan runs, so the timer redraws the page then as well as when the
     * worker hands back results. */
    static uint32_t last_s = 0xFFFFFFFFu;
    const uint32_t s = s_busy ? (lv_tick_elaps(s_started_ms) / 1000u) : 0xFFFFFFFEu;
    if (s_dirty || s != last_s) {
        s_dirty = false;
        last_s = s;
        refresh();
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    s_page = NULL;
    s_stop_row = NULL;
    s_poll = lv_timer_create(poll_cb, 400, NULL);
    /* The page opens on a scan: a list page that waits for a press shows an empty panel on a radio that can answer
     * now, and the sheet's frame is a scan that is running. */
    scan_cb(NULL);
    page_fill();
    return s_page;
}

static void stop(void)
{
    hb_task_cancel(&s_task);
    if (s_poll) { lv_timer_del(s_poll); s_poll = NULL; }
    s_parent = NULL;
    s_page = NULL;
    s_stop_row = NULL;
    hb_ui_app_chrome_hide(false);
}

/* Q886: no permission, because this page reads no IP network. It scans and lists, with no connect and no pairing
 * path, and the scan is passive - it never answers an advertiser. The bit it used to hold stays in the table,
 * unconsumed, until A5's socket layer declares it. */
static const hb_app_t APP = {
    .id = "ble", .name = "BLE", .summary = "Nearby BLE advertisers and their signal strength",
    .cat = HB_CAT_RADIO, .perms = 0, .icon = "ble",
    .stop = stop, .view = view,
};

hb_result_t hb_app_ble_register(void) { return hb_app_register(&APP); }
