#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_toolkit.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

/* Sub-GHz, drawn the way the sheet draws it (docs/DESIGN/sheet, screen 8 THE 433 BAND).
 *
 * The app is in the build and the module is in the board; the receive path is not written. So the page draws what
 * exists and nothing else: the frame the trace will be read in, the threshold rule the operator sets, and the tune.
 * There is no trace, because a trace is a measurement and nothing here measured anything, and the page says so in the
 * frame rather than leaving an empty box to be read as a flat signal. The head carries the peak as "--" and the
 * frequency the part is tuned to; when the receive path is written the trace appears in this same frame and nothing
 * else about the page changes.
 *
 * Nothing on the page is pressed: with no trace there is no peak to hold, and with no tune call there is nothing for
 * the dial to turn. The footer says both, in the sheet's own vocabulary. */

#define SUBGHZ_LO_MHZ   300
#define SUBGHZ_HI_MHZ   928
#define SUBGHZ_TUNE_MHZ 433.920f
#define SUBGHZ_THRESH   34   /* per cent of the frame height, the sheet's threshold rule */

static lv_obj_t *s_page;

static void back_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_back();
}

/* A hairline across the frame: the grid the trace will be read against. */
static void hline(lv_obj_t *parent, int16_t x, int16_t y, int16_t w, uint32_t col)
{
    lv_obj_t *l = lv_obj_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, 1);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(l, hb_hex(col), 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
}

/* The threshold rule is dashed on the sheet, and the dash is what tells a level the operator set from a line the
 * part measured. Drawn as the sheet draws it: 3 on, 2 off, in the accent, because it is the one thing on the frame
 * a person put there. */
static void rule_dashed(lv_obj_t *parent, int16_t x, int16_t y, int16_t w, uint32_t col)
{
    for (int16_t dx = 0; dx < w; dx += 5) {
        const int16_t seg = (int16_t)((dx + 3 <= w) ? 3 : w - dx);
        lv_obj_t *d = lv_obj_create(parent);
        lv_obj_remove_style_all(d);
        lv_obj_set_pos(d, (lv_coord_t)(x + dx), y);
        lv_obj_set_size(d, seg, 1);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(d, hb_hex(col), 0);
        lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE);
    }
}

/* The boundary line: the module is there and the receive path is not, and that sentence decides what the rest of
 * the page may draw. It comes from the HAL, so a board without the part says so in the same place rather than
 * showing a band it cannot hear. On a narrow panel the sentence is set on two lines at its own dash rather than
 * clipped at the glass, so every word stays. Returns the y the next line of the body starts at. */
