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
/* Q725: see app_wifi.c - a scan that finished is not a crash. */
static volatile bool s_completed;
static lv_obj_t *s_list;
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
    if (s_held) { hb_hal_radio_release(&s_lease); s_held = false; }
    s_last_ms = lv_tick_elaps(s_started_ms);
    s_ran_once = scanned == HB_OK;
    if (!s_ran_once) s_scan_refusal = "Scan failed";
    s_dirty = true;
    s_busy = false;
    s_completed = true;
}

static uint8_t bars_for(int8_t rssi) { return rssi >= -60 ? 4 : rssi >= -70 ? 3 : rssi >= -80 ? 2 : 1; }

/* One row of the page, whether it is a device, the STOP row or the pinned BACK: same paint, same border, same
 * focus colour, so the three cannot drift apart. */
static lv_obj_t *page_row(lv_obj_t *parent, lv_coord_t w, int16_t h)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, w, h);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_BG2), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(r, 4, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    return r;
}

static void page_row_focus_cb(lv_event_t *e) { lv_obj_scroll_to_view(lv_event_get_target(e), LV_ANIM_OFF); }

static void page_back_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_back();
}

static void stop_cb(lv_event_t *e)
{
    (void)e;
    /* Cancel only, here as in Wi-Fi: the worker holds the lease and is the one that gives it back. A stop from the
     * page cancels the scan; the list stays on the glass, which is what the row promises. */
    hb_task_cancel(&s_task);
    s_busy = false;
    s_dirty = true;
}

