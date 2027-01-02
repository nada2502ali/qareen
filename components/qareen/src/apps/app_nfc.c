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
/* A2: the radio was never taken, so no poll went out. It used to share NFC_STATE_MUTE with the reader that
 * answered nothing, and the page then said "THE POLL WENT OUT AND NO FRAME CAME BACK" and "CHECK THE PART ON
 * THE BUS" - blaming the PN532 for a gate refusal or for another app holding the radio. Same class as Q364
 * and Q777 on the defence and csi pages. */
#define NFC_STATE_NO_RADIO 6

static lv_obj_t *s_page;
static int s_state = NFC_STATE_PROBE;
static char s_uid[40];

static void page_fill(void);

/* The state a poll that never happened leaves behind. One place, so the page and the harness's seam cannot
 * disagree about which state an acquire failure produces - the defect this replaces was that failure sharing
 * the reader's state, and a seam that set the state itself would have hidden it again. */
static void radio_not_taken(const char *owner)
{
    s_state = NFC_STATE_NO_RADIO;
    snprintf(s_uid, sizeof s_uid, "%s", owner ? owner : "");
}

/* The poll, and the sentence each answer earns. The bus is claimed for the duration and a refusal is shown rather
 * than swallowed: "not found" with no explanation is how a bus collision looks to a person. */
static void poll_cb(lv_event_t *e)
{
    (void)e;
    s_uid[0] = '\0';
    hb_lease_t lease;
    /* The arbiter's way back: this poll is the only NFC holder, so a live lease in its name before this one is a
     * poll that ended without giving the radio back. */
    hb_hal_radio_reclaim("nfc-lab", "an NFC poll of this app ended without giving the radio back");
    if (hb_hal_radio_acquire("nfc-lab", HB_RADIO_NFC, HB_EFFECT_RADIO_RX, 0, &lease) != HB_OK) {
        radio_not_taken(hb_hal_radio_owner());
        return;
    }
    char uid[40] = "";
    const hb_result_t r = hb_hal_nfc_poll(uid, sizeof uid);
    bool held = true;
    hb_hal_radio_give_back(&lease, &held, "nfc-lab");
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
    /* The page is one build: the head's word, the band's sentence and the rows are drawn from the state this press just
     * set, so they cannot disagree about which answer they are showing. */
    page_fill();
}