static int16_t boundary(lv_obj_t *page, int16_t x, int16_t w, int16_t y, const lv_font_t *df, bool present)
{
    const char *band = present ? "MODULE DETECTED - NO RECEIVE PATH IN THIS BUILD"
                               : "NO MODULE ON THIS BOARD - NOTHING TO TUNE";
    const uint32_t col = present ? HB_C_WARN : HB_C_TXT2;
    const char *cut = strstr(band, " - ");
    if (cut && hb_text_w(band, df) > w) {
        char l1[64];
        const size_t n = (size_t)(cut - band) + 2;
        if (n < sizeof l1) {
            memcpy(l1, band, n);
            l1[n] = '\0';
            lv_obj_t *b1 = hb_label(page, l1, col, df);
            lv_obj_set_pos(b1, x, y);
            lv_obj_t *b2 = hb_label(page, band + n + 1, col, df);
            lv_obj_set_pos(b2, x, (lv_coord_t)(y + df->line_height + 1));
            return (int16_t)(y + 2 * df->line_height + 1 + 4);
        }
    }
    lv_obj_t *b = hb_label(page, band, col, df);
    lv_obj_set_pos(b, x, y);
    return (int16_t)(y + df->line_height + 4);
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
    /* A panel 135 px tall holds the head, the boundary line, the peak, one row and the footer and has nothing left
     * over. Neither panel is shrunk to suit the other: the frame grows with the glass, and what a short panel cannot
     * hold is named in docs/DESIGN/sheet/README.md rather than set in a smaller face. */
    const bool tall = H >= 200;
    hb_sheet_head(s_page, W, 1, "QAREEN > RADIO > SUB-GHZ", "THE 433 BAND", NULL, df);

    const bool present = hb_hal_subghz_present();
    int16_t y = boundary(s_page, M, (int16_t)(W - 2 * M), (int16_t)(head_h + 3), df, present);

    /* The head of the frame: the peak the trace has not given, and the frequency the part is tuned to. The peak is
     * the big figure and the frequency is the accent one, in the sheet's order and at its weights. */
    const lv_font_t *bf = tall ? hb_font_for_cell(16) : nf;
    char freq[20];
    snprintf(freq, sizeof freq, "%.3f MHz", (double)SUBGHZ_TUNE_MHZ);
    lv_obj_t *pk = hb_label(s_page, "PEAK --", HB_C_TXT, bf);
    lv_obj_set_pos(pk, M, y);
    lv_obj_t *fq = hb_label(s_page, freq, HB_C_BLUE, df);
    lv_obj_set_pos(fq, (lv_coord_t)(W - M - hb_text_w(freq, df)),
                   (lv_coord_t)(y + bf->line_height - df->line_height));

    /* A tall panel carries the sheet's BACK row flush above the footer, because this page covers the app's own
     * chrome and with it the header's chevron: without the row the frame would have no back control at all. A 135 px
     * panel keeps the strip's chevron through the same hide, so it needs no row and the frame gets the height. */
    const int16_t row_h = (int16_t)(nf->line_height + 8);
    const int16_t row_y = (int16_t)(foot_y - 3 - row_h);
    int16_t cap_y = (int16_t)((tall ? row_y - 3 : foot_y - 3) - df->line_height);

    const int16_t plot_top = (int16_t)(y + bf->line_height + 4);
    const int16_t plot_w = (int16_t)(W - 2 * M);
    int16_t plot_h = (int16_t)(cap_y - 4 - plot_top);
    if (plot_h < 22) {
        /* The band numbers go before the frame does: the frame is the page, and the numbers are a caption. */
        cap_y = (int16_t)((tall ? row_y - 3 : foot_y - 3) - 4);
        plot_h = (int16_t)(cap_y - 4 - plot_top);
        if (plot_h < 22) cap_y = -1;
        if (plot_h < 22) plot_h = (int16_t)((tall ? row_y - 3 : foot_y - 3) - 4 - plot_top);
    }
    if (plot_h < 10) plot_h = 10;

    /* The frame the trace will be read in, drawn as a frame: one hairline round it, so the grid and the rule inside
     * are read as one picture and not as rules across the page. */
    lv_obj_t *frame = lv_obj_create(s_page);
    lv_obj_remove_style_all(frame);
    lv_obj_set_pos(frame, M, plot_top);
    lv_obj_set_size(frame, plot_w, plot_h);
    lv_obj_set_style_border_width(frame, 1, 0);
    lv_obj_set_style_border_color(frame, hb_hex(HB_C_LINE), 0);
    lv_obj_clear_flag(frame, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    const int16_t in_x = (int16_t)(M + 1), in_w = (int16_t)(plot_w - 2), in_y = (int16_t)(plot_top + 1);
    const int16_t in_h = (int16_t)(plot_h - 2);
    if (in_h >= 28) {
        for (int i = 1; i <= 3; i++) hline(s_page, in_x, (int16_t)(in_y + in_h * i / 4), in_w, HB_C_LINE);
    }
    const int16_t th_y = (int16_t)(in_y + in_h - (in_h * SUBGHZ_THRESH) / 100);
    rule_dashed(s_page, in_x, th_y, in_w, HB_C_BLUE);

    /* The words sit in the space above the rule, which is where a peak would be read: on a short panel that space is
     * all the frame has, and centring the words in the whole frame put them across the rule. */
    const char *nt = "NO TRACE";
    const int16_t above_h = (int16_t)(th_y - in_y);
    const int16_t nt_y = (int16_t)(in_y + (above_h - nf->line_height) / 2);
    lv_obj_t *ntl = hb_label(s_page, nt, HB_C_TXT2, nf);
    lv_obj_set_pos(ntl, (lv_coord_t)(M + (plot_w - hb_text_w(nt, nf)) / 2), nt_y);
    if (in_h >= 44) {
        const char *nm = "NOTHING WAS MEASURED";
        lv_obj_t *nml = hb_label(s_page, nm, HB_C_TXT2, df);
        lv_obj_set_pos(nml, (lv_coord_t)(M + (plot_w - hb_text_w(nm, df)) / 2),
                       (lv_coord_t)(nt_y + nf->line_height + 1));
    }

    /* The band the part covers, under the frame: the CC1101's own limits, not a reading. */
    if (cap_y > 0) {
        char cap[40];
        snprintf(cap, sizeof cap, "%d - %d - %d - %d MHz", SUBGHZ_LO_MHZ, 433, 868, SUBGHZ_HI_MHZ);
        lv_obj_t *cpl = hb_label(s_page, cap, HB_C_TXT2, df);
        lv_obj_set_pos(cpl, M, cap_y);
    }

    if (tall) {
        lv_obj_t *back = lv_obj_create(s_page);
        lv_obj_remove_style_all(back);
        lv_obj_set_size(back, plot_w, row_h);
        lv_obj_set_pos(back, M, row_y);
        lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(back, hb_hex(HB_C_BG2), 0);
        lv_obj_set_style_bg_opa(back, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(back, 4, 0);
        lv_obj_set_style_border_width(back, 1, 0);
        lv_obj_set_style_border_color(back, hb_hex(HB_C_LINE), 0);
        lv_obj_set_style_bg_color(back, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
        lv_obj_set_style_border_color(back, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
        lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_t *blb = hb_label(back, "BACK", HB_C_TXT, nf);
        lv_obj_set_pos(blb, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
        lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);
        hb_ui_mark_back(back, "row");
        lv_group_t *g = hb_ui_group();
        if (g) lv_group_add_obj(g, back);
    }

    /* The sheet's footer for this page is EXIT / NO RECEIVE / TURN TUNE. Two of those three would be untrue here:
     * the page has no press that receives, and nothing in the tree tunes, so the dial has nothing to turn. The words
     * are the sheet's own vocabulary for an absent action, and the reason is in docs/DESIGN/sheet/README.md. */
    const char *acts[3] = { "END = BACK", "NO RECEIVE", "TURN NONE" };
    const uint32_t cols[3] = { HB_C_TXT2, HB_C_TXT2, HB_C_TXT2 };
    hb_sheet_footer(s_page, W, foot_y, acts, cols, 3, df);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    (void)parent;
    /* The sheet's page covers the app's own chrome: its head is the only header, as on the Wi-Fi and BLE pages. */
    hb_ui_app_chrome_hide(true);
    /* Where the page draws its own back row it says so, so the record can tell a control the page put where it said
     * from one that is somewhere it did not. On a short panel the control is the shell's chevron and there is nothing
     * to declare. */
    hb_ui_declare_back_place((lv_display_get_vertical_resolution(NULL) - HB_STRIP_H) >= 200 ? "row" : "");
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
    .id = "subghz", .name = "Sub-GHz", .summary = "CC1101 detected; no receive path in this build",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_RF, .icon = "rf", .view = view, .stop = stop,
};

void hb_app_subghz_register(void) { hb_app_register(&APP); }
