#include "hb_caps.h"
#include "hb_log.h"
#include "hb_apps.h"
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include "hb_toolkit.h"
#include "hb_ui.h"
#include "hb_screens.h"
#include "hb_theme.h"
#include <string.h>

/* The card every panel and the action bar are built on, with no title of its own: the action bar is a panel
 * with buttons in it and must not carry the page's title or its counters, and a rule that told the two apart
 * by their height would be a number chosen to make one case work. */
static lv_obj_t *panel_new(lv_obj_t *parent, int h)
{
    /* The height is the panel's own content, not a number the app guessed: a
     * panel asked for 130 px held 108 px of rows and spent the rest as a gap that
     * pushed the note under the fold. The card hugs its rows; the page scrolls if
     * the page is taller than the workspace. */
    lv_obj_t *c = hb_card(parent, lv_pct(100), LV_SIZE_CONTENT, false);
    // A panel asked for 148 px on a 135 px board used to keep its 148 and draw
    // its last line below the panel, off the screen: the page looked finished and
    // had silently dropped a fact. The cap that answered it (max_height 100% of
    // the workspace) then made every short region a body clipped through a row,
    // because the panel could never grow into the lines the activity strip was
    // about to give back. The cap is the page now, not the workspace: the strip
    // yields first (D87) and the workspace grows to hold the panel. A panel taller
    // than the page is caught by the sweep as a clip instead of being cropped
    // here in silence.
    const lv_coord_t dh = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    lv_obj_set_style_max_height(c, (lv_coord_t)(dh - hb_ui_status_height()), 0);
    lv_obj_set_style_pad_all(c, dh < 200 ? 3 : (dh <= 240 ? 6 : 12), 0);
    return c;
}

lv_obj_t *hb_app_panel(lv_obj_t *parent, const char *title, int h)
{
    lv_obj_t *c = panel_new(parent, h);
    /* Compact means the panel spends nothing on itself, and that includes its title: hb_app_body_for() has
     * already decided the page cannot afford one. One page honoured that and eleven drew a title anyway, in
     * the region the record needed - the rule belongs here, where every panel passes, not in twelve views
     * that each have to remember it. */
    if (title && hb_app_body_compact()) title = NULL;
    if (title) hb_label(c, title, HB_C_TXT2, hb_fonts()->f_xs);
    return c;
}

int hb_app_region_h(void) { return hb_ui_app_region(); }

static int s_compact;      /* the last body_for call had to go compact */
static int s_rows_stacked = -1;   /* Q306: the shape this page's rows share, -1 while each row decides */
static void fit_note(const char *fmt, ...);   /* Q284 closed: the body's shortfall is one of the losses it names */
static int s_shortfall;    /* px the record is short of three rows, 0 when it is not */
static int s_band_next;    /* Q13: px the next body_for must leave above the body */
static int s_band_taken;   /* Q13: px the last body_for left, 0 when the page reserved no band */

void hb_app_band_reserve(int h) { s_band_next = h > 0 ? h : 0; }
int hb_app_band_reserved(void) { return s_band_taken; }

/* The band's height, measured from the face it is drawn in and the width the panel's padding leaves, so a narrow
 * panel wraps the sentence and reserves the lines it really takes instead of a number chosen on one board. */
int hb_app_band_h_for(const char *text)
{
    if (!text || !*text) return 0;
    const int dh = (int)lv_display_get_vertical_resolution(NULL);
    const int pad = dh < 200 ? 3 : (dh <= 240 ? 6 : 12);
    const int w = (int)lv_display_get_horizontal_resolution(NULL) - 2 * pad;
    lv_point_t sz = {0, 0};
    lv_txt_get_size(&sz, text, hb_fonts()->f_xs, 0, 2, (lv_coord_t)w, LV_TEXT_FLAG_NONE);
    return (int)sz.y + 4;
}

