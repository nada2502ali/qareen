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
static lv_obj_t *s_rr_lab, *s_rr_val;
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
        *l2 = "NOTHING IS READ FROM IT IN THIS BUILD.";
        *col = HB_C_TXT;
        break;
    }
}

/* A press arrives as LV_KEY_ENTER on a keypad board and as a click on one with a pointer; the reader's row answers
 * both, so the one control the page draws is reachable the same way on every board. */
/* The reader's row is the page's one action, so it opens with the ring on it, and the accent plate it gets then needs
 * its words dark. The colours follow the plate, not the row type. */
static void rr_focus_cb(lv_event_t *e)
{
    const lv_event_code_t c = lv_event_get_code(e);
    if (c != LV_EVENT_FOCUSED && c != LV_EVENT_DEFOCUSED) return;
    const bool on = (c == LV_EVENT_FOCUSED);
    if (s_rr_lab) lv_obj_set_style_text_color(s_rr_lab, hb_hex(on ? HB_C_BG : HB_C_TXT), 0);
    if (s_rr_val) lv_obj_set_style_text_color(s_rr_val, hb_hex(on ? HB_C_BG : HB_C_TXT2), 0);
}

static void poll_key_cb(lv_event_t *e)
{
    if (lv_event_get_key(e) == LV_KEY_ENTER) poll_cb(e);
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
    /* The rows sit flush above the footer and the state above them: the sheet's own order, laid out from the footer up
     * so a row is never pushed under the fold. There is no press row and no back row: the press is the reader's row,
     * and the way back is the gesture the footer names. */
    const int16_t rows_top = (int16_t)(foot_y - 3);

    /* The state's smallest honest height: the word and the two sentences, no glyph. The glyph, then the rows, are
     * given only what is left after it, and a panel that cannot hold both keeps the word and the sentences and drops
     * the rest. The font's line box is taller than its ink, so this is measured from the font, never guessed: on the
     * 240 px panel the word box is 28 px and the three rows plus the two presses leave exactly 60 for the state, which
     * is the word and its two sentences with 10 px to spare and no room for the glyph. */
    const int16_t need_min = (int16_t)(wf->line_height + 2 * df->line_height + 4);
    /* The sheet's three rows, word for word: two refusals in the refusal shape (a fixed REFUSED tag on the left, the
     * line and its detail stacked beside it) and the reader's own fact. The poll is not a row here any more: the sheet
     * gives it one control, and a page that offers the same action twice is two things to aim at for one answer. */
    static const char *const ref_l1[2] = {
        "THE POLL IS WRITTEN, NOT RUN ON A READER",
        "EMULATION IS NOT IMPLEMENTED",
    };
    static const char *const ref_l2[2] = {
        "IT SENDS AND READS - NO CARD HAS ANSWERED",
        "NOTHING IS WRITTEN FOR IT YET",
    };
    /* Every row is measured as it is built, not predicted: the tag line, then each sentence in as many lines as the
     * label actually takes at the row's inner width. A sentence that does not fit is wrapped, never clipped - a sentence
     * cut at the edge is a sentence the page did not say - and the row's height comes from the labels LVGL laid out, so
     * two wrapped sentences cannot land on top of each other. The rows are built at y=0 and moved down as a block once
     * their total is known. */
    const int16_t avail = (int16_t)(W - 2 * M - 8);
    lv_obj_t *rowobj[3];
    int16_t roff[3];
    int16_t total = 0;
    for (int i = 0; i < 2; i++) {
        /* Q711: the drawing's refusal is a two-column list - the word in a fixed column on the left, the line and
         * its detail beside it - not a bordered card per refusal. A card reads as an object to choose; the refusal is
         * a fact about the reader, and the word is what marks it. */
        lv_obj_t *r = lv_obj_create(s_page);
        lv_obj_remove_style_all(r);
        lv_obj_set_size(r, (lv_coord_t)(W - 2 * M), 40);
        lv_obj_set_pos(r, M, 0);
        lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
        const int16_t tagw = 40;
        lv_obj_t *tag = hb_label(r, "REFUSED", HB_C_TXT2, df);
        lv_obj_set_pos(tag, 0, 2);
        lv_obj_t *a = hb_label(r, ref_l1[i], HB_C_TXT, df);
        lv_obj_set_pos(a, tagw, 2);
        lv_obj_set_width(a, (lv_coord_t)(avail - tagw));
        lv_label_set_long_mode(a, LV_LABEL_LONG_WRAP);
        lv_obj_update_layout(a);
        const int16_t a_h = (int16_t)lv_obj_get_height(a);
        lv_obj_t *b = hb_label(r, ref_l2[i], HB_C_TXT2, df);
        lv_obj_set_pos(b, tagw, (lv_coord_t)(2 + a_h));
        lv_obj_set_width(b, (lv_coord_t)(avail - tagw));
        lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
        lv_obj_update_layout(b);
        const int16_t b_h = (int16_t)lv_obj_get_height(b);
        const int16_t h = (int16_t)(2 + a_h + b_h + 4);
        lv_obj_set_height(r, h);
        roff[i] = total;
        total = (int16_t)(total + h + 2);
        rowobj[i] = r;
    }
    /* The reader's own row is the one control: the poll is an act on the reader, and pressing the row that names the
     * part is the shortest honest path to it. */
    const int16_t rr_h = (int16_t)(nf->line_height + df->line_height + 6);
    lv_obj_t *rr = page_row(s_page, (lv_coord_t)(W - 2 * M), rr_h);
    lv_obj_set_pos(rr, M, 0);
    lv_obj_add_flag(rr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(rr, poll_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(rr, poll_key_cb, LV_EVENT_KEY, NULL);
    /* Q711: built the way the gauge page builds its own row - page_row's fill, and the labels centred in it - with
     * the drawing's arrangement: the name on the left, the caret and the value against the right edge. The three
     * earlier attempts took the fill away, and the row's focused ink is inherited from that fill's style, so the text
     * went dark on dark. The fill stays; what moves is the arrangement. */
    lv_obj_t *rlab = hb_label(rr, "TAG POLL", HB_C_TXT, nf);
    lv_obj_set_pos(rlab, 5, (lv_coord_t)((rr_h - 2 - nf->line_height) / 2));
    const char *rvs = present ? "PN532 - PRESENT" : "NO PART ON THIS BOARD";
    const int16_t rv_w = (int16_t)hb_text_w(rvs, df);
    lv_obj_t *rval = hb_label(rr, rvs, HB_C_TXT2, df);
    lv_obj_set_pos(rval, (lv_coord_t)(W - 2 * M - 5 - rv_w),
                   (lv_coord_t)((rr_h - 2 - df->line_height) / 2));
    lv_obj_t *caret = hb_label(rr, ">", HB_C_BLUE, df);
    lv_obj_set_pos(caret, (lv_coord_t)(W - 2 * M - 5 - rv_w - 8),
                   (lv_coord_t)((rr_h - 2 - df->line_height) / 2));
    s_rr_lab = rlab; s_rr_val = rval;
    lv_obj_add_event_cb(rr, rr_focus_cb, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(rr, rr_focus_cb, LV_EVENT_DEFOCUSED, NULL);
    roff[2] = total;
    total = (int16_t)(total + rr_h);
    rowobj[2] = rr;

    const bool rows = tall && ((rows_top - 6) - (head_h + 3)) >= (int16_t)(need_min + 4 + total);
    const int16_t ry = (int16_t)(rows_top - (rows ? total : 0));
    for (int i = 0; i < 3; i++) {
        if (rows) {
            lv_obj_set_pos(rowobj[i], M, (lv_coord_t)(ry + roff[i]));
            if (i == 2) {
                lv_group_t *grp = hb_ui_group();
                if (grp) lv_group_add_obj(grp, rowobj[i]);
            }
        } else {
            lv_obj_add_flag(rowobj[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    /* The state: the glyph, the word, and the two sentences that say what the word means. It sits above the rows and
     * takes what height is left, so the page reads from the answer down to what it can do. */
    const int16_t st_top = (int16_t)(head_h + 3);
    const int16_t st_h = (int16_t)((rows ? ry : rows_top) - 6 - st_top);
    const int16_t glyph = (tall && st_h >= (int16_t)(need_min + 4 + 17 + 2)) ? 17 : 0;
    const int16_t need = (int16_t)(need_min + (glyph ? glyph + 2 : 0));
    /* Q711: the drawing anchors the state block below the head, at its own 33 px, and leaves the gap between it and
     * the rows empty. Centring it in whatever the rows left put the glyph and the word 32 px lower than the drawing
     * - the block moved with the rows rather than with the page. */
    int16_t wy = (int16_t)(st_top + (tall ? 5 : 0));
    if (wy + need > (int16_t)((rows ? ry : rows_top) - 4)) wy = (int16_t)(st_top + (st_h > need ? (st_h - need) / 2 : 0));
    if (glyph) {
        lv_obj_t *g = hb_icon(s_page, HB_ICON_NFC, glyph, HB_C_TXT2);
        lv_obj_set_pos(g, M, wy);
        wy = (int16_t)(wy + glyph + 4);
    }
    lv_obj_t *wl = hb_label(s_page, word, col, wf);
    lv_obj_set_pos(wl, M, wy);
    lv_obj_t *a1 = hb_label(s_page, l1, HB_C_TXT2, df);
    lv_obj_set_pos(a1, M, (lv_coord_t)(wy + wf->line_height + 2));
    lv_obj_t *a2 = hb_label(s_page, l2, HB_C_TXT2, df);
    lv_obj_set_pos(a2, M, (lv_coord_t)(wy + wf->line_height + 2 + df->line_height + 1));

    /* The ring starts on the one thing a press does: the reader's row. A person who presses without turning first
     * polls, which is the action the footer names. */
    lv_group_t *g = hb_ui_group();
    if (g && rr) lv_group_focus_obj(rr);

    /* The sheet's footer is EXIT / PRESS NONE / TURN. The press is named because it does something; the turn is dead
     * on a page with nothing but two rows and one press on it, so it says so. */
    const char *acts[3] = { hb_sheet_back_word(), "PRESS POLL", hb_sheet_turn_word() };
    const uint32_t cols[3] = { HB_C_TXT2, HB_C_BLUE, HB_C_TXT2 };
    hb_sheet_footer_back(s_page, W, foot_y, acts, cols, 3, df);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    (void)parent;
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");   // the footer's exit cell is the way back: it names the gesture and it is live
    s_page = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(s_page);
    lv_obj_set_pos(s_page, 0, HB_STRIP_H);
    lv_obj_set_size(s_page, (lv_coord_t)lv_display_get_horizontal_resolution(NULL),
                    (lv_coord_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H));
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
