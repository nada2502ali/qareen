#include "hb_apps.h"
#include "hb_effect_id.h"
#include "hb_hal.h"
#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_toolkit.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

/* NFC, drawn the way the sheet draws it (docs/DESIGN/sheet, screen 10 NFC READER).
 *
 * The page reports whether the reader answered, and says what the app cannot do in the same breath. That is the whole
 * page, and it is the honest shape of a feature that is half built: the part answers a probe, the poll path is written
 * (hb_pn532.c sends InListPassiveTarget and parses the answer) and nothing in this tree has ever run it against a
 * reader, so no card has been read here. Emulation is not implemented. A tag drawn on this page would be a card nobody
 * saw.
 *
 * The one press is the poll, because it is the one thing the driver can honestly do, and every answer it can give has
 * a sentence: a card read, an empty field, a reader that did not answer, a board with no part. The empty field is a
 * sentence and not an empty list, because "nothing here" and "nothing found" are different facts. */

#define NFC_STATE_PROBE 0
#define NFC_STATE_CARD  1
#define NFC_STATE_EMPTY 2
#define NFC_STATE_MUTE  3
#define NFC_STATE_NONE  4
#define NFC_STATE_NOPATH 5

static lv_obj_t *s_page;
static int s_state = NFC_STATE_PROBE;
static char s_uid[40];

static void back_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_back();
}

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

/* The poll, and the sentence each answer earns. The bus is claimed for the duration and a refusal is shown rather
 * than swallowed: "not found" with no explanation is how a bus collision looks to a person. */
static void poll_cb(lv_event_t *e)
{
    (void)e;
    s_uid[0] = '\0';
    hb_lease_t lease;
    if (hb_hal_radio_acquire("nfc-lab", HB_RADIO_NFC, HB_EFFECT_RADIO_RX, 0, &lease) != HB_OK) {
        s_state = NFC_STATE_MUTE;
        snprintf(s_uid, sizeof s_uid, "%s", hb_hal_radio_owner());
        return;
    }
    char uid[40] = "";
    const hb_result_t r = hb_hal_nfc_poll(uid, sizeof uid);
    hb_hal_radio_release(&lease);
    if (r == HB_OK) {
        s_state = NFC_STATE_CARD;
        snprintf(s_uid, sizeof s_uid, "%s", uid);
    } else if (r == HB_ERR_NO_HW) {
        s_state = NFC_STATE_NONE;
    } else if (r == HB_ERR_NO_TAG) {
        s_state = NFC_STATE_EMPTY;
    } else if (r == HB_ERR_READER) {
        s_state = NFC_STATE_MUTE;
    } else {
        s_state = NFC_STATE_NOPATH;
    }
}

static void state_words(const char **word, const char **l1, const char **l2, uint32_t *col)
{
    *col = HB_C_TXT2;
    switch (s_state) {
    case NFC_STATE_CARD:
        *word = "CARD READ";
        *l1 = "THE READER ANSWERED THIS BOARD, JUST NOW.";
        *l2 = s_uid[0] ? s_uid : "THE UID CAME BACK EMPTY.";
        *col = HB_C_BLUE;
        break;
    case NFC_STATE_EMPTY:
        *word = "NO CARD IN THE FIELD";
        *l1 = "THE POLL WENT OUT AND NOTHING ANSWERED IT.";
        *l2 = "HOLD A CARD TO THE READER AND POLL AGAIN.";
        break;
    case NFC_STATE_MUTE:
        *word = "THE READER DID NOT ANSWER";
        *l1 = "THE POLL WENT OUT AND NO FRAME CAME BACK.";
        *l2 = "CHECK THE PART ON THE BUS, THEN POLL AGAIN.";
        *col = HB_C_WARN;
        break;
    case NFC_STATE_NONE:
        *word = "NO READER ON THIS BOARD";
        *l1 = "THIS BOARD HAS NO PN532 ON ITS BUS.";
        *l2 = "NOTHING IS READ FROM IT HERE.";
        *col = HB_C_WARN;
        break;
    case NFC_STATE_NOPATH:
        *word = "NO POLL PATH IN THIS BUILD";
        *l1 = "THE POLL CALL RETURNED NOTHING TO RUN.";
        *l2 = "NO CARD IS READ ON THIS BUILD.";
        *col = HB_C_WARN;
        break;
    default:
        *word = "READER ANSWERED";
        *l1 = "THE PN532 ANSWERED THE PROBE.";
        *l2 = "NO CARD HAS BEEN READ IN THIS BUILD.";
        *col = HB_C_TXT;
        break;
    }
}