lv_obj_t *hb_app_band(lv_obj_t *panel, const char *text, uint32_t col)
{
    if (!panel || !text || !*text) return NULL;
    /* The label is left at its own wrapped height on purpose: the font measurement that reserved the band is the
     * planning number, and the panel's content width is narrower than the display, so the sentence can take one more
     * line than the plan said. The page reads the height the band really drew and sizes the body to it, which is what
     * keeps the sentence from overlapping the first row. */
    lv_obj_t *l = hb_label(panel, text, col, hb_fonts()->f_xs);
    if (!l) return NULL;
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    /* hb_label() is a one-line label and carries a one-line height; a wrapped sentence given that height draws its
     * remaining lines outside its own box, over the row below it. The height is content here, and the page reads it. */
    lv_obj_set_height(l, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_bottom(l, 4, 0);
    return l;
}

int hb_app_body_compact(void) { return s_compact; }
/* Q284 closed: the shortfall was computed and read by nothing. It is the number of pixels by which the body is
 * short of the three rows the design says a record gets, so it is the page's own statement that it is
 * showing less than it was built to show. One reader: the record the frame carries, which the sweep holds to
 * it. This said "two readers: the note the page draws (below)" until 2026-12-21, and the note had already been
 * removed - the block below says the note is left to the three losses a person cannot reach - so the top of the
 * file promised a reader that no longer existed. */
int hb_app_short_px(void) { return s_shortfall; }

/* Item 8: the panel's capacity in rows, and how many rows the body actually drew, both from the arithmetic
 * this file already does rather than from a second copy of it. Capacity is the body's height divided by the
 * row height; drawn is the count hb_app_body_fit() reaches before the first row the body cannot hold. The
 * typed number in this file was the three in floor_px: a page was judged against three rows on every panel,
 * including the 135 px one that holds two, and the shortfall was the only thing that said so. These are the
 * two numbers a checker can compare instead, and -1 means this frame built no body, which is a different fact
 * from a body that drew none. */
static int s_rows_max = -1;
static int s_rows_drawn = -1;
static int s_rows_total = -1;
static bool s_rows_paragraph;

int hb_app_rows_max(void) { return s_rows_max; }
int hb_app_rows_drawn(void) { return s_rows_drawn; }
int hb_app_rows_total(void) { return s_rows_total; }
bool hb_app_rows_paragraph(void) { return s_rows_paragraph; }

int hb_app_body_for(int bar_h)
{
    /* The one place that answers "how tall is the body", so ten views do not each
     * keep their own copy of the arithmetic and drift apart.
     *
     * From the region, minus the button bar, the gap above it and the panel's own
     * chrome. When that cannot hold even one row the strip gives its lines back
     * first (D87), because an app squeezed below a row is worse than a shorter
     * activity strip. Then whole lines, rounded up, so text inside the body ends on
     * a line rather than through one; hb_app_body_fit() cuts a row body back to
     * whole rows afterwards. The round-up may not spend room the page does not
     * have: the panel is capped at the workspace height, and a body 5 px too tall
     * is a body whose first row the cap cuts. */
    const int lh = hb_fonts()->f_xs->line_height;
    const int rh = hb_app_row_h();
    const int chrome = hb_app_panel_chrome();
    const int gap = bar_h > 0 ? 16 : 0;
    /* The largest region the page can give, not the region as it stands (D87:
     * the activity strip yields its lines before the app loses a row). Asking for
     * the region as it stood was the defect behind the clipped app page on a
     * 240 px board: the strip held its lines, the view built a panel to fit that
     * small region, and only afterwards did the give-back loop free the strip. The
     * freed pixels went back to the strip and the panel stayed short, with its
     * second row cut off. */
    const int region = hb_ui_app_region_max();
    const int floor_px = 3 * rh;
    int avail = region - bar_h - gap - chrome;
    /* Q13: the band a page reserved comes out of the body before it is rounded to whole rows, so the body still
     * ends on a row boundary and the sentence above it is the part that cannot move. */
    s_band_taken = s_band_next;
    s_band_next = 0;
    avail -= s_band_taken;
    s_compact = 0;
    /* Whole rows, not whole lines: everything this body holds is a row of rh, so a body sized in line
     * boxes of 15 could hold whole rows only by luck, and on the smallest panel that luck cost a row. */
    /* A panel leads with nothing but its own section title, and compact drops that title along with the
     * card's padding - so the compact sum is the region less the bar, and the body gets all of it. The page
     * title and the counters live in the record's own first row on the board that dropped the band, where
     * they scroll with it instead of holding a fixed line at the top of the smallest screen. */
    if ((avail / rh) * rh < floor_px && bar_h > 0) {
        /* Compact: the section header, the gap and the card's chrome all go, because the record is the
         * page. Nothing else is allowed to give. */
        avail = region - bar_h - s_band_taken;
        s_compact = 1;
    }
    int body = (avail / rh) * rh;
    /* One row is the floor, but the floor may not be more than the space there is. This said `if (body < rh) body =
     * rh` and nothing else, so a page with no action bar - where the compact branch above cannot fire, because it
     * asks for bar_h > 0 - and a region shorter than one row got a body one full row tall in a space that could not
     * hold it: taller than its region, cut by the panel's own cap, on the 170 px panels in the matrix. A body that
     * cannot hold a whole row is a body of the space that is left; the row is then cut by the body rather than by
     * the cap, which is the same loss named in the right place. */
    if (body < rh) body = (avail < rh) ? (avail > 0 ? avail : 0) : rh;
    /* The capacity this panel holds, in whole rows. It is the body's own height divided by the row height,
     * so it cannot drift from what the body can draw. */
    s_rows_max = rh > 0 ? body / rh : 0;
    s_shortfall = body < floor_px ? floor_px - body : 0;
    /* A body that cannot hold the record's three rows has lost the same kind of thing a bar that does not fit
     * has: the page is not as designed. The note says how many pixels, because "short" without a number is a
     * claim nobody can check. */
    /* Item 8: the shortfall is the panel's own capacity fact, not a loss, and it no longer draws a note. A body
     * that holds fewer rows than the record's three scrolls (Q397), so the rows past it are reachable and nothing
     * is gone; the note said "BODY 22PX" on sixteen cardputer frames for what this file's own comment calls a
     * design fact. The number stays in the record - it is how far the panel is short of the design, which is what
     * a reader asking "does this panel fit the page" wants - and the note is left to the three losses a person
     * cannot reach: a bar that overflowed, a row source that could not be read, a label that had to be cut. */
    (void)lh;
    return body;
}

int hb_app_panel_chrome(void)
{
    /* What a panel spends before its body starts: padding top and bottom and the
     * title's line box. The panel is capped at the workspace height, so a view that
     * subtracts only the bar and the gap asks for a panel taller than the page and
     * the cap is what cuts the body's last row. */
    const lv_coord_t dh = lv_display_get_vertical_resolution(lv_display_get_default());
    const int pad = dh < 200 ? 3 : (dh <= 240 ? 6 : 12);
    /* Where the band was dropped the panel leads with the page's title and the counters row, and the title
     * is the page's, so it takes the small line box and the counters take the extra-small one: the same two
     * line boxes hb_app_body_h reserves and the same two the labels are placed by. Counting one line here
     * gave the body 20 px the page did not have, and the rows ran into the activity strip. */
    if (hb_ui_header_in_box())
        return pad * 2 + hb_fonts()->f_sm->line_height + 2 + hb_fonts()->f_xs->line_height + 2;
    return pad * 2 + hb_fonts()->f_xs->line_height + 2;
}


/* The width a row inside the last body really gets. A row is a percentage of its
 * body and the body a percentage of its panel, so the number is only knowable once
 * the panel has been laid out; before that the row measured itself against the
 * display and thought it had 30 px more than it does, which is the difference
 * between "State MONITORING" fitting on one line and not. */
/* The lowest bottom any body reached in this frame, -1 until one is built. The panel around a body is
 * capped at the workspace height, so a body too tall for the page overflows inside the panel and the panel's
 * own bottom still looks right - the body is the thing that runs past the content region. */
static int32_t s_body_bottom = -1;
static lv_coord_t s_body_w;

static void body_key_cb(lv_event_t *e);

lv_obj_t *hb_app_body_h(lv_obj_t *panel, int h)
{
    /* A body sized from the region rather than from a number guessed on one board.
     * It starts below the panel's title, which is the title's own line box, and it
     * scrolls: a list longer than the region is readable rather than clipped. */
    lv_obj_t *b = lv_obj_create(panel);
    lv_obj_remove_style_all(b);
    lv_obj_set_width(b, lv_pct(100));
    if (h < hb_fonts()->f_xs->line_height) h = hb_fonts()->f_xs->line_height;
    lv_obj_set_height(b, (lv_coord_t)h);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(b, LV_DIR_VER);
    /* Q704: every page's body is born here, so the press that must not do nothing is installed here rather than at
     * the one place a body becomes focusable or the one place it is measured: a page whose content fits needs the
     * same behaviour, and a page that is re-fitted must not end up with two handlers or none. */
    lv_obj_add_event_cb(b, body_key_cb, LV_EVENT_KEY, NULL);
    lv_obj_set_scrollbar_mode(b, LV_SCROLLBAR_MODE_AUTO);
    /* The bar is styled and given a column here, where every page's body is born, and not on the page that
     * happens to overflow. AUTO with no LV_PART_SCROLLBAR style draws nothing a person can see on this theme,
     * and a full-width child draws over the bar's strip afterwards: the body's own pass paints the bar and its
     * rows paint on top of it. Eleven frames across five panels scrolled with no sign that they did, and four
     * still did after the style alone - the bar was drawn and then covered. Reserving the strip is the honest
     * fix: a bar takes room, and a page cannot be born without the room it needs.
     *
     * A bar is as wide as the panel's rows can pay for, and the payment is measured: reserving 4 px at birth
     * refused 12 frames and 6 px refused 18, every one a row label that no longer fitted on the 160 px boards,
     * and 2 px refused none. So the app pages draw two and the settings page, the capability list and the
     * workspace keep four - their rows are narrower and can pay. One rule, two answers. The width is not to be
     * bought by shortening a label or dropping a font size. */
    lv_obj_set_style_width(b, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(b, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(b, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(b, 0, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(b, 2, 0);
    // The panel is content-sized, and an aligned child does not contribute to a
    // parent's content size, so the panel has to be told its height: the title's
    // line box plus the body, with the panel's own padding counted in. Left to
    // itself the panel collapsed to the title and clipped the body away.
    int32_t pad_t = (int32_t)lv_obj_get_style_pad_top(panel, 0);
    int32_t pad_b = (int32_t)lv_obj_get_style_pad_bottom(panel, 0);
    /* A compact panel has no header row, so it must not reserve one: reserving it pushed the action bar
     * off the page on the boards where compact is needed, which is the same defect in the other
     * direction. The title is the panel's first child when it has one. */
    /* Every label the panel leads with is a line the body sits below, and each one's own line box is the
     * line it takes: the panel now leads with the page's title and the counters row where the band was
     * dropped, and reserving one line for two labels drew the body over the second of them. */
    int32_t title = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(panel); i++) {
        lv_obj_t *k = lv_obj_get_child(panel, (int32_t)i);
        if (!k || !lv_obj_check_type(k, &lv_label_class)) break;
        /* A label's own drawn height, not its font's one line: the band above the body is a wrapped sentence of
         * three or four lines, and reserving one line for it drew the body over the sentence (measured on t-deck,
         * body at y=18 under a 52 px band). Before layout the height is 0, and then the line box is the answer. */
        const lv_coord_t kh = lv_obj_get_height(k);
        title += (kh > 0 ? (int32_t)kh : (int32_t)lv_obj_get_style_text_font(k, 0)->line_height) + 2;
    }
    const bool has_title = title > 0;
    /* A compact panel spends nothing on itself: its padding goes with its header, because the two of
     * them together are what pushed the action bar off the page on the boards where compact is needed. */
    if (!has_title) {
        lv_obj_set_style_pad_top(panel, 0, 0);
        lv_obj_set_style_pad_bottom(panel, 0, 0);
        /* The height below is computed from these, so they have to be the padding the panel keeps: read
         * before zeroing, they made a compact panel 6 px taller than its content on the cardputer and
         * 24 px on the 170x320 boards - a whole row spent on nothing where the shortage was worst. */
        pad_t = 0;
        pad_b = 0;
    }
    lv_obj_set_height(panel, (lv_coord_t)(pad_t + title + h + pad_b));
    lv_obj_align(b, LV_ALIGN_TOP_LEFT, 0, (lv_coord_t)title);
    lv_obj_update_layout(panel);
    {
        lv_area_t ba;
        lv_obj_get_coords(b, &ba);
        if (ba.y2 > s_body_bottom) s_body_bottom = ba.y2;
    }
    const lv_coord_t w = lv_obj_get_content_width(b);
    if (w > 0) s_body_w = w;
    return b;
}

int hb_app_body_bottom(void) { return (int)s_body_bottom; }

void hb_app_body_bottom_reset(void) { s_body_bottom = -1; }

int hb_app_row_h(void)
{
    /* The height of a one-line row, from the same numbers hb_app_row builds it
     * with. A body shorter than a row clips the row it exists to hold. */
    lv_coord_t rh = (lv_coord_t)(hb_fonts()->f_sm->line_height + 6);
    if (rh > 26) rh = 26;
    return (int)rh;
}

static lv_obj_t *s_bar;   /* Item 10: the action bar of the page being built, for the record's cell list */

/* The bar belongs to the build that made it and to nothing else. It was a static pointer with no owner, so a page
 * that builds no bar (the IR and Sub-GHz pages) was joined with the bar of the page before it - freed memory - and
 * the press that opened it crashed. The pointer is cleared when a page build begins and consumed when the page's
 * actions are joined, so it can only ever name a bar built in this build. */
void hb_app_page_bar_forget(void)
{
    s_bar = NULL;
}

lv_obj_t *hb_app_bar(lv_obj_t *parent)
{
    /* A row of buttons is not a line of text: it does not shrink, so a fourth
     * button on a 170 px board used to hang off the right edge of the frame with
     * no way to reach it. The bar wraps instead, and the view measures how tall it
     * ended up before it sizes the body above it. */
    lv_obj_t *b = panel_new(parent, 44);
    lv_obj_set_width(b, lv_pct(100));
    /* One line, never wrapped. This was LV_SIZE_CONTENT with ROW_WRAP: four text buttons measured 79 px
     * on the cardputer and 173 px on the 170x320 boards - taller than the panel - and the record below it
     * was left one row. The bar-sized button (hb_button_sm) is what makes one line possible; a fixed
     * height here would only hang the other apps' wider buttons off the panel edge instead. */
    lv_obj_set_height(b, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_column(b, 2, 0);
    /* The bar spends nothing above or below its buttons: its padding was the last 6 px that pushed the
     * record's third row off the smallest panel. */
    lv_obj_set_style_pad_top(b, 0, 0);
    lv_obj_set_style_pad_bottom(b, 0, 0);
    lv_obj_set_style_pad_ver(b, 0, 0);
    lv_obj_set_style_pad_row(b, 0, 0);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    /* Item 10: the bar is the one container every page's actions live in, and until now nothing could say what
     * was in it. "Back is the last cell" is a claim about the cells in their order, so the record has to be able
     * to read them. Kept as a pointer rather than copied: the labels are the bar's own. */
    s_bar = b;
    return b;
}

int hb_app_bar_cell_count(void)
{
    if (!s_bar) return 0;
    return (int)lv_obj_get_child_count(s_bar);
}

const char *hb_app_bar_cell(int i)
{
    if (!s_bar) return "";
    lv_obj_t *c = lv_obj_get_child(s_bar, (uint32_t)i);
    if (!c) return "";
    /* A cell is a box with one label in it; the label carries the word a person reads. */
    if (lv_obj_get_child_count(c) > 0) {
        lv_obj_t *l = lv_obj_get_child(c, 0);
        if (lv_obj_check_type(l, &lv_label_class)) return lv_label_get_text(l);
    }
    return "";
}

static int s_bar_overflow;
static int s_hidden_px;   /* Q286 closed/Q397: how much of the body's content is below the fold. A measurement. */
/* Q599: which surface produced that number, from a closed set of three, so a frame says what it measured instead of a
 * reader inferring it from box coordinates. The three are not three shades of one thing:
 *   panel       - the panel's bottom edge is the tighter box and a panel does not scroll, so anything past it is gone;
 *   body        - the body is the tighter box and it does not scroll, so the same rule as a panel;
 *   body-scroll - the body is the tighter box and it scrolls, so the content is reachable and is not a defect - but it
 *                 has to be NAMED, in host/tests/scroll_pages.txt, because silence for a scrolling page is
 *                 indistinguishable from a page that lost its last row. */
static const char *s_hidden_surface = "body";
static lv_obj_t *s_body;   /* Q397: the body whose drawn offset the record must report, not the measurement */
static int s_label_overflow;
int hb_app_label_overflow(void) { return s_label_overflow; }

int hb_app_bar_overflow(void) { return s_bar_overflow; }

/* Q262: the glass state for what did not fit.
 *
 * Four conditions used to be a print: a body with fewer rows than the record needs, an action bar wider
 * than its row, a row label wider than its cell, and the row-source table full. Three were compiled out of
 * the device image and the fourth was a log line, so on the device nobody could learn that a page had lost
 * something. This is the one consumer: a note, set while the page is built and drawn in the chip that
 * carries the page's claim - the same place the page says what it is and whether to trust it, because
 * "this page is not as designed" belongs beside those two facts.
 *
 * It is not a print with a colour. A warning that is on every page is a warning nobody reads, so each
 * condition fires it only when something was actually lost and cannot be reached by scrolling: a bar whose
 * buttons do not fit, a label cut in its cell, a row whose source could not be recorded. The note names what was
 * lost; the strip it is drawn on is the surface every page carries (Q286 closed).
 */
#define HB_FIT_NOTE_MAX 40
static char s_fit_note[HB_FIT_NOTE_MAX];
static size_t s_fit_base;      /* length before the "+n" counter, which is rewritten in place */
static int s_fit_more;

/* Q613 closed: the page turn, at the level above the body. A body with nothing left hands the press to the ring; the ring on
 * the page's last object hands it to the page; the page on its last page refuses. One rule at three levels, decided in
 * the one place the body's own handoff is decided. The hook is cleared by the same reset that clears the body, so a page
 * that does not set it cannot inherit the last page's. */
static bool (*s_page_turn)(int dir);

void hb_app_set_page_turn(bool (*fn)(int dir)) { s_page_turn = fn; }
bool hb_app_page_turn(int dir)
{
    if (s_page_turn) return s_page_turn(dir);
    /* The launcher is not an app page and it pages: four cards a page, and a turn on the
     * last card is the turn. The check is the page's own name, so an app page that has no
     * turn of its own still refuses rather than paging the menu underneath it. */
    const char *cur = hb_ui_current_app();
    if (cur && cur[0] && !strcmp(cur, "home")) return hb_screen_home_turn(dir) != 0;
    return false;
}

void hb_app_fit_reset(void)
{
    s_fit_note[0] = 0;
    s_fit_base = 0;
    s_fit_more = 0;
    s_bar_overflow = 0;
    s_label_overflow = 0;
    s_hidden_px = 0;
    s_body = NULL;
    s_page_turn = NULL;
    s_rows_stacked = -1;   /* Q306: the next page's rows decide their own shape unless it asks */
#ifdef HB_HOST_BUILD
    /* Harness fixture, labelled as one: draw the note with this text so a frame can prove the state fits the
     * card. No page in the tree over-fills its body today, so the natural state has no frame of its own yet;
     * a frame from this says the state draws and fits, and says nothing about how often a person sees it. */
    const char *force = getenv("HB_FIT_FORCE");
    if (force && force[0]) {
        snprintf(s_fit_note, sizeof(s_fit_note), "%s", force);
        s_fit_base = strlen(s_fit_note);
    }
#endif
}

const char *hb_app_fit_note(void) { return s_fit_note; }

/* Q397: two numbers, and they are not the same number.
 *
 * hb_app_scroll_px() is the offset the body is actually drawn at, read from the body itself at frame time. It
 * was s_scroll_px, the measured amount the page would have to scroll, which meant the record could say 40 while
 * the frame showed the top of the page - a record claiming a scroll that did not happen.
 *
 * hb_app_hidden_px() is that measurement, under its own name: how much of the page's content sits below the
 * fold. A number that says "this page needs 266 px it does not have" belongs in the sweep. */
/* Q616: the record's pointer to the body must not outlive the body. The harness asked the frame for its body, the
 * scene changed the page, the old container was freed, and the pointer went on naming freed memory - eight scenes died
 * on signal 11 under the driven probe, which is a probe that cannot report a verdict on the pages it crashes on. The
 * pointer is cleared by the object's own delete, so no caller has to remember, and the getter checks the object is still
 * alive for the window between a delete and the callback. */
static void body_deleted_cb(lv_event_t *e)
{
    if (lv_event_get_target(e) == s_body) s_body = NULL;
}

static void track_body(lv_obj_t *o)
{
    if (!o || o == s_body) return;
    s_body = o;
    lv_obj_add_event_cb(o, body_deleted_cb, LV_EVENT_DELETE, NULL);
}

int hb_app_scroll_px(void) { return (s_body && lv_obj_is_valid(s_body)) ? (int)lv_obj_get_scroll_y(s_body) : 0; }
#ifdef HB_HOST_BUILD
/* Q397: the body this page was fitted into, for the frame harness by name. A search for "the region
 * with the most overflow" finds a page section in one frame and the body in another; the harness
 * needs the body it is a frame of, not the one that happens to overflow most. */
lv_obj_t *hb_app_body_last(void) { return (s_body && lv_obj_is_valid(s_body)) ? s_body : NULL; }
#endif
int hb_app_hidden_px(void) { return s_hidden_px; }
const char *hb_app_hidden_surface(void) { return s_hidden_surface; }

/* Q303 closed: a page that draws a fraction of a list and says nothing reads as a complete list - the file browser
 * showed 14 of 25 rows, the terminal 6 of 160, defense 3 of up to 8, and not one of them said so. One wording,
 * one helper, so the four pages cannot drift apart. The count comes from the walk that drew the rows; a second
 * walk of a directory is a second answer, and two answers can disagree. */
const char *hb_app_list_more_str(char *buf, size_t n, const char *subject, int shown, int total)
{
    if (!buf || n == 0) return "";
    buf[0] = '\0';
    if (total <= shown) return buf;   /* nothing was left out: say nothing, not "14 of 14" */
    snprintf(buf, n, "%s: %d of %d shown", subject && subject[0] ? subject : "list", shown, total);
    return buf;
}

/* Q305 review: a count row has to say what it counts, and only the page's own list may sit at the top of the
 * page. The first version moved every row to index 0, so a nested folder's "14 of 20 shown" took the top slot
 * on a page whose own listing was three entries, and defense's two lists put the SSID count above the BSS rows.
 * A row is now drawn where the list it counts ends, with a subject on its left, so position and wording both
 * name the list; only more_row(..., top) - called once, by the page that owns the whole body - moves it. */
static void more_row(lv_obj_t *body, const char *subject, int shown, int total, bool top)
{
    char b[48], val[40];
    if (!hb_app_list_more_str(b, sizeof b, subject, shown, total)[0]) return;
    snprintf(val, sizeof val, "%d of %d shown", shown, total);
    hb_app_row(body, subject && subject[0] ? subject : "list", val, HB_C_WARN);
    if (top) {
        lv_obj_t *row = lv_obj_get_child(body, -1);
        if (row) lv_obj_move_to_index(row, 0);
    }
}

void hb_app_list_more(lv_obj_t *body, const char *subject, int shown, int total)
{
    more_row(body, subject, shown, total, false);
}

static void fit_note(const char *fmt, ...)
{
    if (s_fit_note[0]) {
        s_fit_more++;
        snprintf(s_fit_note + s_fit_base, sizeof(s_fit_note) - s_fit_base, " +%d", s_fit_more);
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_fit_note, sizeof(s_fit_note), fmt, ap);
    va_end(ap);
    s_fit_base = strlen(s_fit_note);
}

void hb_app_bar_check(lv_obj_t *bar)
{
    /* The bar is one line by arithmetic, not by luck: this measures what the buttons actually need
     * against what the bar actually has, and a bar that does not fit is a render failure rather than a
     * second line that silently takes a row from the record. */
    lv_obj_update_layout(bar);
    const int32_t avail = lv_obj_get_content_width(bar);
    const uint32_t n = lv_obj_get_child_count(bar);
    int32_t used = 0;
    for (uint32_t i = 0; i < n; i++) used += lv_obj_get_width(lv_obj_get_child(bar, (int32_t)i));
    if (n > 1) used += (int32_t)(n - 1) * (int32_t)lv_obj_get_style_pad_column(bar, 0);
    s_bar_overflow = used > avail ? (int)(used - avail) : 0;
    if (s_bar_overflow) {
        fit_note("BAR %dPX", s_bar_overflow);
    }
}

/* Q397: a scroll offset is arbitrary, so a body scrolled by hand stops wherever the finger left it -
 * usually partway through a line. Rows are cut at whole-row boundaries by the fit below, but a
 * paragraph is not a row: its lines are the boundary, and a line cut through its glyphs at the top
 * edge reads as a rendering fault rather than as "there is more above". This settles the offset onto
 * the topmost child's own line box when that child is a label. */
/* The label the top edge cuts through, if any: it can sit inside a card rather than be the body's
 * own first child, so the walk goes down. */
static lv_obj_t *straddling_label(lv_obj_t *o, int32_t top)
{
    const uint32_t n = lv_obj_get_child_count(o);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(o, (int32_t)i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        if (lv_obj_check_type(c, &lv_label_class) && a.y1 < top && a.y2 > top) return c;
        lv_obj_t *r = straddling_label(c, top);
        if (r != NULL) return r;
    }
    return NULL;
}

void hb_app_body_snap(lv_obj_t *body)
{
    if (body == NULL) return;
    lv_obj_update_layout(body);
    if (lv_obj_get_scroll_y(body) <= 0) return;
    lv_area_t b;
    lv_obj_get_coords(body, &b);
    const int32_t top = b.y1 + (int32_t)lv_obj_get_style_pad_top(body, 0);
    lv_obj_t *cut_label = straddling_label(body, top);
    if (cut_label == NULL) return;
    const int32_t lh = hb_fonts()->f_xs->line_height;
    if (lh <= 1) return;
    lv_area_t a;
    lv_obj_get_coords(cut_label, &a);
    const int32_t cut = top - a.y1;
    if (cut <= 0) return;
    /* Q617: a row body snaps to a ROW, not to a line. The line rule was written for a paragraph, where a body that
     * ends inside a line of it reads as a defect. A list of rows is the other case: the rows are 22 px and a line box
     * is 15, so scrolling back by `cut % lh` left the body 2 px into the row above - the row was still sliced, and
     * every press that scrolled 11 px was pulled back to 2. The fixture's first press moved 2 px of the 22 its
     * content had, which is how this was found. A row body snaps forward instead, to the next row boundary, so the
     * press lands on a whole row and the body is never part-way through one. */
    if (lv_obj_get_child_count(body) > 0 &&
        !lv_obj_check_type(lv_obj_get_child(body, 0), &lv_label_class)) {
        /* The row, not the label inside it: a label is one line of the row's two, and snapping by its height left the
         * body 18 px into a 22 px row - a press that lands part-way through the thing it exists to show whole. */
        lv_obj_t *row = lv_obj_get_parent(cut_label);
        int32_t rh = row ? (int32_t)lv_obj_get_height(row) : 0;
        if (rh <= 0) rh = (int32_t)lv_obj_get_height(cut_label);
        int32_t fwd = rh - cut;
        /* And never past the end: the scroll call does not clamp, so a snap that overshoots leaves the body 2 px into
         * the row below its content and the next press finds "nothing left" on a page that is not at its end. */
        const int32_t left = (int32_t)lv_obj_get_scroll_bottom(body);
        if (left > 0 && fwd > left) fwd = left;
        if (fwd > 0) lv_obj_scroll_by(body, 0, -fwd, LV_ANIM_OFF);
    }
    else {
        /* Scrolling back by the part-line shows that line whole, and never more than one line. */
        lv_obj_scroll_by(body, 0, cut % lh, LV_ANIM_OFF);
    }
    lv_obj_update_layout(body);
}

static void body_scroll_end(lv_event_t *e)
{
    hb_app_body_snap((lv_obj_t *)lv_event_get_target(e));
}

/* Q450 closed: the panel a fit last added bottom padding to, and how much, so a second fit on the same panel
 * can take it back before adding its own. One page is fitted at a time, so one pair is enough. The hook
 * clears the pair when that panel is deleted: a rebuilt page must not inherit the padding a panel before
 * it was given, and a freed object's address is not evidence that the panel is the same one. */
static lv_obj_t *s_padded_panel;
static int32_t s_padded_px;

static void padded_panel_deleted(lv_event_t *e)
{
    if ((lv_obj_t *)lv_event_get_target(e) == s_padded_panel) {
        s_padded_panel = NULL;
        s_padded_px = 0;
    }
}

/* Q599: the box that actually clips a page, and its name. The body was granted `limit` px, and the panel around it
 * can be shorter than that - a page that sizes its own panel did exactly that, and its frame recorded hidden 0 while
 * its last two children sat past the panel's bottom edge. So the box that matters is the smaller of the two, and the
 * record says which one it was. Two callers now: the row path below, and the paragraph path, which returned before
 * this was ever asked - which is why the caveat page, whose whole body is one note, recorded hidden 0 while four lines
 * of its note sat below the fold. */
static int32_t clip_avail(int32_t limit)
{
    int32_t avail = limit;
    const char *surface = "body";
    lv_obj_t *panel = lv_obj_get_parent(s_body);
    if (panel) {
        lv_area_t pb, bb;
        lv_obj_get_coords(panel, &pb);
        lv_obj_get_coords(s_body, &bb);
        const int32_t room = pb.y2 - bb.y1 + 1;
        if (room > 0 && room < avail) { avail = room; surface = "panel"; }
    }
    /* The action bar's strip. A body that runs under the bar is clipped by the bar, and the strip is not a surface a
     * person can reach: scrolling inside the body does not bring the text out from under it. So the bar is measured
     * like the panel - and when it is the tighter box the surface stays "body", because a body that cannot show its
     * content is a defect whether or not it scrolls. On the frames of this commit the bar sits below the panel on all
     * five boards and this branch does not fire; it is measured rather than assumed for the page that sizes its own
     * panel, which is the shape Q599 found. */
    if (s_bar && lv_obj_is_valid(s_bar)) {
        lv_area_t rb, bb;
        lv_obj_get_coords(s_bar, &rb);
        lv_obj_get_coords(s_body, &bb);
        const int32_t room = rb.y1 - bb.y1;
        if (room > 0 && room < avail) { avail = room; surface = "body"; }
    }
    /* Only a body that is itself the tighter box earns the scroll name: the content is reachable by scrolling the
     * surface that clips it, which is the one case where a hidden count is a fact rather than a loss. */
    if (!strcmp(surface, "body") && avail == limit && lv_obj_has_flag(s_body, LV_OBJ_FLAG_SCROLLABLE) &&
        (lv_obj_get_scroll_dir(s_body) & LV_DIR_VER)) {
        surface = "body-scroll";
    }
    s_hidden_surface = surface;
    return avail;
}

/* The children of a column, summed against the box that clips them. One instrument, two callers: the app body's fit
 * below, and any page that is a scrolling column but not an app body - Q611 found the capability register drawing 367 px
 * of content in a 135 px frame while the record said hidden 0, because this arithmetic lived inside the app body's fit
 * and nowhere else. */
static void measure_column(lv_obj_t *body, int32_t limit, int32_t gap,
                           int32_t *out_total, int32_t *out_sum, uint32_t *out_vis, uint32_t *out_fit)
{
    int32_t sum = 0, total = 0;
    const uint32_t n = lv_obj_get_child_count(body);
    uint32_t vis = 0, fit = 0;
    bool cut = false;
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(body, i);
        if (lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        vis++;
        const int32_t h = (int32_t)lv_obj_get_height(c) + gap;
        total += h;
        /* The cut is at the first child the body cannot hold: everything after it is below it, so it does
         * not fit either. Counting the ones that would fit below a cut would size the body past the row it
         * stopped at, which is how a paragraph and the rows under it came out 16 px tall. */
        if (cut) continue;
        if (sum + h > limit) { cut = true; continue; }
        sum += h;
        fit++;
    }
    *out_total = total;
    *out_sum = sum;
    *out_vis = vis;
    *out_fit = fit;
}

/* Q611: a page that is not an app body still has to report what it hides. This measures a column against the box that
 * clips it and writes the same two fields the app body's fit writes, so a frame from the capability register carries a
 * number instead of a reach=scroll claim nothing can test. It does not resize anything: the page owns its own layout,
 * and this only says how much of it is below the fold and which box cut it. */
/* Q614: a page whose content is below the fold is reachable when its own body is the thing the input moves. The body
 * joins the group as one object, carries LV_OBJ_FLAG_SCROLL_WITH_ARROW so a key or a detent can scroll it, and takes the
 * focus when it is the page's first thing to read. It is not a row: no ring lands on a readout (rule 21), and a row a
 * page can act on keeps its own ring, because there the ring is true.
 *
 * The handoff is the input layer's (hb_input_indev.c, scroll_focused): while the body can still scroll, the press
 * scrolls it; once it cannot, the press moves the focus as it always has, so a page can be read to the bottom and then
 * stepped onto the row under it. Nothing is ever trapped inside a body. */
static void page_actions_join(lv_obj_t *body);
static bool forward_to_action(lv_obj_t *from);

/* The page's actions join after its rows, once, from the bar this build made. The pointer is consumed: a page that
 * builds no bar joins nothing, which is the truth about it. */
static void page_actions_join(lv_obj_t *body)
{
    lv_obj_t *bar = s_bar;
    s_bar = NULL;
    if (!bar) return;
    if (!lv_obj_is_valid(bar)) return;
    hb_actions_join_group(bar);
    /* The convention, taken from the NFC page: a page opens with the ring on its first action, not on its body. A page
     * that opens on the body asks a person to press something that does nothing yet, and on a rotary board that press
     * is the one the toolkit swallows. The body is still the page's first row for reading and a turn reaches it. */
    lv_group_t *g = hb_ui_group();
    if (g && body && lv_group_get_focused(g) == body) forward_to_action(body);
}

/* Q704: a press on the body is not a silent no-op. The body keeps the ring on open, because a page should read from
 * its top, but a page whose first press does nothing is a page that feels broken before anything has been learned -
 * the owner's own report of a device with no way out of Wi-Fi but a reset is that feeling with a whole evening behind
 * it. So the body takes ENTER and hands the ring to the page's first action: the first clickable member after it that
 * is not the exit, else the first clickable member before it, else the exit itself. The page still reads from the top,
 * and the first press puts a person on something that acts.
 *
 * One handler, on the body, not one per page: every app page builds its body through here, so a page cannot be the
 * one that forgot. */
/* The handoff itself, from whatever object is holding the ring to the page's first action. Two callers reach it and
 * they must not be two rules: the keypad's KEY event (body_key_cb, below) and the rotary board's press edge
 * (hb_app_forward_press, called from the input layer). */
static bool forward_to_action(lv_obj_t *from)
{
    lv_group_t *g = hb_ui_group();
    if (g == NULL || from == NULL) return false;
    const uint32_t n = lv_group_get_obj_count(g);
    uint32_t at = n;
    for (uint32_t i = 0; i < n; i++)
        if (lv_group_get_obj_by_index(g, i) == from) { at = i; break; }
    if (at == n) return false;
    lv_obj_t *pick = NULL;
    lv_obj_t *first_before = NULL;
    for (uint32_t k = 1; k <= n; k++) {
        const uint32_t i = (at + k) % n;
        lv_obj_t *o = lv_group_get_obj_by_index(g, i);
        if (o == NULL || o == from) continue;
        if (!lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE)) continue;
        if (o == hb_ui_back_object()) { if (pick == NULL) pick = o; continue; }
        if (i > at) { pick = o; break; }           /* the first action after the body */
        if (first_before == NULL) first_before = o; /* the page's rows before it, if it has none after */
    }
    if (pick == NULL) pick = first_before;
    if (pick == NULL) return false;
    lv_group_focus_obj(pick);
    return true;
}

static void body_key_cb(lv_event_t *e)
{
    if (lv_event_get_key(e) != LV_KEY_ENTER) return;
    (void)forward_to_action(lv_event_get_target(e));
}

/* Q705: the same handoff, asked from the input layer, for the board the KEY event never reaches.
 *
 * lv_indev.c's encoder press path (the LV_KEY_ENTER branch, lv_indev.c:908-917) asks whether the focused object is
 * editable or scrollable and, when it is and the group is not editing, sends NO event at all - not PRESSED, not KEY,
 * not CLICKED. An app page's body is scrollable by construction, because it is the thing that scrolls, so on a rotary
 * board the ring resting on the body at open meant the first press on every app page was swallowed inside the toolkit
 * before any of our code ran. Q704's handler could not reach it: it listens for the KEY event that is never sent.
 *
 * So the press is answered here, on its own edge, with the rule Q704 gave the keypad: the ring leaves the body and
 * lands on the page's first action. Same function, so a rotary board and a keypad board cannot drift apart. */
bool hb_app_forward_press(void)
{
    lv_group_t *g = hb_ui_group();
    lv_obj_t *f = g ? lv_group_get_focused(g) : NULL;
    /* Q724's instrument: one line every time the page-level press runs, naming the page, the object the ring was on
     * and what it handed to. A hold that opens a tile should never produce this line; a press that falls through the
     * toolkit should always produce it. Printed unconditionally because it fires once per press, not once per frame,
     * and a flag nobody turns on is a flag that reads as silence. */
#ifdef QAREEN_SIM_TRACE
    fprintf(stderr, "pagepress|page=%s|focus=%s\n",
            hb_ui_current_app()[0] ? hb_ui_current_app() : "(launcher)",
            f && hb_tile_label(f) ? hb_tile_label(f) : "(none)");
#endif
    if (forward_to_action(f)) return true;
    /* Q715: nothing on the page took the press. A page that has no clickable member still answers it - the terminal
     * does, with the commands list - so a press is never silent (Q706) and never needs a row drawn only to be pressed. */
    const hb_app_t *a = hb_app_find(hb_ui_current_app());
    if (a && a->press) return a->press();
    return false;
}

static void body_make_reachable(lv_obj_t *body)
{
    if (!body) return;
    if (s_hidden_px <= 0 && lv_obj_get_scroll_bottom(body) <= 0) return;
    if (!lv_obj_has_flag(body, LV_OBJ_FLAG_SCROLLABLE)) return;
    if (!(lv_obj_get_scroll_dir(body) & LV_DIR_VER)) return;
    /* The container is a stop of its own only when it holds nothing the ring can land on. A body full of rows is walked
     * row by row; a body that is one paragraph is walked as itself. Giving both the ring put the focus on the container
     * and the rows became unreachable: on the cardputer's settings page the ring nudged the body 0, 26, 48 and then left
     * it, with 787 px of content still below the fold. */
    bool focusable_child = false;
    for (uint32_t i = 0; i < lv_obj_get_child_count(body); i++) {
        lv_obj_t *c = lv_obj_get_child(body, (int32_t)i);
        if (c && !lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN) && lv_obj_has_flag(c, LV_OBJ_FLAG_CLICKABLE)) {
            focusable_child = true;
            break;
        }
    }
    if (!focusable_child) {
        lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLL_WITH_ARROW);
        lv_group_t *g = hb_ui_group();
        if (g && lv_obj_get_group(body) == NULL) lv_group_add_obj(g, body);
        if (g) lv_group_focus_obj(body);
    }
    /* A body joins the group in more than one place - the fit, a re-fit and the claim - and every one of them is a
     * moment the page's actions must end up after it. The order is asked for again here rather than assumed to have
     * survived the last one. */
    page_actions_join(body);
}

/* Q617: one function, one moment, one answer, for the two facts the record makes about a body: how many pixels of its
 * content sit below the box that clips it, and which surface that box is.
 *
 * They used to be taken at two different points in the page's build - the count against the height the body was GRANTED,
 * the surface from the flag the fit had added by then - and the fit then cut the body back to its last whole row, so the
 * count described a height the body never kept while the surface described a body that no longer existed. Each was right
 * where it was taken and the pair was wrong. Six pages on the t-display-s3 read hidden 490, 75, 161, 950, 239 and 22
 * while every one of them filed itself as an unscrollable page.
 *
 * So both are taken here, from the finished object, after the layout settles: if the body scrolls, its own scroll extent
 * is the answer and the surface is the scroll; if it does not, the children's bottom edge against the tighter of the
 * body's box and its panel's is the answer and the surface is the box that clips. The caller does not choose.
 */
static int hb_app_body_below_px(lv_obj_t *body)
{
    if (!body) return 0;
    lv_obj_update_layout(body);
    const bool scrolls = lv_obj_has_flag(body, LV_OBJ_FLAG_SCROLLABLE) &&
                         (lv_obj_get_scroll_dir(body) & LV_DIR_VER) != 0;
    if (scrolls) {
        const int32_t below = lv_obj_get_scroll_bottom(body);
        s_hidden_surface = below > 0 ? "body-scroll" : "none";
        return below > 0 ? (int)below : 0;
    }
    int32_t lowest = 0;
    const uint32_t n = lv_obj_get_child_count(body);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(body, i);
        if (!c || lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
        lv_area_t a;
        lv_obj_get_coords(c, &a);
        if (a.y2 > lowest) lowest = a.y2;
    }
    lv_area_t b;
    lv_obj_get_coords(body, &b);
    int32_t box = b.y2;
    /* Q599: the panel can be the tighter box, and a page that sizes its own panel is exactly that case. */
    lv_obj_t *panel = lv_obj_get_parent(body);
    if (panel) {
        lv_area_t pa;
        lv_obj_get_coords(panel, &pa);
        if (pa.y2 < box) box = pa.y2;
    }
    const int32_t below = lowest - box;
    s_hidden_surface = below > 0 ? "body" : "none";
    return below > 0 ? (int)below : 0;
}

static void measure_overflow(lv_obj_t *container, bool reach)
{
    if (!container) return;
    track_body(container);
    lv_obj_update_layout(container);
    const int32_t limit = lv_obj_get_height(container);
    const int32_t gap = (int32_t)lv_obj_get_style_pad_row(container, 0);
    int32_t total = 0, sum = 0;
    uint32_t vis = 0, fit = 0;
    measure_column(container, limit, gap, &total, &sum, &vis, &fit);
    /* A paragraph page is one label taller than its box: the same rule the app body's fit applies.
     * Q608 closed: a note was measured as nothing because this arithmetic never ran. */
    if (lv_obj_get_child_count(container) > 0) {
        lv_obj_t *first = lv_obj_get_child(container, 0);
        if (first && !lv_obj_has_flag(first, LV_OBJ_FLAG_HIDDEN) && (int32_t)lv_obj_get_height(first) > limit) {
            total = (int32_t)lv_obj_get_height(first);
            s_rows_paragraph = true;
        }
    }
    /* Q617: the count and the surface come from the finished container, not from this arithmetic. */
    s_hidden_px = hb_app_body_below_px(container);
    s_rows_drawn = (int)fit;
    s_rows_total = (int)vis;
    if (!reach) return;
    body_make_reachable(container);
    page_actions_join(container);
}

void hb_app_measure_overflow(lv_obj_t *container) { measure_overflow(container, true); }

/* Q614: the page's body is the thing a press scrolls, so it has to be the focused object once the page is built. A page
 * builds its header, its body and its bar in an order of its own choosing, and one of them can take the focus after the
 * body's fit has already asked for it - on the t-embed the header's back control won it and the press moved the focus
 * instead of the page. The shell asks this once the view has returned, which is the last moment anything on the page
 * moves, so the body's claim is the one that stands. */
void hb_app_body_claim_focus(void)
{
    lv_group_t *g = hb_ui_group();
    if (!g || !s_body || !lv_obj_is_valid(s_body)) return;
    /* The body's extents are read here, so the layout they are read from has to be the current one: a claim that ran
     * against a body nobody had laid out yet read zero below the fold and left the focus on the header, and the same
     * frame read 271 px on the next run. A measurement taken without settling the thing measured is a coin toss. */
    lv_obj_update_layout(s_body);
    /* The question is asked of the body now, not of the number the fit recorded earlier: a page whose body was fitted
     * before its panel had a height recorded nothing below the fold, and the same body measures 271 px below it once the
     * layout settles. The live extents are the only answer that is true at the moment the focus is given. */
    if (lv_obj_get_scroll_bottom(s_body) <= 0 && s_hidden_px <= 0) return;
    /* The flag and the membership are the same claim as the focus: an object the input layer is allowed to scroll, and
     * the group that delivers the press to it. Setting only the focus would leave the body focused and unmovable. */
    if (lv_obj_get_scroll_dir(s_body) & LV_DIR_VER) lv_obj_add_flag(s_body, LV_OBJ_FLAG_SCROLL_WITH_ARROW);
    if (lv_obj_get_group(s_body) == NULL) lv_group_add_obj(g, s_body);
    lv_group_focus_obj(s_body);
    /* The body has just joined the group, and the page's actions belong after it. This is the last moment anything on
     * the page moves, so it is also the last moment the order can be made true. */
    page_actions_join(s_body);
}

/* The fit has four ways to end - a paragraph, a body with no room for a row, a body that fits its region exactly, and
 * a body that scrolls - and the page's actions must be joined on every one of them. They were joined on two, so half
 * the pages kept the order the build happened to produce: the ble page ends on "fits its region exactly" and its
 * action was still wherever it was constructed. One exit is the only version of this that stays true when a fifth
 * branch is added. */
static void body_fit(lv_obj_t *body);

void hb_app_body_fit(lv_obj_t *body)
{
    body_fit(body);
    page_actions_join(body);
}

static void body_fit(lv_obj_t *body)
{
    /* Q397: the record asks this body for its drawn offset at frame time. */
    track_body(body);
    /* A scrolling body ends wherever its height ended, which is usually halfway
     * through a row: the row below the last whole one is drawn as its top half,
     * sliced through the glyphs, and reads as a defect rather than as "more
     * below". Measured from the rows that are actually in it, the body is cut
     * back to the last row boundary that fits, and the panel follows it. */
    lv_obj_update_layout(body);
    const int32_t limit = lv_obj_get_height(body);
    const int32_t gap = (int32_t)lv_obj_get_style_pad_row(body, 0);
    /* One item taller than the body is the paragraph case: a note, not a list. Its
     * rows are line boxes, so the body ends on a line of it and never through one. */
    if (lv_obj_get_child_count(body) > 0) {
        lv_obj_t *first = lv_obj_get_child(body, 0);
        /* A paragraph is a label; a row is a box of two labels. Cutting a row to
         * whole line boxes is what sliced 'Granted mask' through its first line on
         * both 170x320 boards: the row was 36 px (a stacked row) inside a 22 px
         * body, and the line arithmetic gave the body 15 px. A row that does not
         * fit is a page with too little room, and that is fixed where the room is
         * spent, not by cropping the row here. */
        if (lv_obj_check_type(first, &lv_label_class) &&
            !lv_obj_has_flag(first, LV_OBJ_FLAG_HIDDEN) && (int32_t)lv_obj_get_height(first) > limit) {
            const int32_t lh = hb_fonts()->f_xs->line_height;
            const int32_t lined = (limit / lh) * lh;
            if (lined >= lh && lined != limit) lv_obj_set_height(body, (lv_coord_t)lined);
            /* A paragraph is not a row list: one item, and the capacity comparison does not apply to it. */
            s_rows_paragraph = true;
            s_rows_drawn = 1;
            /* Q599: but it still has to be measured. This branch returned before the hidden count was taken, so a page
             * whose whole body is one note - the caveat page - recorded hidden 0 with four lines of the note below the
             * fold, which is a green number that is not true. The measurement is the row path's own. */
            {
                const int32_t content = (int32_t)lv_obj_get_height(first);
                const int32_t avail = clip_avail(lv_obj_get_height(body));
                s_hidden_px = content > avail ? (int)(content - avail) : 0;
            }
            body_make_reachable(body);
            return;
        }
    }
    int32_t sum = 0, total = 0;
    uint32_t vis = 0, fit = 0;
    measure_column(body, limit, gap, &total, &sum, &vis, &fit);
    /* Q286 closed: a body that holds fewer rows than the record has is a page that scrolls, and on a 135 px panel that
     * is a design fact, not a loss - the row is reachable and nothing is gone. It was the widest of the four
     * conditions and it put "CUT" on half the app pages, where the word was false for eight of nine of them: a
     * warning on every other page is a warning nobody reads. It is a number the frame record carries and the
     * sweep prints, so the scroll stays visible and can be reduced, and nothing is drawn on the glass for it. */
    /* Q599: the count is taken against the surface that actually clips. `limit` is the height the body was granted, and
     * the panel around it can be shorter than that - a page that sizes its own panel did exactly that, and its frame
     * recorded hidden 0 while its last two children sat past the panel's bottom edge. So the box that matters is the
     * smaller of the two, and the record says which one it was. */
    /* Q617: one provisional answer decides whether this body scrolls at all - asked of the children, because it does not
     * scroll yet - and the final answer is taken again at the end of the fit, from the body, once it does. */
    s_hidden_px = hb_app_body_below_px(body);
    /* The rows the body drew: the ones it can hold, which is the count this loop already reached. */
    s_rows_paragraph = false;
    s_rows_drawn = (int)fit;
    /* What the page asked for, which is the number the grammar needs: on a panel that holds two rows, a page
     * that built three is the one to look at, and drawn alone cannot tell three-from-two from three-from-five. */
    s_rows_total = (int)vis;
    /* A body that ends inside its first row shows that row sliced through its
     * glyphs, which reads as a defect rather than as "more below". The sum above
     * is measured before a row's own box has settled and can come out shorter than
     * the row it is summing, so the floor is that row's own height, measured now:
     * a stacked row is 36 px, not the 22 px hb_app_row_h() names. A page with less
     * room than one row is over-full, and the sweep says so instead of this
     * function quietly cropping the row. */
    if (lv_obj_get_child_count(body) > 0) {
        lv_obj_t *first = lv_obj_get_child(body, 0);
        if (!lv_obj_has_flag(first, LV_OBJ_FLAG_HIDDEN)) {
            const int32_t one = (int32_t)lv_obj_get_height(first);
            if (sum > 0 && sum < one) sum = one;
            if (sum <= 0) sum = one;
        }
    }
    if (sum <= 0 || sum == limit) { s_hidden_px = hb_app_body_below_px(body); return; }
    /* Q397: a body whose record has more rows than the region holds used to be shrunk to the rows
     * that fit, which left the rest with no way to be reached: not clipped, not hidden, not
     * scrolled, simply not there. When there is more, the body keeps the region's height and
     * scrolls, the way the page workspace already does. When there is not, it still ends on its last
     * whole row, so the panel reads as a box with room in it rather than as a box that shrank. */
    if (s_hidden_px > 0) {
        /* Q450 closed: the scrolling case is the one this function got wrong. The body kept the region's
         * height and its content overflowed that box, so the last thing drawn was a row sliced through
         * its glyphs at the body's bottom edge - 27 frames, every one of them a label that wanted its
         * whole lines and got the leftover pixels. The body now ends on its last whole row and the room
         * it did not use becomes bottom padding inside the panel: the panel keeps the height Q397 gave
         * it, nothing is drawn through a glyph, and the rows below the fold are still reached by
         * scrolling the body, which keeps its own scroll behaviour. */
        lv_obj_add_flag(body, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(body, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(body, LV_SCROLLBAR_MODE_AUTO);
        /* The bar's style and its reserved column live in hb_app_body_h, so every body has them from birth
         * rather than only the ones that turn out to overflow. */

        const int32_t rest = limit - sum;
        lv_obj_set_height(body, (lv_coord_t)sum);
        lv_obj_t *panel = lv_obj_get_parent(body);
        if (panel && rest > 0) {
            /* Undo what an earlier fit added to this same panel, so a rebuild that fits twice does not
             * stack padding until the body has no room left. */
            if (panel == s_padded_panel) {
                lv_obj_set_style_pad_bottom(panel,
                    lv_obj_get_style_pad_bottom(panel, 0) - (lv_coord_t)s_padded_px, 0);
                s_padded_px = 0;
            } else {
                lv_obj_add_event_cb(panel, padded_panel_deleted, LV_EVENT_DELETE, NULL);
            }
            lv_obj_set_style_pad_bottom(panel,
                lv_obj_get_style_pad_bottom(panel, 0) + (lv_coord_t)rest, 0);
            s_padded_panel = panel;
            s_padded_px = rest;
        }
        lv_obj_update_layout(body);
        /* Q617: the final answer, from the body, after the cut and the padding - the one the record keeps. */
        s_hidden_px = hb_app_body_below_px(body);
        /* Q397: a drag stops where the finger left it; the body settles on a line. */
        lv_obj_add_event_cb(body, body_scroll_end, LV_EVENT_SCROLL_END, NULL);
        body_make_reachable(body);
        return;
    }
    lv_obj_set_height(body, (lv_coord_t)sum);
    s_hidden_px = hb_app_body_below_px(body);
    body_make_reachable(body);
}

/* Q250: the label is the one string on a row that may not be cut, and this is the
 * only place that knows both what the row asked for and what the toolkit drew.
 * The pair is reported to the frame checker, which is how the rule reaches the
 * pages whose labels are built at runtime - a filename, an SSID, a device name, a
 * log line - where no expectation list could ever hold them. The copy is freed by
 * the label's own delete event, so a rebuilt page leaves nothing behind. */
#define HB_ROW_SRC_MAX 48
static struct { lv_obj_t *label; char *src; } s_row_src[HB_ROW_SRC_MAX];

static void row_src_forget(lv_event_t *e)
{
    lv_obj_t *o = lv_event_get_target(e);
    for (int i = 0; i < HB_ROW_SRC_MAX; i++) {
        if (s_row_src[i].label == o) {
            if (s_row_src[i].src) lv_free(s_row_src[i].src);
            s_row_src[i].label = NULL;
            s_row_src[i].src = NULL;
            return;
        }
    }
}

static void row_src_note(lv_obj_t *label, const char *src)
{
    if (!label || !src) return;
    for (int i = 0; i < HB_ROW_SRC_MAX; i++) {
        if (s_row_src[i].label == label) return;
        if (!s_row_src[i].label) {
            const size_t n = strlen(src) + 1;
            char *copy = lv_malloc(n);
            if (!copy) return;
            memcpy(copy, src, n);
            s_row_src[i].label = label;
            s_row_src[i].src = copy;
            lv_obj_add_event_cb(label, row_src_forget, LV_EVENT_DELETE, NULL);
            return;
        }
    }
    /* Q262: the one of the four a user can reach - a long list fills the table - and the row that lost its
     * source is the fact worth showing, not the table's size. */
    fit_note("SRC %.8s", src);
}

const char *hb_app_row_label_src(const lv_obj_t *o)
{
    for (int i = 0; i < HB_ROW_SRC_MAX; i++)
        if (s_row_src[i].label == o) return s_row_src[i].src;
    return NULL;
}

/* Q306: a page's rows are one shape. Each row decided for itself whether its pair fitted, so on a 170 px panel
 * the monitor page drew "SoC temperature" with its value underneath and "RAM free" with its value beside it -
 * same page, same row type, two shapes, and a reader cannot tell whether the second line is a value or the next
 * row. The page asks once, from every pair it will draw, and all its rows follow. -1 means each row decides,
 * which is what a page that has not asked keeps getting. */
static lv_coord_t row_avail(lv_obj_t *parent)
{
    lv_coord_t avail = lv_obj_get_content_width(parent);
    if (avail <= 0) avail = s_body_w;
    if (avail <= 0) avail = lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 16;
    return avail;
}

static bool row_would_stack(lv_obj_t *parent, const char *left, const char *right)
{
    if (s_rows_stacked >= 0) return s_rows_stacked != 0;
    if (!left || !right) return false;
    lv_point_t nsz, vsz;
    /* Measured on the face the name is drawn with, not on the Latin one: whether the pair fits is decided by the width
     * the glyphs actually take, and an Arabic name measured on a Latin face is a measurement of a string that is not on
     * the page. */
    const lv_font_t *lf = hb_font_for_text(left, hb_fonts()->f_sm);
    lv_txt_get_size(&nsz, left, lf, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_txt_get_size(&vsz, right, hb_fonts()->f_sm, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return (nsz.x + vsz.x + 8) > row_avail(parent);
}

lv_obj_t *hb_app_row(lv_obj_t *parent, const char *left, const char *right, uint32_t color)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    /* A row is the line box of its own font plus the air around it, so a row
     * never slices the glyphs it holds and never spends pixels a paragraph on
     * the same page needs. It used to be a flat 26. */
    /* The row is as tall as the tallest face it draws. It used to be the Latin face plus air, capped at 26, which is
     * right for every Latin row and cuts an Arabic one: that face is 24 px of line where the pixel faces are 8 to 12, so
     * the name left its row above and below (T2) and was cut inside it (T13). The cap stays for the Latin face, because
     * the cap is what keeps a Latin list dense; a face taller than the cap is a row that has to grow. */
    const lv_font_t *lf = hb_font_for_text(left, hb_fonts()->f_sm);
    lv_coord_t rh = (lv_coord_t)(hb_fonts()->f_sm->line_height + 6);
    if (rh > 26) rh = 26;
    if (lf->line_height + 6 > rh) rh = (lv_coord_t)(lf->line_height + 6);
    /* Two strings in one line only work when both fit in it. On a 170 px board a
     * name and its value do not ("State" beside "MONITORING"), and the row used to
     * squeeze the name until it wrapped inside a row one line high. Measured here,
     * before the row is built: if the pair does not fit, the value goes under the
     * name and the row grows by one line instead of clipping both. */
    const lv_coord_t avail = row_avail(parent);
    lv_point_t nsz, vsz;
    lv_txt_get_size(&nsz, left, hb_fonts()->f_sm, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_txt_get_size(&vsz, right, hb_fonts()->f_sm, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const bool stacked = s_rows_stacked >= 0 ? (s_rows_stacked != 0) : ((nsz.x + vsz.x + 8) > avail);
    if (stacked) {
        /* Two lines is the assumption, not the measurement: "Out of scope blocked"
         * needs two lines of its own at 130 px, so the row was one line short and
         * the key hung 2 px above it while the value hung 1 px below (Q42). Ask
         * the text how tall it is at the width the row will have. */
        lv_point_t wrapped;
        lv_txt_get_size(&wrapped, left, lf, 0, 0, avail, LV_TEXT_FLAG_NONE);
        rh = (lv_coord_t)(wrapped.y + lf->line_height + 4);
        /* The value's line is under the name in this shape, and the Arabic face makes the name taller than the value's
         * 9 px line: a row that counted only the name left the value outside it (T2 on 'CH 6 - WPA2-PSK'). */
        if ((lv_coord_t)(hb_fonts()->f_sm->line_height + 4) > rh) rh = (lv_coord_t)(hb_fonts()->f_sm->line_height + 4);
    }
    lv_obj_set_size(r, lv_pct(100), rh);
    lv_obj_set_flex_flow(r, stacked ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, stacked ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_SPACE_BETWEEN,
                          stacked ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER,
                          stacked ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_LINE), 0);
    // Both cells are content-sized inside a space-between row, so a long name
    // used to be laid out into its own value: two strings in one box. The name
    // shortens with a dot instead.
    /* A row's name can be a network named in Arabic. The face is chosen from the string and the text is set through the
     * path LVGL shapes on; a Latin name gets the face it already had and the same bytes, so nothing Latin moves. The row
     * grows for that face above, and hb_app_row_h() - the one-line height the box sizes a list with - still answers for
     * the Latin face, so a list that holds an Arabic row is still pitched for Latin rows: that is the open half of T2 and
     * the reason the name still leaves its row. */
    lv_obj_t *l = hb_label_shaped(r, left, HB_C_TXT, lf);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    row_src_note(l, left);
    /* A pixel width, not a percentage: a percentage is only a number once the
     * parent is laid out, and the label keeps the content width it measured
     * before that (D104). "no frames: nothing heard" stayed 185 px wide inside a
     * 130 px row on a 170 px panel for exactly that reason (Q42). */
    if (stacked) lv_obj_set_width(l, lv_pct(100));
    else { lv_obj_set_flex_grow(l, 1); lv_obj_set_style_pad_right(l, 8, 0); }
    lv_obj_t *v = hb_label(r, right, color, hb_fonts()->f_sm);
    /* The value never wraps, in either shape. A row is one line high or two when
     * stacked, and a value that wraps into the space above it is a value cut in
     * half: on a 170 px board "CC1101 ready, RX only" did exactly that. A dotted
     * value says it is short; a wrapped one pretends the row is taller than it is. */
    lv_label_set_long_mode(v, LV_LABEL_LONG_DOT);
    lv_obj_set_height(v, hb_fonts()->f_sm->line_height);
    if (stacked) {
        /* The row is laid out first, then each label is given the row's own
         * content width as a number. A percentage is only a number once the
         * parent is laid out, and a label that has already measured its content
         * keeps that width instead of shortening to the new one (D104): "no
         * frames: nothing heard" stayed 185 px wide inside a 130 px row on a
         * 170 px panel (Q42). */
        lv_obj_update_layout(r);
        const lv_coord_t rw = lv_obj_get_content_width(r);
        if (rw > 0) {
            lv_obj_set_width(l, rw);
            lv_obj_set_width(v, rw);
        }
    } else {
        /* The value is bounded even when the pair fits on one line, because the
         * text is set again later: the CSI row is built with "stopped" and then
         * says "no frames: nothing heard", and a content-sized label grows to the
         * new string - 185 px of value in a 130 px row (Q42). */
        lv_obj_update_layout(r);
        const lv_coord_t rw = lv_obj_get_content_width(r);
        lv_coord_t vw = rw - nsz.x - 8;
        if (rw > 0) {
            /* The value takes what it needs, with a floor of one short token: the old floor was half the
             * row, so a nine-pixel value like "0" took 65 px of a 130 px row and the label beside it was
             * cut to 57 even though the pair fitted with room to spare. A value that needs more than half
             * still gets it - the label gives, and the label check reports it. */
            if (vw < 24) vw = 24;
            lv_obj_set_width(v, vw);
            lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
        }
    }
    /* The label check runs here, after the row has laid out: measured when the label was created, its box
     * was still zero and the check passed on a label the frame drew as "Out of scope...". */
    lv_obj_update_layout(r);
    {
        const lv_coord_t have = lv_obj_get_width(l);
        lv_point_t need;
        lv_txt_get_size(&need, left, hb_fonts()->f_sm, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (have > 0 && need.x > have) {
            /* Q250: a label that does not fit is a naming problem, and the name is the thing that was lost,
             * so the note carries it. */
            s_label_overflow = 1;
            fit_note("LBL %.8s", left);
        }
    }
    return r;
}

lv_obj_t *hb_app_note(lv_obj_t *parent, const char *text, uint32_t color)
{
    return hb_app_note_face(parent, text, color, hb_fonts()->f_xs);
}

/* The same paragraph in a face the caller chooses. A note that is the whole page - a refusal's one reason - has to be
 * set in the face a person reads a sentence at, and it still measures its own height from the face it is drawn in,
 * which is the part a caller cannot do from outside (UI-COPY-01). */
lv_obj_t *hb_app_note_face(lv_obj_t *parent, const char *text, uint32_t color, const lv_font_t *face)
{
    if (!face) face = hb_fonts()->f_xs;
    lv_obj_t *l = hb_label(parent, text, color, face);
    // The width has to be a number before the height can be measured, and a
    // percentage is only a number once the parent has been laid out. The refusal
    // page adds its sentence before that, so a percentage measured zero there and
    // the page drew nothing at all on a 240 px board.
    lv_coord_t w = lv_obj_get_content_width(parent);
    if (w <= 0) w = lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 16;
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    /* Wrapping is not a height. Left content-sized, the label resolved to zero
     * height inside a column, the page believed it fitted, and the paragraph was
     * drawn past the bottom of the frame and cut there. Asking the label how
     * tall it is once it has a width gives the height its own line boxes need,
     * rounded up to whole lines so the last one is never half drawn. Measured,
     * never written. */
    lv_obj_update_layout(l);
    const lv_coord_t lh = face->line_height;
    lv_coord_t need = lv_obj_get_self_height(l);
    if (need < lh) need = lh;
    lv_obj_set_height(l, (lv_coord_t)(((need + lh - 1) / lh) * lh));
    return l;
}
