#include "hb_apps.h"
#include "hb_log.h"
#include "hb_fmt.h"
#include "hb_config.h"
#include "hb_hal.h"
#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_toolkit.h"
#include "hb_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Sub-GHz, drawn the way the sheet draws it: two pages of one app (docs/DESIGN/sheet, screens 8 and 9).
 *
 * Page one is THE 433 BAND: the frame the trace will be read in, the threshold rule the operator sets, and the tune.
 * There is no trace, because a trace is a measurement and nothing here measured anything. Page two is TUNED TO 433:
 * the gauge, which is a number that was set and not a number that was read, and the two rows under it.
 *
 * The app is in the build and the module is in the board; the receive path is not written and there is no tune call
 * in the HAL at all - hb_hal.h offers hb_hal_subghz_present() and hb_hal_subghz_status() and nothing that sets the
 * part - so the gauge says the part has not been set, in the same voice page one uses for the trace it has not got.
 *
 * The turn is the route between the pages, which is the sheet's own input model: a turn moves the ring, and a page
 * with nothing on it to stop the ring turns the page. Neither footer says TURN TUNE: there is no call that sets the
 * part, so a turn does not tune, and a footer is read as instructions. Page one has nothing focusable, so a turn
 * there goes to the gauge; on the gauge the ring sits on the step row and a turn past it comes back.
 *
 * The turn is not a widget's key handler, and that is checked rather than assumed: LVGL sends NEXT to
 * lv_group_focus_next and a detent in navigate mode does the same, so LV_EVENT_KEY for either never reaches an
 * object. The route lives on the hook the shell offers - hb_app_set_page_turn, called from hb_input_indev when the
 * ring is on the page's edge object - so the same turn arrives from the knob and from the keyboard. */

#define SUBGHZ_LO_MHZ   300
#define SUBGHZ_HI_MHZ   928
#define SUBGHZ_TUNE_MHZ 433.920f
#define SUBGHZ_THRESH   34   /* per cent of the frame height, the sheet's threshold rule */

#define SUBGHZ_STEP_KEY "subghz.step"

static lv_obj_t *s_band, *s_gauge;   /* page one, page two */
static lv_obj_t *s_band_focus;       /* the page-one object the group holds so a turn reaches it */
static lv_obj_t *s_step_row;         /* the gauge's one pressable row */
static bool s_on_gauge;

static void back_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_back();
}