static void state_words(const char **word, const char **l1, const char **l2, uint32_t *col)
{
    /* The sentence naming the radio's holder, owned here so the page can hold the pointer after return. */
    static char s_no_radio[80];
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
    case NFC_STATE_NO_RADIO:
        /* The two facts a person needs: nothing was sent, and who has the radio. The holder's name is
         * copied into a static of this function because the page keeps the pointers after it returns. */
        *word = "NO POLL WAS SENT";
        *l1 = "THIS APP COULD NOT TAKE THE RADIO, SO NOTHING WENT OUT.";
        if (s_uid[0]) snprintf(s_no_radio, sizeof s_no_radio, "THE RADIO IS HELD BY %s.", s_uid);
        else snprintf(s_no_radio, sizeof s_no_radio, "NO OWNER IS RECORDED FOR THE RADIO.");
        *l2 = s_no_radio;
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

/* The head's state word: one or two words, the sheet's shape for it (MOUNTED, NO PIN, NOMINAL). The long word the page
 * has always said - "THE READER DID NOT ANSWER" - is a sentence about the state, and a sentence belongs in the band. */
static const char *state_word_short(void)
{
    switch (s_state) {
    case NFC_STATE_CARD:   return "CARD";
    case NFC_STATE_EMPTY:  return "NO CARD";
    case NFC_STATE_MUTE:   return "NO ANSWER";
    case NFC_STATE_NONE:   return "NO READER";
    case NFC_STATE_NOPATH: return "NO PATH";
    default:               return "READER";
    }
}

static lv_obj_t *s_parent;

/* The page, built the sheet's way. What the box drew by hand - a state block with a word, two sentences and a glyph,
 * then three rows of its own, a press and a back row - is now the sheet's own parts: the short word in the head, the
 * sentence that says what happened in the band above the rows, one row per fact, the poll as the page's one action, and
 * the two-cell footer every converted page carries. The glyph is gone: it illustrated the word beside it and took the
 * room a row needed. */
static void page_fill(void)
{
    if (!s_parent) return;
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);

    const bool present = hb_hal_nfc_present();
    if (s_state == NFC_STATE_PROBE && !present) s_state = NFC_STATE_NONE;
    const char *word = "", *l1 = "", *l2 = "";
    uint32_t col = HB_C_TXT2;
    state_words(&word, &l1, &l2, &col);
    (void)word;   /* the long form is the sentence's job now; the head carries the short word */

    /* The band is as tall as its sentence needs at the width it is drawn, never shorter than one line. */
    int16_t band_h = 0;
    {
        lv_point_t sz;
        lv_txt_get_size(&sz, l1, hb_font_for_cell(5), 0, 0, (lv_coord_t)(W - 14), LV_TEXT_FLAG_NONE);
        band_h = (int16_t)(sz.y + 5);
        const int16_t one = (int16_t)hb_sheet_say_h();
        if (band_h < one) band_h = one;
    }
    hb_sheet_page_reserve(band_h);

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > RADIO > NFC", "NFC READER", state_word_short());
    s_page = pg.page;
    lv_obj_t *body = pg.body;

    {
        lv_obj_t *b = hb_label(pg.page, l1, col, hb_font_for_cell(5));
        lv_label_set_long_mode(b, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(b, 5, (lv_coord_t)(pg.body_y - band_h));
        lv_obj_set_size(b, (lv_coord_t)(W - 10), band_h);
        lv_obj_set_style_pad_left(b, 2, 0);
        lv_obj_set_style_pad_top(b, 1, 0);
        hb_sheet_say_note(l1);
    }

    /* The three facts, then the one thing a press does. A fact is a row, not a button: the rows the box drew had a
     * focus plate and no callback, so a press on them answered nothing. */
    hb_sheet_row_static(body, "TAG POLL", "WRITTEN - NEVER RUN ON A READER", "driver", HB_C_TXT2, false);
    hb_sheet_row_static(body, "EMULATION", "NOT IMPLEMENTED", "none", HB_C_DISABLED, false);
    hb_sheet_row_static(body, "READER", present ? "PN532 - PRESENT" : "NO PART ON THIS BOARD",
                        present ? "present" : "absent", present ? HB_C_TXT : HB_C_WARN, false);
    {
        /* The advice sentence is the row's line, because it says what to do with this row. */
        lv_obj_t *r = hb_sheet_row(body, "POLL THE FIELD", l2, "POLL", HB_C_BLUE, true);
        if (r) { lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, poll_cb, LV_EVENT_CLICKED, NULL); }
        lv_group_t *g = hb_ui_group();
        if (g && r) lv_group_focus_obj(r);
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

/* The shell deletes a hosted page at a transition before this app's stop() runs, so the pointer goes with it. */
static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    s_page = NULL;
    page_fill();
    return s_page;
}

static void stop(void)
{
    s_parent = NULL;
    s_page = NULL;
    hb_ui_declare_back_place("");
}

static const hb_app_t APP = {
    .id = "nfc", .name = "NFC", .summary = "PN532 reader: UID only",
    .cat = HB_CAT_RADIO, .perms = HB_PERM_HW_NFC, .icon = "nfc", .view = view, .stop = stop,
};

hb_result_t hb_app_nfc_register(void) { return hb_app_register(&APP); }

#ifdef HB_HOST_BUILD
/* The harness's way in: the page's words are chosen from the state, and a sentence is the only thing that can
 * be wrong about a refusal. This lets a check read the sentence without a display. */
void hb_app_nfc_words(const char **word, const char **l1, const char **l2, uint32_t *col)
{
    state_words(word, l1, l2, col);
}

/* The two states a check reads: the one an acquire failure produces, and the one a silent reader produces.
 *
 * N8: "failed" used to call radio_not_taken() with a name - the helper one level below the poll - so a regression in
 * poll_cb's own wiring, asking the arbiter and describing the refusal it got, passed the check that names the poll.
 * The radio is taken by another app now, which is the state a device reaches when a page holds it, and poll_cb runs
 * for real and takes its refusal branch. That needs a device whose image it can check (Q732 refuses a gated effect on
 * a board that cannot), which is why the harness that drives this runs the crypto binary with the image fixture.
 *
 * "mute" stays a state: the sentence for a reader that answered nothing is about the reader, not about the acquire. */
void hb_app_nfc_simulate(const char *what, const char *owner)
{
    if (what && !strcmp(what, "failed")) {
        const char *who = (owner && owner[0]) ? owner : "wifi";
        hb_lease_t other = HB_LEASE_NONE;
        bool held = true;
        (void)hb_hal_radio_acquire(who, HB_RADIO_NFC, HB_EFFECT_RADIO_RX, 0, &other);
        poll_cb(NULL);
        hb_hal_radio_give_back(&other, &held, who);
        return;
    }
    s_state = NFC_STATE_MUTE;
    s_uid[0] = '\0';
}
#endif
