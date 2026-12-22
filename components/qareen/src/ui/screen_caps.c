#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_claims.h"
#include "hb_apps.h"
#include "hb_toolkit.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

/* The capability register, drawn.
 *
 * One page, generated from hb_claims.h: refused classes first, then the gated
 * ones, then everything that is built. Selecting a row opens the detail page for
 * that claim, which is one builder parameterised by the row rather than a screen
 * per claim.
 *
 * Nothing on either page is typed here. The id, the name, the derived state, the
 * axes, the decision, what the row needs and why it is what it is all come from
 * the register, so a screen cannot say a capability is available while the table
 * that decides it says otherwise. */

static uint32_t state_colour(hb_cap_state_t s)
{
    switch (s) {
    case HB_CAP_PROVEN: return HB_C_OK;
    case HB_CAP_REFUSED: return HB_C_WARN;
    default: return HB_C_TXT2;
    }
}

/* The page is a scrolling column with the padding rule the app workspace uses: a
 * 240 px panel cannot spend 28 px on margins. The scrollbar is drawn wide enough
 * to be seen, because a page that continues below the fold has to say so. */
static void page_init(lv_obj_t *parent)
{
    lv_obj_set_style_pad_all(parent, 8, 0);
    // 2 px between blocks rather than 4: the pixels are what let a four-line WHY
    // paragraph end inside a 208 px page instead of losing its last line. The
    // sections carry their own 6 px of top padding, so the blocks still read as
    // separate without the gap between them doing it.
    lv_obj_set_style_pad_row(parent, 2, 0);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(parent, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(parent, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(parent, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(parent, 0, LV_PART_SCROLLBAR);
}

/* The counts line, in one place: the page draws it and the harness's expectation is built from the same function, so
 * a change to the sentence cannot leave a copy in a checker that then asserts the old one. Q789's rule, applied to a
 * line of numbers rather than to a word. */
size_t hb_caps_counts_line(char *out, size_t n);

/* Q789: this page's own words, once each. The draw sites below and the harness's expectation use these, so there is
 * nothing for a copy to drift from. */
static const char *const CAPS_TITLE = "CAPABILITIES";
static const char *const SEC_ABSENT = "NOT PRESENT";
static const char *const SEC_REFUSED = "REFUSED";
static const char *const SEC_GATED = "GATED";
static const char *const SEC_NEEDS = "WHAT IT NEEDS";
#ifdef HB_HOST_BUILD
const char *hb_caps_title(void) { return CAPS_TITLE; }
const char *hb_caps_section_absent(void) { return SEC_ABSENT; }
const char *hb_caps_section_refused(void) { return SEC_REFUSED; }
const char *hb_caps_section_gated(void) { return SEC_GATED; }
const char *hb_caps_section_needs(void) { return SEC_NEEDS; }
#endif

static void section(lv_obj_t *parent, const char *text)
{
    lv_obj_t *l = hb_label(parent, text, HB_C_TXT2, hb_fonts()->f_xs);
    lv_obj_set_style_pad_top(l, 6, 0);
    lv_obj_set_style_pad_bottom(l, 0, 0);
}

static void claim_open_cb(lv_event_t *e)
{
    const char *id = (const char *)lv_event_get_user_data(e);
    hb_ui_show_claim(id);
}

/* One row: the id, the name, and the state the register derives for it.
 *
 * Whether the two cells share a line is measured, not chosen per board: the
 * widest label and the widest state are measured in the face the row draws in,
 * and if they do not fit side by side the state takes its own line. On the 240 px
 * panels they do not fit - "C30  ASSESSMENT PLANNER" is 176 px and "REFUSED" 60 -
 * so the name is never cut to make room for the word. */
static void claim_row(lv_obj_t *parent, const hb_claim_t *c, bool two_line)
{
    const hb_fonts_t *f = hb_fonts();
    char label[48];
    snprintf(label, sizeof label, "%s", c->text);
    const hb_cap_state_t st = hb_claim_state(c);

    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_width(r, lv_pct(100));
    // The height is stated for the two-line form. Left to its content, the row
    // resolved to one line's worth and drew the state on top of the name - the
    // same failure as the app rows that measured zero before they had a width.
    lv_obj_set_height(r, two_line ? (lv_coord_t)(f->f_xs->line_height * 2 + 4)
                                  : (lv_coord_t)(f->f_xs->line_height + 8));
    lv_obj_set_flex_flow(r, two_line ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN,
                          two_line ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER,
                          two_line ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_ver(r, 2, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_LINE), 0);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *l = hb_label(r, label, HB_C_TXT, f->f_xs);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    if (!two_line) {
        lv_obj_set_flex_grow(l, 1);
        lv_obj_set_style_pad_right(l, 8, 0);
    } else {
        /* Stacked, the name owns the row's width; left to its content it measured
         * 169 px inside a 153 px row and ran off a 170 px panel (Q42). */
        lv_obj_update_layout(r);
        const lv_coord_t rw = lv_obj_get_content_width(r);
        if (rw > 0) lv_obj_set_width(l, rw);
    }
    hb_label(r, hb_cap_state_name(st), state_colour(st), f->f_xs);

    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    /* A row in the group moves the cursor; this is what makes the page follow it. Without the flag the focus
     * walked to a row 502 px down a 102 px body and the offset stayed 0, which is a press that moves a cursor
     * nobody can see. */
    lv_obj_add_flag(r, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_add_event_cb(r, claim_open_cb, LV_EVENT_CLICKED, (void *)c->id);
    /* Q612: the rows were clickable and nothing more, and this file had no lv_group call at all, so on the page that
     * hides 1106 px on the cardputer a key, an encoder turn and a trackball all reached nothing and the content could
     * not be scrolled by any input the board declares. A row in the group is the standard path: focus moves, LVGL
     * scrolls the focused row into view, and the press that moves the page is the one a person presses. */
    {
        lv_group_t *g = hb_ui_group();
        if (g) lv_group_add_obj(g, r);
    }
}

/* True when the widest label and the widest state do not fit on one line. */
static bool list_needs_two_lines(const lv_obj_t *page)
{
    const hb_fonts_t *f = hb_fonts();
    uint16_t lw = 0, vw = 0;
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++) {
        char label[48];
        snprintf(label, sizeof label, "%s", hb_claims[i].text);
        uint16_t w = hb_text_w(label, f->f_xs);
        if (w > lw) lw = w;
        uint16_t v = hb_text_w(hb_cap_state_name(hb_claim_state(&hb_claims[i])), f->f_xs);
        if (v > vw) vw = v;
    }
    lv_coord_t avail = lv_obj_get_content_width(page);
    if (avail <= 0) avail = (lv_coord_t)(lv_display_get_horizontal_resolution(lv_obj_get_display(page)) - 16);
    return (lv_coord_t)(lw + vw + 8) > avail;
}

static int count_decision(hb_decision_t d);

size_t hb_caps_counts_line(char *out, size_t n)
{
    return (size_t)snprintf(out, n, "%d absent, %d refused, %d gated, %d stub, %d built",
                            count_decision(HB_DEC_ABSENT), count_decision(HB_DEC_REFUSED),
                            count_decision(HB_DEC_GATED), count_decision(HB_DEC_STUB),
                            count_decision(HB_DEC_BUILT));
}

static int count_decision(hb_decision_t d)
{
    int n = 0;
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (hb_claims[i].decision == d) n++;
    return n;
}

void hb_screen_caps_build(lv_obj_t *parent)
{
    page_init(parent);

    /* Title, and the counts the list is made of, read from the register rather
     * than written beside it. */
    {
        lv_obj_t *t = lv_obj_create(parent);
        lv_obj_remove_style_all(t);
        lv_obj_set_size(t, lv_pct(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(t, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(t, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        lv_obj_clear_flag(t, LV_OBJ_FLAG_SCROLLABLE);
        hb_label(t, CAPS_TITLE, HB_C_TXT, hb_fonts()->f_lg);
        char n[16];
        snprintf(n, sizeof n, "%u", (unsigned)HB_CLAIM_COUNT);
        hb_label(t, n, HB_C_TXT2, hb_fonts()->f_sm);
    }
    {
        char line[96];
        /* A stub is not a built capability. The register says "the code exists and
         * does nothing behind the claim", and the page counted those rows in
         * "N built" and filed them under a heading that says BUILT while each
         * row's own state word said STUB (Q54): the one screen whose job is to
         * say what the device does was claiming two capabilities it does not
         * have. STUB is its own count and its own section. */
        /* A fifth count, because a fifth decision exists: a row whose code is not in this build is not a
         * refusal by the device and must not be counted as one. The parts still add up to the rows. */
        hb_caps_counts_line(line, sizeof line);
        lv_obj_t *cnt = hb_label(parent, line, HB_C_TXT2, hb_fonts()->f_xs);
        /* Four counts make the line 196 px wide, which is 26 px more than a
         * 170 px page has. Wrapped it is two lines; a content-sized label would
         * have run off the panel (Q54). */
        lv_obj_update_layout(parent);
        const lv_coord_t pw = lv_obj_get_content_width(parent);
        if (pw > 0) {
            lv_obj_set_width(cnt, pw);
            lv_label_set_long_mode(cnt, LV_LABEL_LONG_WRAP);
        }
    }

    const bool two = list_needs_two_lines(parent);

    /* The rows whose code is not here at all, under a heading that says so. They are listed rather than
     * dropped: a person holding the device should be able to read that it does not do this, and a row that
     * vanished would read as a capability that was never claimed. */
    section(parent, SEC_ABSENT);
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (hb_claims[i].decision == HB_DEC_ABSENT) claim_row(parent, &hb_claims[i], two);

    /* The heading is drawn only when a row sits under it: after the offence strip no capability is built and
     * then refused, so an empty REFUSED heading would be a heading a reader fills in for themselves. */
    if (count_decision(HB_DEC_REFUSED) > 0) {
        section(parent, SEC_REFUSED);
        for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
            if (hb_claims[i].decision == HB_DEC_REFUSED) claim_row(parent, &hb_claims[i], two);
    }

    section(parent, SEC_GATED);
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (hb_claims[i].decision == HB_DEC_GATED) claim_row(parent, &hb_claims[i], two);

    section(parent, "STUB");
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (hb_claims[i].decision == HB_DEC_STUB) claim_row(parent, &hb_claims[i], two);

    /* Q594 closed: the section is named BUILT and it listed every claim whose decision was not one of the three it
     * knew about - so a fourth decision, or a fifth, would have been drawn under a heading that claims the code
     * exists and does its work. The state it draws is named positively now, and anything else falls through to no
     * row at all rather than into the one heading that would be a lie. Method rule 10. */
    section(parent, "BUILT");
    for (uint32_t i = 0; i < HB_CLAIM_COUNT; i++)
        if (hb_claims[i].decision == HB_DEC_BUILT)
            claim_row(parent, &hb_claims[i], two);
    /* Q611: the register is a scrolling column and not an app body, and nothing measured it: 367 px of content in a
     * 135 px frame was recorded as hidden 0 with a reach=scroll box, which is a claim nothing could test. The same
     * instrument the app bodies use now reads it. */
    hb_app_measure_overflow(parent);
}

/* The detail page. Every line below is read from the register entry it is given;
 * the builder has no claim of its own to make. */
void hb_screen_caps_detail_build(lv_obj_t *parent, const hb_claim_t *c)
{
    page_init(parent);
    if (!c) {
        hb_label(parent, "NO SUCH CLAIM", HB_C_WARN, hb_fonts()->f_md);
        hb_app_note(parent, "The register has no row with that id. Nothing is drawn in its place.",
                    HB_C_TXT2);
        return;
    }

    const hb_cap_state_t st = hb_claim_state(c);
    {
        /* One line: the id and the name on the left, the derived word on the
         * right. The axes go underneath in the register's own words rather than
         * as four rows, because a 208 px page cannot spend 104 px on four rows
         * and still show the reason it was opened for. */
        const hb_fonts_t *f = hb_fonts();
        char title[48];
        snprintf(title, sizeof title, "%s", c->text);
        const char *word = hb_cap_state_name(st);
        // Same measurement as the list rows: the state goes under the title when
        // the two do not fit beside each other, so the claim's own name is never
        // the thing that gets shortened.
        lv_coord_t avail = lv_obj_get_content_width(parent);
        if (avail <= 0) avail = (lv_coord_t)(lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 16);
        const bool stack = (lv_coord_t)(hb_text_w(title, f->f_lg) + hb_text_w(word, f->f_sm) + 12) > avail;

        lv_obj_t *t = lv_obj_create(parent);
        lv_obj_remove_style_all(t);
        // Stated, not content-sized: a column container resolved to one line's
        // height and drew the two labels on top of each other, the same failure
        // the list rows had.
        lv_obj_set_size(t, lv_pct(100), stack
                        ? (lv_coord_t)(f->f_lg->line_height + f->f_sm->line_height + 2)
                        : (lv_coord_t)(f->f_lg->line_height + 2));
        lv_obj_set_flex_flow(t, stack ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(t, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_clear_flag(t, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *l = hb_label(t, title, HB_C_TXT, f->f_lg);
        if (!stack) {
            lv_obj_set_flex_grow(l, 1);
            lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
            lv_obj_set_style_pad_right(l, 6, 0);
        }
        hb_label(t, word, state_colour(st), f->f_sm);
    }
    {
        char axes[160];
        hb_claim_axes(c, axes, sizeof axes);
        hb_app_note(parent, axes, HB_C_TXT2);
    }

    section(parent, SEC_NEEDS);
    hb_app_note(parent, c->needs, HB_C_TXT);

    section(parent, "WHY");
    hb_app_note(parent, c->why, HB_C_TXT2);
    /* Q611: the detail page is the one that hides the most - 232 px on the cardputer - and it now says so. */
    hb_app_measure_overflow(parent);
}