static int32_t step_ms(void)
{
    int32_t v = hb_config_get_i32(SUBGHZ_STEP_KEY, 40);
    if (v != 20 && v != 40 && v != 80 && v != 160) v = 40;
    return v;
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
    /* Q713: the drawing draws this line in the page's dim ink inside its band; the page drew it as an alert. The
     * sentence says what the build cannot do, which is a fact about the page, not a fault happening now. */
    const uint32_t col = HB_C_TXT2;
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

/* ---------------------------------------------------------------- page one: the band */

static void band_fill(void)
{
    if (!s_band) return;
    lv_obj_clean(s_band);
    lv_obj_update_layout(s_band);
    const int16_t W = (int16_t)lv_obj_get_width(s_band), H = (int16_t)lv_obj_get_height(s_band);
    const lv_font_t *nf = hb_font_for_cell(8), *df = hb_font_for_cell(7);
    const int16_t M = 5, head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    /* A panel 135 px tall holds the head, the boundary line, the peak, one row and the footer and has nothing left
     * over. Neither panel is shrunk to suit the other: the frame grows with the glass, and what a short panel cannot
     * hold is named in docs/DESIGN/sheet/README.md rather than set in a smaller face. */
    const bool tall = H >= 200;
    const bool present = hb_hal_subghz_present();
    /* The head carries the state the footer's middle cell used to: NO RECEIVE when the part is there and this build has
     * no path to it, NO MODULE when there is no part at all. */
    hb_sheet_head(s_band, W, 1, "QAREEN > RADIO > SUB-GHZ", "THE 433 BAND", present ? "NO RECEIVE" : "NO MODULE", df);

    int16_t y = boundary(s_band, M, (int16_t)(W - 2 * M), (int16_t)(head_h + 3), df, present);

    /* The head of the frame: the peak the trace has not given, and the frequency the part is tuned to. The peak is
     * the big figure and the frequency is the accent one, in the sheet's order and at its weights. */
    const lv_font_t *bf = tall ? hb_font_for_cell(16) : nf;
    char freq[20], fnum[12];
    hb_fmt_dec(fnum, sizeof fnum, SUBGHZ_TUNE_MHZ, 3);   /* Q843: no %f on the device */
    snprintf(freq, sizeof freq, "%s MHz", fnum);
    lv_obj_t *pk = hb_label(s_band, "--", HB_C_TXT, bf);   /* Q713: the drawing draws the dashes, not the word */
    lv_obj_set_pos(pk, M, y);
    lv_obj_t *fq = hb_label(s_band, freq, HB_C_BLUE, df);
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
    lv_obj_t *frame = lv_obj_create(s_band);
    lv_obj_remove_style_all(frame);
    lv_obj_set_pos(frame, M, plot_top);
    lv_obj_set_size(frame, plot_w, plot_h);
    /* Q713: the drawing has no frame round the plot - the three rules and the dashed threshold are the picture. A
     * border round them made a box the trace would be read inside, which the drawing does not ask for. */
    lv_obj_set_style_border_width(frame, 0, 0);
    lv_obj_clear_flag(frame, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    const int16_t in_x = (int16_t)(M + 1), in_w = (int16_t)(plot_w - 2), in_y = (int16_t)(plot_top + 1);
    const int16_t in_h = (int16_t)(plot_h - 2);
    if (in_h >= 28) {
        for (int i = 1; i <= 3; i++) hline(s_band, in_x, (int16_t)(in_y + in_h * i / 4), in_w, HB_C_LINE);
    }
    const int16_t th_y = (int16_t)(in_y + in_h - (in_h * SUBGHZ_THRESH) / 100);
    rule_dashed(s_band, in_x, th_y, in_w, HB_C_BLUE);

    /* The words sit in the space above the rule, which is where a peak would be read: on a short panel that space is
     * all the frame has, and centring the words in the whole frame put them across the rule. */
    const char *nt = "NO TRACE";
    const int16_t above_h = (int16_t)(th_y - in_y);
    const int16_t nt_y = (int16_t)(in_y + (above_h - nf->line_height) / 2);
    /* The words are the frame's own children, not two labels placed over it from the page: they are read inside the
     * picture, and as the page's labels the record had them and the frame in the same pixels on every board. Their
     * offsets are the frame's own, so the glass is unchanged. */
    lv_obj_t *ntl = hb_label(frame, nt, HB_C_TXT2, nf);
    lv_obj_set_pos(ntl, (lv_coord_t)((plot_w - hb_text_w(nt, nf)) / 2), (lv_coord_t)(nt_y - plot_top));
    if (in_h >= 44) {
        const char *nm = "NOTHING WAS MEASURED";
        lv_obj_t *nml = hb_label(frame, nm, HB_C_TXT2, df);
        lv_obj_set_pos(nml, (lv_coord_t)((plot_w - hb_text_w(nm, df)) / 2),
                       (lv_coord_t)(nt_y + nf->line_height + 1 - plot_top));
    }
    /* The grid and the rule inside the frame are the page's, drawn after the frame was made, so as the frame's children
     * the words would be drawn under them - on a short panel a rule crosses the words. The frame itself paints nothing
     * (no style at all), so bringing it forward lifts the words over the drawing and changes no other pixel. */
    lv_obj_move_foreground(frame);

    /* The band the part covers, under the frame: the CC1101's own limits, not a reading. */
    if (cap_y > 0) {
        char cap[40];
        snprintf(cap, sizeof cap, "%d - %d - %d - %d MHz", SUBGHZ_LO_MHZ, 433, 868, SUBGHZ_HI_MHZ);
        lv_obj_t *cpl = hb_label(s_band, cap, HB_C_TXT2, df);
        lv_obj_set_pos(cpl, M, cap_y);
    }

    /* Q713: the drawing has no BACK row here. The footer's exit cell is the page's back - hb_sheet_footer_back marks it
     * and wires it - so a row saying the same thing was a second control for one job. */
    (void)row_y;

    /* Two cells, like every converted page. The middle one said NO RECEIVE, which is the page's state and is in the head
     * now; TURN TUNE would promise a tune this build cannot perform, and the turn cell already says what the turn does. */
    const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
    const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
    hb_sheet_footer_back(s_band, W, foot_y, acts, cols, 2, df);

    /* Page one's whole body is a frame and nothing on it can take the ring, so the page itself is what the ring
     * holds: a 1 px object that draws nothing, so the turn has an edge object to be handed up from. It is rebuilt
     * with the page, because the fill cleans everything the page owns. */
    s_band_focus = lv_obj_create(s_band);
    lv_obj_remove_style_all(s_band_focus);
    lv_obj_set_size(s_band_focus, 1, 1);
    lv_obj_set_pos(s_band_focus, 0, 0);
    lv_obj_add_flag(s_band_focus, LV_OBJ_FLAG_CLICKABLE);
    lv_group_t *g = hb_ui_group();
    if (g) {
        lv_group_add_obj(g, s_band_focus);
        if (!s_on_gauge) lv_group_focus_obj(s_band_focus);
    }
}

/* ---------------------------------------------------------------- page two: the gauge */

static void gauge_fill(void);

static void step_cb(lv_event_t *e)
{
    (void)e;
    int32_t v = step_ms();
    v = v == 20 ? 40 : v == 40 ? 80 : v == 80 ? 160 : 20;
    /* Audit item 10: proven, so the row cannot show a step the store did not take. */
    if (hb_config_set_i32_proven(SUBGHZ_STEP_KEY, v) != HB_OK)
        HB_LOGW("subghz", "the step row did not reach the store: it stays %ld ms", (long)step_ms());
    gauge_fill();
}

static void show(bool gauge_page);

static void gauge_fill(void)
{
    if (!s_gauge) return;
    lv_obj_clean(s_gauge);
    lv_obj_update_layout(s_gauge);
    const int16_t W = (int16_t)lv_obj_get_width(s_gauge), H = (int16_t)lv_obj_get_height(s_gauge);
    const lv_font_t *nf = hb_font_for_cell(8), *df = hb_font_for_cell(7);
    const int16_t M = 5, head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const bool tall = H >= 200;
    /* The sheet titles this page TUNED TO 433, and eight lines under the title the page says the part has not been
     * set. The title is the largest claim on the glass, so it names the page instead of asserting a state the build
     * cannot reach: THE 433 GAUGE, the way page one is THE 433 BAND. Named in docs/DESIGN/sheet/README.md. */
    /* The state this page can honestly claim: this build has no transmit path, which is what the footer's NO SEND said
     * and what the head says now. */
    hb_sheet_head(s_gauge, W, 1, "QAREEN > RADIO > 433 MHZ", "THE 433 GAUGE", "NO SEND", df);

    const bool present = hb_hal_subghz_present();
    int16_t y = boundary(s_gauge, M, (int16_t)(W - 2 * M), (int16_t)(head_h + 3), df, present);

    /* A 135 px panel needs every pixel between the boundary line and the two setting rows for the number, so the row
     * boxes there are the words plus the smallest padding that still reads as a row. The words are not smaller. */
    const int16_t row_h = (int16_t)(nf->line_height + (tall ? 8 : 6));
    const int16_t row_y = (int16_t)(foot_y - 3 - row_h);
    const int16_t back_y = tall ? row_y : (int16_t)-1;
    /* The two setting rows sit above the BACK row, and the gauge takes what is left between the boundary line and
     * them. Rows grow with the panel; the type does not. */
    const int16_t settings_y = (int16_t)((tall ? row_y : foot_y - 3) - 3 - 2 * row_h - 2);
    const int16_t g_top = (int16_t)(y + 2);
    int16_t g_h = (int16_t)(settings_y - 4 - g_top);
    if (g_h < 40) g_h = 40;

    /* The gauge: the part's own range as the arc, and the set frequency as the accent part of it. Nothing here is a
     * reading - the arc is the band, the accent is where the dial was put. The number and the line that says what it
     * is sit under the arc rather than inside it, so the arc's own strokes never cross the words. */
    char val[16], lo[8], hi[8];
    hb_fmt_dec(val, sizeof val, SUBGHZ_TUNE_MHZ, 2);   /* Q843: no %f on the device */
    snprintf(lo, sizeof lo, "%d", SUBGHZ_LO_MHZ);
    snprintf(hi, sizeof hi, "%d", SUBGHZ_HI_MHZ);
    const int16_t uw = (int16_t)hb_text_w("MHz", df);
    /* The caption names the value and no action: nothing has set the part, so nothing here may read as though it
     * had. NOMINAL is the frequency this build is for, and the line under the gauge says the part is not there yet. */
    const char *set = "NOMINAL";
    const char *nt = "NOT TUNED - THE PART HAS NOT BEEN SET";
    if (tall) {
        /* The arc, with the number inside it where the sheet puts it, and the line that says what the number is under
         * the arc so the arc's own strokes never cross the words. */
        int16_t room = (int16_t)(g_h - df->line_height - 4);
        if (room > (W - 2 * M)) room = (int16_t)(W - 2 * M);
        const int16_t arc_d = room > 40 ? room : 40;
        const int16_t arc_x = (int16_t)(M + ((W - 2 * M) - arc_d) / 2);
        /* The region the stroke leaves, and the one fact this page has to respect: the number and its unit have to fit
         * inside it or the arc's own ink crosses the words. When they do not, the number steps down a face - the value
         * is what is too big for the arc, so the value is what changes; the region is not widened to hide it and the arc
         * is not grown past the height the page has. */
        const int16_t aw = 6;
        const int16_t in_x = (int16_t)(arc_x + aw), in_y = (int16_t)(g_top + aw);
        const int16_t in_w = (int16_t)(arc_d - 2 * aw), in_h = (int16_t)(arc_d - 2 * aw);
        const lv_font_t *vf = tall ? hb_font_for_cell(16) : nf;
        const int16_t vw = (int16_t)hb_text_w(val, vf);
        lv_obj_t *arc = lv_arc_create(s_gauge);
        lv_obj_set_size(arc, arc_d, arc_d);
        lv_obj_set_pos(arc, arc_x, g_top);
        lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
        lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
        lv_obj_set_style_arc_width(arc, 6, LV_PART_MAIN);
        lv_obj_set_style_arc_color(arc, hb_hex(HB_C_LINE), LV_PART_MAIN);
        lv_obj_set_style_arc_width(arc, 6, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(arc, hb_hex(HB_C_BLUE), LV_PART_INDICATOR);
        lv_arc_set_rotation(arc, 135);
        lv_arc_set_bg_angles(arc, 0, 270);
        lv_arc_set_range(arc, 0, 1000);
        const int32_t frac =
            (int32_t)(((SUBGHZ_TUNE_MHZ - SUBGHZ_LO_MHZ) / (SUBGHZ_HI_MHZ - SUBGHZ_LO_MHZ)) * 1000.0f);
        lv_arc_set_value(arc, frac);
        lv_obj_t *lol = hb_label(s_gauge, lo, HB_C_TXT2, df);
        lv_obj_set_pos(lol, (lv_coord_t)(in_x + 1), (lv_coord_t)(in_y + in_h - df->line_height));
        lv_obj_t *hil = hb_label(s_gauge, hi, HB_C_TXT2, df);
        lv_obj_set_pos(hil, (lv_coord_t)(in_x + in_w - 1 - hb_text_w(hi, df)),
                       (lv_coord_t)(in_y + in_h - df->line_height));
        /* The number in the middle of the arc, in one block: value, then the unit under it, then the words that say
         * what it is. The unit sat beside the value and the pair measured 64 px against the 60 the stroke leaves, so it
         * went under the number rather than the number going down a face: the value is what the page is for, and the
         * region is what the arc actually leaves free. */
        const int16_t block_h = (int16_t)(vf->line_height + 2 * df->line_height + 2);
        const int16_t by = (int16_t)(in_y + (in_h - block_h) / 2);
        lv_obj_t *vl = hb_label(s_gauge, val, HB_C_TXT, vf);
        lv_obj_set_pos(vl, (lv_coord_t)(in_x + (in_w - vw) / 2), by);
        lv_obj_t *ul = hb_label(s_gauge, "MHz", HB_C_BLUE, df);
        lv_obj_set_pos(ul, (lv_coord_t)(in_x + (in_w - uw) / 2), (lv_coord_t)(by + vf->line_height));
        lv_obj_t *sl = hb_label(s_gauge, set, HB_C_TXT2, df);
        lv_obj_set_pos(sl, (lv_coord_t)(in_x + (in_w - hb_text_w(set, df)) / 2),
                       (lv_coord_t)(by + vf->line_height + df->line_height + 1));
        lv_obj_t *nl = hb_label(s_gauge, nt, HB_C_TXT2, df);
        lv_obj_set_pos(nl, (lv_coord_t)(M + ((W - 2 * M) - hb_text_w(nt, df)) / 2),
                       (lv_coord_t)(g_top + arc_d + 2));
    } else {
        /* A 135 px panel has no height for a gauge: the boundary line, two rows, the back row and the footer leave
         * about twenty pixels between them. The number is set on one line there, with the words that say what it is
         * beside it, and no arc and no band rule at all. Named in docs/DESIGN/sheet/README.md like the rest. */
        const int16_t vx = M;
        /* The short panel draws the number on one line with the words beside it, in the row face: there is no arc here,
         * so nothing to fit inside one. */
        const lv_font_t *vf = nf;
        const int16_t vw = (int16_t)hb_text_w(val, vf);
        lv_obj_t *vl = hb_label(s_gauge, val, HB_C_TXT, vf);
        lv_obj_set_pos(vl, vx, g_top);
        lv_obj_t *ul = hb_label(s_gauge, "MHz", HB_C_BLUE, df);
        lv_obj_set_pos(ul, (lv_coord_t)(vx + vw + 4), (lv_coord_t)(g_top + vf->line_height - df->line_height));
        /* The words that matter most on this page are the ones that say the number has not been applied, so the short
         * panel keeps NOT TUNED where a tall one has room for both the caption and the whole sentence. */
        const char *shortsay = "NOT TUNED";
        lv_obj_t *sl = hb_label(s_gauge, shortsay, HB_C_TXT2, df);
        lv_obj_set_pos(sl, (lv_coord_t)(W - M - hb_text_w(shortsay, df)),
                       (lv_coord_t)(g_top + vf->line_height - df->line_height));
    }

    /* The two settings. COUNTRY is read-only and empty: the tree carries no country source and no band table, so the
     * row says it has no value rather than printing one nothing stands behind. The step row is the one press on the
     * page, and the footer names it. */
    const int16_t sy = (int16_t)(settings_y + 1);
    lv_obj_t *cr = page_row(s_gauge, (lv_coord_t)(W - 2 * M), row_h);
    lv_obj_set_pos(cr, M, sy);
    lv_obj_t *cl = hb_label(cr, "COUNTRY", HB_C_TXT2, nf);
    lv_obj_set_pos(cl, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
    lv_obj_t *cv = hb_label(cr, "--", HB_C_TXT2, nf);
    lv_obj_set_pos(cv, (lv_coord_t)(W - 2 * M - 5 - hb_text_w("--", nf)),
                   (lv_coord_t)((row_h - 2 - nf->line_height) / 2));

    char stepv[12];
    snprintf(stepv, sizeof stepv, "%d MS", (int)step_ms());
    lv_obj_t *sr = page_row(s_gauge, (lv_coord_t)(W - 2 * M), row_h);
    lv_obj_set_pos(sr, M, (lv_coord_t)(sy + row_h + 2));
    lv_obj_add_flag(sr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *srl = hb_label(sr, "STAY ON EACH STEP", HB_C_TXT, nf);
    lv_obj_set_pos(srl, 5, (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
    lv_obj_t *srv = hb_label(sr, stepv, HB_C_BLUE, nf);
    lv_obj_set_pos(srv, (lv_coord_t)(W - 2 * M - 5 - hb_text_w(stepv, nf)),
                   (lv_coord_t)((row_h - 2 - nf->line_height) / 2));
    lv_obj_add_event_cb(sr, step_cb, LV_EVENT_CLICKED, NULL);
    s_step_row = sr;
    lv_group_t *g = hb_ui_group();
    if (g) {
        lv_group_add_obj(g, sr);
        /* The ring lands on the row that presses, so the first thing a turn does on this page is move, and a turn
         * past the page's last object is the turn back. Focusing here rather than in show() keeps the hidden page
         * from taking the ring while page one is on the glass. */
        if (s_on_gauge) lv_group_focus_obj(sr);
    }

    /* Q713: no BACK row on the gauge either; the footer's exit cell is the back. */
    (void)back_y;

    /* Two cells. NO SEND is the head's word now; PRESS CHANGE named the step row, which is on the page and is where the
     * press is done. */
    const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
    const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
    hb_sheet_footer_back(s_gauge, W, foot_y, acts, cols, 2, df);
}

/* ---------------------------------------------------------------- routing between the two pages */

static void show(bool gauge_page)
{
    if (!s_band || !s_gauge) return;
    s_on_gauge = gauge_page;
    if (gauge_page) {
        lv_obj_add_flag(s_band, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_gauge, LV_OBJ_FLAG_HIDDEN);
        gauge_fill();     /* re-draws the page and puts the ring on its step row */
    } else {
        lv_obj_add_flag(s_gauge, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(s_band, LV_OBJ_FLAG_HIDDEN);
        band_fill();      /* re-draws the page and puts the ring on the page itself */
    }
}

/* The route between the two pages, on the shell's page-turn hook. Page one has one neighbour, so a turn either way
 * leaves it; the gauge is the last page, so a turn past its last object comes back to page one. Both directions are
 * the same fact - there are two pages - so the hook is the toggle, and it says so rather than pretending one
 * direction is "next" and the other "previous". */
static bool subghz_page_turn(int dir)
{
    (void)dir;
    if (!s_band || !s_gauge) return false;
    show(!s_on_gauge);
    return true;
}

/* Both of this app's pages are the column's children, not the screen's: same rectangle, one container (D149). The
 * shell deletes a hosted page at a transition before stop() runs, so each page clears its own pointer as it goes. */
static void band_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != s_band) return;
    s_band = NULL;
    s_band_focus = NULL;
}

static void gauge_deleted(lv_event_t *e)
{
    if (lv_event_get_target(e) != s_gauge) return;
    s_gauge = NULL;
}

static lv_obj_t *page_new(void)
{
    lv_obj_t *p = hb_ui_page_begin();
    if (!p) return NULL;
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(p, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    return p;
}

static lv_obj_t *view(lv_obj_t *parent)
{
    (void)parent;
    /* The sheet's pages cover the app's own chrome: their heads are the only header, as on the Wi-Fi and BLE pages. */
    hb_ui_app_chrome_hide(true);
    /* Q713: the way back is the footer's exit cell on every panel now - the page has no BACK row on either surface,
     * so the declaration names the footer rather than the row it used to draw. */
    hb_ui_declare_back_place("footer");
    s_band = page_new();
    if (s_band) lv_obj_add_event_cb(s_band, band_deleted, LV_EVENT_DELETE, NULL);
    s_gauge = page_new();
    if (s_gauge) lv_obj_add_event_cb(s_gauge, gauge_deleted, LV_EVENT_DELETE, NULL);
    lv_obj_add_flag(s_gauge, LV_OBJ_FLAG_HIDDEN);
    /* The route between the pages. The shell calls this when the ring is on the page's edge object, which is the one
     * place a turn can be decided: a widget never sees the key. */
    hb_app_set_page_turn(subghz_page_turn);
    band_fill();
    gauge_fill();
    lv_obj_add_flag(s_gauge, LV_OBJ_FLAG_HIDDEN);
    /* The harness cannot turn a knob, so the page the turn reaches needs a way to be a frame. HB_SUBGHZ_GAUGE=1 opens
     * on page two, the way HB_UI_KEEP_EDITING opens the group in edit mode: a route a person takes with their hand,
     * and a frame for it, without the page being drawn from a second code path. */
    if (getenv("HB_SUBGHZ_GAUGE")) show(true);
    return s_band;
}

static void stop(void)
{
    if (s_band) { lv_obj_delete(s_band); s_band = NULL; }
    if (s_gauge) { lv_obj_delete(s_gauge); s_gauge = NULL; }
    s_band_focus = NULL;
    s_step_row = NULL;
    hb_ui_declare_back_place("");
}

static const hb_app_t APP = {
    .id = "subghz", .name = "Sub-GHz", .summary = "CC1101 detected; no receive path in this build",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_RF, .icon = "rf", .view = view, .stop = stop,
};

void hb_app_subghz_register(void) { hb_app_register(&APP); }