static void page_fill(void)
{
    if (!s_page) return;
    lv_obj_clean(s_page);
    lv_obj_update_layout(s_page);
    const int16_t W = (int16_t)lv_obj_get_width(s_page), H = (int16_t)lv_obj_get_height(s_page);
    const lv_font_t *nf = hb_font_for_cell(8), *df = hb_font_for_cell(7);
    const int16_t M = 5, head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const bool tall = H >= 200;
    const lv_font_t *wf = tall ? hb_font_for_cell(16) : nf;
    hb_sheet_head(s_page, W, 1, "QAREEN > RADIO > NFC", "NFC READER", NULL, df);

    const bool present = hb_hal_nfc_present();
    if (s_state == NFC_STATE_PROBE && !present) s_state = NFC_STATE_NONE;
    const char *word = "", *l1 = "", *l2 = "";
    uint32_t col = HB_C_TXT2;
    state_words(&word, &l1, &l2, &col);

    /* The rows that take a press sit flush above the footer, and the state above them: the sheet's own order, and the
     * page is laid out from the footer up so the row is never pushed under the fold. */
    const int16_t row_h = (int16_t)(nf->line_height + (tall ? 8 : 6));
    const int16_t poll_y = (int16_t)(foot_y - 3 - row_h);
    const int16_t back_y = (int16_t)(tall ? poll_y - 2 - row_h : -1);
    const int16_t rows_top = (int16_t)((tall ? back_y : poll_y) - 3);

    /* The state's smallest honest height: the word and the two sentences, no glyph. The glyph, then the rows, are
     * given only what is left after it, and a panel that cannot hold both keeps the word and the sentences and drops
     * the rest. The font's line box is taller than its ink, so this is measured from the font, never guessed: on the
     * 240 px panel the word box is 28 px and the three rows plus the two presses leave exactly 60 for the state, which
     * is the word and its two sentences with 10 px to spare and no room for the glyph. */
    const int16_t need_min = (int16_t)(wf->line_height + 2 * df->line_height + 4);
    const int16_t ref_h = (int16_t)(nf->line_height + df->line_height + 4);
    const int16_t ref_all = (int16_t)(3 * ref_h + 4);
    const bool rows = tall && ((rows_top - 6) - (head_h + 3)) >= (int16_t)(need_min + 4 + ref_all);
    const int16_t rows_h = rows ? ref_all : 0;
    const int16_t ry = (int16_t)(rows_top - rows_h);
    static const char *const l1s[3] = { "TAG POLL", "EMULATION", "READER" };
    char v2[3][40];
    snprintf(v2[0], sizeof v2[0], "%s", "WRITTEN - NEVER RUN ON A READER");
    snprintf(v2[1], sizeof v2[1], "%s", "NOT IMPLEMENTED");
    snprintf(v2[2], sizeof v2[2], "%s", present ? "PN532 - PRESENT" : "NO PART ON THIS BOARD");
    for (int i = 0; rows && i < 3; i++) {
        lv_obj_t *r = page_row(s_page, (lv_coord_t)(W - 2 * M), ref_h);
        lv_obj_set_pos(r, M, (lv_coord_t)(ry + i * (ref_h + 2)));
        lv_obj_t *a = hb_label(r, l1s[i], HB_C_TXT, nf);
        lv_obj_set_pos(a, 5, 2);
        lv_obj_t *b = hb_label(r, v2[i], HB_C_TXT2, df);
        lv_obj_set_pos(b, 5, (lv_coord_t)(2 + nf->line_height));
    }

    /* The state: the glyph, the word, and the two sentences that say what the word means. It sits above the rows and
     * takes what height is left, so the page reads from the answer down to what it can do. */
    const int16_t st_top = (int16_t)(head_h + 3);
    const int16_t st_h = (int16_t)((tall ? ry : poll_y) - 6 - st_top);
    const int16_t glyph = (tall && st_h >= (int16_t)(need_min + 4 + 17 + 2)) ? 17 : 0;
    const int16_t need = (int16_t)(need_min + (glyph ? glyph + 2 : 0));
    int16_t wy = (int16_t)(st_top + (st_h > need ? (st_h - need) / 2 : 0));
    if (glyph) {
        lv_obj_t *g = hb_icon(s_page, HB_ICON_NFC, glyph, HB_C_TXT2);
        lv_obj_set_pos(g, M, wy);
        /* The icon's box is taller than the glyph it draws - the widget's own inset is part of the box - so the word
         * starts under the box the widget reports rather than under the size asked for. With the nominal size the
         * word's box reached back into the icon's and the record had the two drawn in the same pixels. */
        lv_obj_update_layout(g);
        lv_area_t ga = { 0, 0, 0, 0 };
        lv_obj_get_coords(g, &ga);
        wy = (int16_t)(wy + (int16_t)(ga.y2 - ga.y1 + 1) + 2);
    }
    lv_obj_t *wl = hb_label(s_page, word, col, wf);
    lv_obj_set_pos(wl, M, wy);
    lv_obj_t *a1 = hb_label(s_page, l1, HB_C_TXT2, df);
    lv_obj_set_pos(a1, M, (lv_coord_t)(wy + wf->line_height + 2));
    lv_obj_t *a2 = hb_label(s_page, l2, HB_C_TXT2, df);
    lv_obj_set_pos(a2, M, (lv_coord_t)(wy + wf->line_height + 2 + df->line_height + 1));

    /* The one press: the poll. The sheet's footer reads PRESS NONE because the sheet was drawn when the poll errored
     * unconditionally; the poll path exists now, so the press is the poll and every answer it can give has a sentence
     * on this page. */
    lv_obj_t *poll = page_row(s_page, (lv_coord_t)(W - 2 * M), row_h);
    lv_obj_set_pos(poll, M, poll_y);
    lv_obj_add_flag(poll, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *pl = hb_label(poll, "POLL THE FIELD", HB_C_TXT, nf);
    lv_obj_set_pos(pl, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
    lv_obj_t *pv = hb_label(poll, "POLL", HB_C_BLUE, nf);
    lv_obj_set_pos(pv, (lv_coord_t)(W - 2 * M - 5 - hb_text_w("POLL", nf)),
                   (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
    lv_obj_add_event_cb(poll, poll_cb, LV_EVENT_CLICKED, NULL);
    lv_group_t *g = hb_ui_group();
    if (g) lv_group_add_obj(g, poll);

    if (tall) {
        lv_obj_t *back = page_row(s_page, (lv_coord_t)(W - 2 * M), row_h);
        lv_obj_set_pos(back, M, back_y);
        lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *blb = hb_label(back, "BACK", HB_C_TXT, nf);
        lv_obj_set_pos(blb, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);
        hb_ui_mark_back(back, "row");
        if (g) lv_group_add_obj(g, back);
    }

    /* The ring starts on the press, not on the way out: the page has one thing a press does, and a person who presses
     * without turning first should poll, not leave. The back row is still in the group and one turn away. */
    if (g) lv_group_focus_obj(poll);

    /* The sheet's footer is EXIT / PRESS NONE / TURN. The press is named because it does something; the turn is dead
     * on a page with nothing but two rows and one press on it, so it says so. */
    const char *acts[3] = { "END = BACK", "PRESS POLL", hb_sheet_turn_word() };
    const uint32_t cols[3] = { HB_C_TXT2, HB_C_BLUE, HB_C_TXT2 };
    hb_sheet_footer(s_page, W, foot_y, acts, cols, 3, df);
}

/* The shell deletes a hosted page at a transition before this app's stop() runs, so the pointer goes with it. */
static void page_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != s_page) return;
    s_page = NULL;
}

static lv_obj_t *view(lv_obj_t *parent)
{
    (void)parent;
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place((lv_display_get_vertical_resolution(NULL) - HB_STRIP_H) >= 200 ? "row" : "");
    /* The column's child, not the screen's: same rectangle, one container instead of two (D149). */
    s_page = hb_ui_page_begin();
    if (!s_page) return NULL;
    lv_obj_add_event_cb(s_page, page_deleted, LV_EVENT_DELETE, NULL);
    lv_obj_clear_flag(s_page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_page, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(s_page, LV_OPA_COVER, 0);
    page_fill();
    return s_page;
}

static void stop(void)
{
    if (s_page) { lv_obj_delete(s_page); s_page = NULL; }
    hb_ui_declare_back_place("");
}

static const hb_app_t APP = {
    .id = "nfc", .name = "NFC", .summary = "PN532 reader: UID only",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_NFC, .icon = "nfc", .view = view, .stop = stop,
};

void hb_app_nfc_register(void) { hb_app_register(&APP); }