static void scan_cb(lv_event_t *e)
{
    (void)e;
    if (s_busy) return;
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

static void page_fill(void)
{
    if (!s_page) return;
    lv_obj_clean(s_page);
    lv_obj_update_layout(s_page);
    const int16_t W = (int16_t)lv_obj_get_width(s_page), H = (int16_t)lv_obj_get_height(s_page);
    const lv_font_t *nf = hb_font_for_cell(8), *df = hb_font_for_cell(7);
    const int16_t M = 5, head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    hb_sheet_head(s_page, W, 1, "QAREEN > RADIO > BLE", "ADVERTISERS NEARBY", NULL, df);

    hb_ble_dev_t d[24];
    const bool busy = s_busy;
    const char *refusal = s_scan_refusal;
    /* A readable table is not proof of a completed scan. In particular the
     * host fixture can supply rows even when the boot gate refused the action. */
    const bool show_results = !busy && !refusal && s_ran_once;
    const size_t n = show_results ? hb_hal_ble_results(d, 24) : 0;

    /* The figure the sheet puts at the top: the count, because the count is what a person wants from a scan, with
     * the time written under it as words so the only colon clock on the panel is the one in the status row. */
    char found[8], words[24];
    snprintf(found, sizeof found, "%u", (unsigned)n);
    elapsed_words(words, sizeof words);
    /* The count is drawn large where the panel can afford it. On a 135 px panel the large face takes the height a
     * device row needs and leaves the page with no row at all, so there the count is drawn in the row's own face on
     * the line beside its words: nothing on the page is smaller than the words around it, and the page keeps a row to
     * show. Recorded as a named exception in docs/DESIGN/sheet/README.md with that reason. */
    const lv_font_t *bf = (H >= 200) ? hb_font_for_cell(16) : nf;
    if (show_results) {
        lv_obj_t *fl = hb_label(s_page, found, HB_C_TXT, bf);
        lv_obj_set_pos(fl, M, (lv_coord_t)(head_h + 2));
    }
    lv_obj_t *wl = hb_label(s_page, refusal ? refusal : words, refusal ? HB_C_WARN : HB_C_TXT2, df);
    const int16_t words_x = show_results ? (int16_t)(M + hb_text_w(found, bf) + 6) : M;
    lv_obj_set_pos(wl, words_x, (lv_coord_t)(head_h + 2 + bf->line_height - df->line_height));
    const int16_t top = (int16_t)(head_h + 2 + bf->line_height + 4);
    const int16_t foot_y = (int16_t)(H - foot_h);
    const int16_t area_h = (int16_t)(foot_y - 3 - top);
    const int16_t two_h = (int16_t)(nf->line_height + 1 + df->line_height + 2 * 3 + 2);
    const int16_t one_h = (int16_t)(nf->line_height + 3);
    const bool two = area_h >= 3 * (two_h + 2);
    int16_t row_h = two ? two_h : one_h;
    const int16_t gap = 2;
    /* Rows the panel holds. STOP and BACK are pinned below the list only when the panel holds both of them and at
     * least one device; on a panel too short for that they end the list instead, so a back control exists on every
     * panel rather than on the tall ones only. Same rule as the Wi-Fi networks page's BACK row, same reason: a
     * control that is not on the glass is not a control. */
    const int16_t min_h = row_h;
    /* Laid out from the footer up, because that is where the page has to end: the two rows that take a press sit
     * flush above the footer, and the list gets whatever is left between the figure and them. Laid out from the top
     * down, the device rows took the panel on the Cardputer and STOP and BACK were drawn below the footer, which is
     * a row nobody can see. When there is not room for a pinned row and a device row, the two press rows end the
     * list instead, so a back control exists on every panel. */
    const int16_t pin_h = min_h;
    const int16_t stop_y = (int16_t)(foot_y - 3 - 2 * pin_h - gap);
    const int16_t list_h = (int16_t)(stop_y - gap - top);
    const bool pin = list_h >= min_h;
    const int16_t area_for_rows = pin ? list_h : (int16_t)(foot_y - 3 - top);
    const int16_t whole = (int16_t)((area_for_rows + gap) / (min_h + gap));
    const int16_t fit_h = whole > 0 ? (int16_t)((area_for_rows - gap * (whole - 1)) / whole) : min_h;
    row_h = fit_h > min_h ? fit_h : min_h;
    const int16_t dev_rows = pin ? whole : (int16_t)(whole >= 2 ? whole - 2 : 0);

    lv_obj_t *list = lv_obj_create(s_page);
    lv_obj_remove_style_all(list);
    lv_obj_set_pos(list, M, top);
    lv_obj_set_size(list, (lv_coord_t)(W - M), (lv_coord_t)((pin ? dev_rows : dev_rows + 2) * (row_h + gap) - gap));
    lv_obj_set_style_pad_right(list, 5, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, gap, 0);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    /* The sheet draws no overflow state, so the tree's rule for a scrollable container governs: 4 px of the dim
     * colour at 70%, AUTO so it appears only when the list really holds more than the panel shows. Named as an
     * exception in docs/DESIGN/sheet/README.md with that reason. */
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(list, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(list, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(list, 0, LV_PART_SCROLLBAR);
    lv_obj_add_flag(list, LV_OBJ_FLAG_USER_4);

    lv_group_t *grp = hb_ui_group();
    for (size_t i = 0; i < n && i < (size_t)dev_rows; i++) {
        lv_obj_t *r = page_row(list, lv_pct(100), row_h);
        char det[32], val[12];
        snprintf(det, sizeof det, "ADVERTISING - %02X:%02X", d[i].addr[0], d[i].addr[1]);
        snprintf(val, sizeof val, "%d dBm", (int)d[i].rssi);
        const int16_t iw = (int16_t)(W - 2 * M - 2 - 2 * 5);
        const int16_t vw = (int16_t)(hb_text_w(val, df) + 1);
        const int16_t barsw = 14;
        const int16_t right = (int16_t)(vw + 4 + barsw);
        const char *nm_txt = d[i].name[0] ? d[i].name : "unknown device";
        lv_obj_t *nm = hb_label(r, nm_txt, HB_C_TXT, nf);
        lv_obj_t *dt = hb_label(r, det, HB_C_TXT2, df);
        if (two) {
            const int16_t y0 = (int16_t)((row_h - 2 - (nf->line_height + 1 + df->line_height)) / 2);
            lv_obj_set_pos(nm, 5, y0);
            lv_obj_set_size(nm, (lv_coord_t)(iw - right - 3), nf->line_height);
            lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
            lv_obj_set_pos(dt, 5, (lv_coord_t)(y0 + nf->line_height + 1));
            lv_obj_set_size(dt, (lv_coord_t)(iw - right - 3), df->line_height);
            lv_label_set_long_mode(dt, LV_LABEL_LONG_DOT);
        } else {
            const int16_t dw = (int16_t)(hb_text_w(det, df) + 1);
            const int16_t nw_max = (int16_t)(iw - right - dw - 12);
            const int16_t nw = (int16_t)(hb_text_w(nm_txt, nf) + 1);
            const int16_t use = nw < nw_max ? nw : nw_max;
            lv_obj_set_pos(nm, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
            lv_obj_set_size(nm, use, nf->line_height);
            lv_label_set_long_mode(nm, LV_LABEL_LONG_DOT);
            lv_obj_set_pos(dt, (lv_coord_t)(5 + use + 6), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
            lv_obj_set_size(dt, dw, df->line_height);
        }
        lv_obj_t *vl = hb_label(r, val, HB_C_TXT2, df);
        lv_obj_set_pos(vl, (lv_coord_t)(iw + 5 - vw), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
        const uint8_t nb = bars_for(d[i].rssi);
        for (uint8_t k = 0; k < 4; k++) {
            lv_obj_t *b = lv_obj_create(r);
            lv_obj_remove_style_all(b);
            const int16_t bh = (int16_t)(3 + 2 * k);
            lv_obj_set_size(b, 2, bh);
            lv_obj_clear_flag(b, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_pos(b, (lv_coord_t)(iw + 5 - right + k * 3), (lv_coord_t)((row_h - 2 + 9) / 2 - bh));
            lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(b, hb_hex(k < nb ? HB_C_OK : HB_C_LINE), 0);
        }
        lv_obj_add_event_cb(r, page_row_focus_cb, LV_EVENT_FOCUSED, NULL);
    }
    /* A scan that found nothing says so where the rows would be, in the same words the app used before this page
     * existed, rather than leaving an empty box that reads as a list still loading. */
    if (show_results && !n && dev_rows > 0) {
        lv_obj_t *r = page_row(list, lv_pct(100), row_h);
        lv_obj_t *l = hb_label(r, "No devices seen yet.", HB_C_TXT2, df);
        lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - df->line_height) / 2));
    }

    /* STOP and BACK, the two rows that take a press. Pinned below the list when the panel holds them both and a
     * device; otherwise they end the list, where the ring reaches them by turning. */
    if (!pin) {
        lv_obj_t *st = page_row(list, lv_pct(100), row_h);
        lv_obj_add_flag(st, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *l = hb_label(st, "STOP THE SCAN", HB_C_TXT, nf);
        lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_t *v = hb_label(st, "STOP", s_busy ? HB_C_BLUE : HB_C_TXT2, df);
        lv_obj_set_pos(v, (lv_coord_t)(W - 2 * M - 2 - 5 - hb_text_w("STOP", df)), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
        lv_obj_add_event_cb(st, stop_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(st, page_row_focus_cb, LV_EVENT_FOCUSED, NULL);
        if (grp) lv_group_add_obj(grp, st);
        lv_obj_t *bk = page_row(list, lv_pct(100), row_h);
        lv_obj_add_flag(bk, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *bl = hb_label(bk, "BACK", HB_C_TXT, nf);
        lv_obj_set_pos(bl, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_add_event_cb(bk, page_back_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(bk, page_row_focus_cb, LV_EVENT_FOCUSED, NULL);
        hb_ui_mark_back(bk, "row");
        if (grp) lv_group_add_obj(grp, bk);
    }
    const int16_t pin_y = stop_y;
    if (pin) {
        lv_obj_t *st = page_row(s_page, (lv_coord_t)(W - 2 * M), pin_h);
        lv_obj_set_pos(st, M, pin_y);
        lv_obj_add_flag(st, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *l = hb_label(st, "STOP THE SCAN", HB_C_TXT, nf);
        lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_t *v = hb_label(st, "STOP", s_busy ? HB_C_BLUE : HB_C_TXT2, df);
        lv_obj_set_pos(v, (lv_coord_t)(W - 2 * M - 2 - 5 - hb_text_w("STOP", df)), (lv_coord_t)((row_h - 2 - df->line_height) / 2));
        lv_obj_add_event_cb(st, stop_cb, LV_EVENT_CLICKED, NULL);
        if (grp) lv_group_add_obj(grp, st);
    }
    if (pin) {
        lv_obj_t *back = page_row(s_page, (lv_coord_t)(W - 2 * M), pin_h);
        lv_obj_set_pos(back, M, (lv_coord_t)(pin_y + pin_h + gap));
        lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *l = hb_label(back, "BACK", HB_C_TXT, nf);
        lv_obj_set_pos(l, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_add_event_cb(back, page_back_cb, LV_EVENT_CLICKED, NULL);
        hb_ui_mark_back(back, "row");
        if (grp) lv_group_add_obj(grp, back);
    }
    /* Device rows are not in the group: the page has no press for them, so the dial does not stop on a row whose
     * press would do nothing. The footer's middle cell says what the press does, which is why it reads SELECT and
     * not the sheet's STOP while the ring is on the BACK row. */
    const char *acts[3] = { hb_sheet_back_word(), "PRESS SELECT", hb_sheet_turn_word() };
    const uint32_t cols[3] = { HB_C_TXT2, HB_C_BLUE, HB_C_TXT2 };
    hb_sheet_footer(s_page, W, foot_y, acts, cols, 3, df);
}

static void refresh(void)
{
    if (!s_page) return;
    /* The ring is rebuilt with the page, so the row it was on is found again by index: the list is the same list in
     * the same order, and a rebuild that lost the ring would drop the dial to the strip on every poll. */
    lv_group_t *grp = hb_ui_group();
    lv_obj_t *focused = grp ? lv_group_get_focused(grp) : NULL;
    const int32_t idx = focused ? lv_obj_get_index(focused) : -1;
    page_fill();
    if (grp && idx >= 0 && lv_obj_get_child_count(s_page) > 0) {
        lv_obj_t *want = lv_obj_get_child(s_page, (int32_t)idx);
        if (want) lv_group_focus_obj(want);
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

/* The shell deletes a hosted page at a transition (the lock overlay, another app, Home) before this app's stop()
 * runs, so the pointer the page's own stop() would free has to go with it. */
static void page_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != s_page) return;
    s_page = NULL;
}

static lv_obj_t *view(lv_obj_t *parent)
{
    (void)parent;
    /* The sheet's page covers the app's own chrome: its head is the only header, as on the Wi-Fi networks page. */
    hb_ui_app_chrome_hide(true);
    /* This page draws the sheet's own BACK row, so it declares where its one back control is: the rule that a board
     * keeps one back place is about the shell's chevron, and a page that replaces the shell's back says so. */
    hb_ui_declare_back_place("row");
    /* The page is the column's child, not the screen's: it covers the same rectangle (the column starts under the
     * strip), and as a child of the column it is inside the shell's page host instead of beside it - one container,
     * not two boxes drawn in the same pixels (D149). */
    s_page = hb_ui_page_begin();
    if (!s_page) return NULL;
    lv_obj_add_event_cb(s_page, page_deleted, LV_EVENT_DELETE, NULL);
    lv_obj_clear_flag(s_page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_page, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(s_page, LV_OPA_COVER, 0);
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
    if (s_page) { lv_obj_delete(s_page); s_page = NULL; }
    hb_ui_app_chrome_hide(false);
}

static const hb_app_t APP = {
    .id = "ble", .name = "BLE", .summary = "Nearby BLE advertisers and their signal strength",
    .cat = HB_CAT_LAB, .perms = HB_PERM_NET_READ, .icon = "ble",
    .stop = stop, .view = view,
};

void hb_app_ble_register(void) { hb_app_register(&APP); }
