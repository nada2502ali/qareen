#include "hb_appbox.h"
#include "hb_apps.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_ui.h"
#include "hb_hal.h"
#include <stdio.h>
#include <string.h>


#define HB_OPT_MAX 12

/* The most recently built box: the app-layer harness needs a way to the surface an
 * app just built, and a caller that has to keep the pointer itself is a caller that
 * can forget to. */
static lv_obj_t *s_last_box;

typedef struct {
    lv_obj_t *box, *strip, *strip2, *body, *opts, *counter, *footer, *state;
    /* Q629 (closed): the strip has two slots that mean different things - the scope chip says
     * what the box may touch, the state label says what it is doing now. They are
     * kept apart here so the fit rule can drop the scope and never the state. */
    lv_obj_t *scope_chip, *axes;
    const char *scope_text;
    int32_t box_h, opts_h, strip_h;
    uint8_t n_rules;
    uint8_t row_h;
    bool body_used, body_visible;
    lv_obj_t *rows[HB_OPT_MAX];
    const char *keys[HB_OPT_MAX];
    hb_opt_kind_t kinds[HB_OPT_MAX];
    uint8_t n;
} box_ctx_t;

static box_ctx_t *ctx_of(lv_obj_t *box)
{
    return box ? (box_ctx_t *)lv_obj_get_user_data(box) : NULL;
}

static lv_obj_t *rule(lv_obj_t *parent)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), 1);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return r;
}

static int32_t text_width(const char *s, const lv_font_t *f)
{
    return (s && s[0]) ? (int32_t)lv_text_get_width(s, (uint32_t)strlen(s), f, 0) : 0;
}

/* A bordered word. The scope, the claim and the SIM tag are all drawn with this
 * so the three read as the same kind of statement: a fact about this screen,
 * not a control. The width is measured from the text rather than left to content
 * sizing: a content-sized box nested inside a content-sized row resolved to
 * nothing and the chip came out as "UNPROV" with its borders on the letters. */
static lv_obj_t *chip(lv_obj_t *parent, const char *text, uint32_t fg, uint32_t border,
                      const lv_font_t *f, lv_coord_t h)
{
    if (!text || !text[0]) return NULL;
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_remove_style_all(c);
    /* As tall as the line it sits in, not as tall as the font's line box: a chip
     * taller than its line was drawn over the line below it. */
    lv_obj_set_size(c, (lv_coord_t)(text_width(text, f) + 10), h);
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_set_style_border_color(c, hb_hex(border), 0);
    lv_obj_set_style_pad_hor(c, 4, 0);
    lv_obj_set_style_pad_ver(c, 0, 0);
    lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    hb_label(c, text, fg, f);
    return c;
}

/* One line of a multi-line identity strip: the fact on the left, the chips that
 * qualify it on the right. */
static lv_obj_t *strip_line(lv_obj_t *parent, int32_t h)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), (lv_coord_t)h);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 4, 0);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    return r;
}

/* The options counter. A surface that scrolls has to say so: "2/11" is the
 * difference between a list that is paged and a list that has lost nine rows. */
static void counter_update(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->counter) return;
    if (c->n == 0) { lv_label_set_text(c->counter, "OPTIONS  none"); return; }
    lv_group_t *g = hb_ui_group();
    lv_obj_t *f = g ? lv_group_get_focused(g) : NULL;
    int idx = -1;
    for (uint8_t i = 0; i < c->n; i++) if (c->rows[i] == f) idx = (int)i;
    /* How many of the rows are actually on screen, so a surface that scrolls
     * says so instead of looking like a short list. */
    int visible = c->row_h ? (int)(c->opts_h / c->row_h) : (int)c->n;
    if (visible < 1) visible = 1;
    int more = (int)c->n - visible;
    if (more < 0) more = 0;
    if (idx < 0) lv_label_set_text_fmt(c->counter, "OPTIONS  %u%s", (unsigned)c->n,
                                       more ? "  +" : "");
    else if (more)
        lv_label_set_text_fmt(c->counter, "OPTIONS  %d/%u  +%d", idx + 1, (unsigned)c->n, more);
    else
        lv_label_set_text_fmt(c->counter, "OPTIONS  %d/%u", idx + 1, (unsigned)c->n);
}

static void row_evt_cb(lv_event_t *e)
{
    lv_obj_t *row = lv_event_get_target(e);
    hb_opt_t *o = (hb_opt_t *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *box = lv_obj_get_parent(lv_obj_get_parent(row));
    if (code == LV_EVENT_FOCUSED) {
        hb_row_set_inverse(row, true);
        lv_obj_scroll_to_view(row, LV_ANIM_OFF);
        counter_update(box);
        return;
    }
    if (code == LV_EVENT_DEFOCUSED) {
        hb_row_set_inverse(row, false);
        return;
    }
    if ((code == LV_EVENT_CLICKED || code == LV_EVENT_PRESSED) && o && o->cb) {
        o->cb(e);
        counter_update(box);
    }
}

static void opt_free_cb(lv_event_t *e)
{
    hb_opt_t *o = (hb_opt_t *)lv_event_get_user_data(e);
    if (o) lv_free(o);
}

static void box_free_cb(lv_event_t *e)
{
    box_ctx_t *c = (box_ctx_t *)lv_event_get_user_data(e);
    if (c) lv_free(c);
}

lv_obj_t *hb_appbox_begin(lv_obj_t *parent, const char *scope, const char *icon_key)
{
    const lv_coord_t W = lv_display_get_horizontal_resolution(lv_obj_get_display(parent));
    const lv_coord_t H = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    hb_geo_out_t g;
    hb_geo((uint16_t)W, (uint16_t)H, &g);
    const bool small = g.cls <= 1;
    /* The frame's own padding comes out of the option rows, and on a 135 px
     * panel 6 px of it top and bottom is most of a row. Small panels get 2. */
    const lv_coord_t pad = (H < 160) ? 1 : (small ? 3 : 6);

    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    /* The workspace still carries the previous page's size when a view is
     * built, so its own height is the wrong question. The page resolves the
     * workspace height the same way every time; ask that, and the box gets a
     * definite height before it lays out ten option rows. */
    lv_coord_t bh = (lv_coord_t)hb_ui_app_region_max();
    if (bh <= 0) bh = (lv_coord_t)(H - 34 - 52);
    lv_obj_set_size(box, lv_pct(100), bh);
    lv_obj_set_style_bg_color(box, hb_hex(HB_C_SURF), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_border_color(box, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_radius(box, 0, 0);
    lv_obj_set_style_pad_all(box, pad, 0);
    /* A 135 px panel cannot spend two rules and five 2 px gaps on chrome: it
     * needs the pixels for a second option row. */
    lv_obj_set_style_pad_row(box, (H < 160) ? 1 : 2, 0);

    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    box_ctx_t *c = (box_ctx_t *)lv_malloc(sizeof *c);
    if (!c) return box;
    memset(c, 0, sizeof *c);
    c->box = box;
    c->box_h = bh;
    lv_obj_set_user_data(box, c);
    lv_obj_add_event_cb(box, box_free_cb, LV_EVENT_DELETE, c);

    /* Identity strip: which application this is, and what it may touch. The
     * scope word is the box's own statement, not a claim badge; where the page
     * header exists it carries the claim state, and one vocabulary per place is
     * what stops a reader taking a category for a verdict. Where the panel has no
     * page header (a 135 px Cardputer) the strip is the only place the name, the
     * claim and the three axes can live, so it carries them and takes two lines.
     * One owner per fact, chosen by panel. */
    c->scope_text = scope;
    const bool in_box = hb_ui_header_in_box();
    const lv_font_t *f_micro = hb_font_for_cell(g.face->micro.cell_h);
    const lv_font_t *f_body = hb_font_for_cell(g.face->body.cell_h);
    /* Row heights come from the font's line box, never from the cell. The cell is
     * the glyph's ink box; line_height is what LVGL actually draws the line in,
     * and a row sized to the cell slices the tops and bottoms flat. That mistake
     * has now appeared three times (footer, cardputer strip, counter), so it is
     * derived in one place and every row in this file reads from here. */
    const int32_t lh_body = (int32_t)f_body->line_height;
    const int32_t lh_micro = (int32_t)f_micro->line_height;
    /* Two pixels of margin around a line box, never four: the four bought nothing
     * the eye can see and cost the 320x240 panel its fourth option row. */
    const int32_t line_body = lh_body + 2;
    const int32_t line_micro = lh_micro + 2;
    const int32_t strip_h = in_box ? (line_body + line_micro)
                                   : (bh < 70 ? line_micro : line_body);
    c->strip_h = strip_h;

    lv_obj_t *strip = lv_obj_create(box);
    c->strip = strip;
    lv_obj_remove_style_all(strip);
    lv_obj_set_size(strip, lv_pct(100), strip_h);
    lv_obj_clear_flag(strip, LV_OBJ_FLAG_SCROLLABLE);

    if (in_box) {
        lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(strip, 4, 0);

        lv_obj_t *r1 = strip;
        lv_obj_set_height(r1, (lv_coord_t)line_body);
        /* The title at the micro face on a short panel: at the body face it took
         * the room the claim chip needed and the chip was squeezed. */
        /* The chips are measured first and the title takes the remainder. Left to
         * flex grow, the title kept its natural width and the claim chip was drawn
         * past the right edge of the frame - a chip half off the panel is a verdict
         * half said. A measured budget is what keeps it on. */
        int32_t used = 0;
        if (scope && scope[0]) {
            c->scope_chip = chip(r1, scope, HB_C_TXT2, HB_C_LINE, f_micro, (lv_coord_t)lh_body);
            used += text_width(scope, f_micro) + 10 + 4;
        }
        chip(r1, hb_ui_app_chip_text(), hb_ui_app_chip_color(), hb_ui_app_chip_color(), f_micro,
             (lv_coord_t)lh_body);
        used += text_width(hb_ui_app_chip_text(), f_micro) + 10 + 4;
        const int32_t row_w = (int32_t)W - 2 * (int32_t)(pad + 1) - 4;
        int32_t title_w = row_w - used;
        /* The name is the one fact on this line a person cannot infer from the others, so
         * the scope chip gives way before the name is cut: a box that reads "Wi-Fi ..." to
         * say what it may touch has traded the subject for the qualifier (Q629, closed). */
        if (c->scope_chip) {
            const int32_t need = text_width(hb_ui_app_title_text(), f_micro);
            if (title_w < need && title_w < row_w - 24) {
                lv_obj_add_flag(c->scope_chip, LV_OBJ_FLAG_HIDDEN);
                used -= text_width(scope, f_micro) + 10 + 4;
                title_w = row_w - used;
            }
        }
        if (title_w < 24) title_w = 24;
        lv_obj_t *title = hb_label(r1, hb_ui_app_title_text(), HB_C_TXT, f_micro);
        lv_obj_set_width(title, (lv_coord_t)title_w);
        /* An explicit height and a clip instead of a wrap: a label left to its own
         * line box in a short row was drawn half above the row's top edge. */
        lv_obj_set_height(title, (lv_coord_t)lh_body);
        lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
        lv_obj_move_to_index(title, 0);


        /* The second line is a sibling of the first, not a child of a column: two
         * rows nested inside one strip were laid out six pixels apart and drew
         * through each other. The box already stacks its children by explicit
         * height, so the second line uses that instead of a second layout. */
        lv_obj_t *r2 = strip_line(box, line_micro);
        c->strip2 = r2;
        /* The axes line gets the width of the row minus one word, and it does not
         * wrap: a label's default long mode is WRAP, so a line that did not fit
         * spilled onto a second row and drew through the line below it. */
        lv_obj_t *ax = hb_label(r2, hb_ui_app_axes_text(), HB_C_TXT2, f_micro);
        /* A fixed share of the line rather than a growing one: the label's own
         * line box is taller than the row, and left to flex it took the row's
         * height with it and drew over the line above. */
        lv_obj_set_width(ax, lv_pct(82));
        lv_obj_set_height(ax, (lv_coord_t)lh_micro);
        lv_label_set_long_mode(ax, LV_LABEL_LONG_DOT);
        /* The fixture tag is drawn by the status bar, which every page carries.
         * It used to be drawn here as well, and only here: two of the twelve apps
         * that read the host HAL had a tag and ten had none. One owner, in the
         * one place no page can omit. */
        /* Line one: the name, what the app may touch, the verdict. Line two: the
         * axes, the fixture tag and the state. The split is by width, measured:
         * with the state on line one the name was squeezed to "Wi-...". */
        /* The state word is the one fact that gives way on a short panel. At this
         * font the axes needs 82% of a 240 px row, and with the state beside it the
         * axes lost its third fact ("...CF NONE R"). The state is still spoken by
         * the footer (READY / SCANNING), so nothing is hidden by dropping it here. */
        c->state = hb_label(r2, "", HB_C_TXT2, f_micro);
        lv_obj_set_style_pad_left(c->state, 4, 0);
        c->axes = ax;
        /* The state label is not hidden on this branch. It used to be, on the reading
         * that the box's own chip said the same thing - and it did, because the app
         * had put its mode in the scope slot. With the scope slot carrying scope, the
         * state is the only place the mode is said, so it stays and the scope is what
         * gives way when the row cannot hold both (Q629, closed). */
    } else {
        lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(strip, small ? 4 : 6, 0);

        if (icon_key && icon_key[0])
            hb_icon(strip, hb_icon_from_key(icon_key), small ? 8 : 16, HB_C_TXT2);

        if (scope && scope[0]) c->scope_chip = chip(strip, scope, HB_C_TXT2, HB_C_LINE, f_micro, (lv_coord_t)strip_h - 2);

        /* Fixture data says so on the frame. A value that came from a test
         * harness and a value that came from a radio look identical on a screen,
         * which is exactly why this tag is drawn by the product and not by the
         * harness. */
        /* Fixture tagging is the status bar's job now: see the comment in the
         * short-panel branch above. */

        c->state = hb_label(strip, "", HB_C_TXT2, f_micro);
        lv_obj_set_style_pad_left(c->state, 4, 0);
        // The state used to go first on a narrow panel. It is the mode, and a lab that
        // does not say it is only listening is worse than one that does not say what it
        // may touch, so the scope chip is the one that gives way now - by measurement,
        // in strip_fit, not by a width comparison here (Q629, closed).
    }

    /* D146: the strip's height is its own content's, read after the content exists. The face-and-line arithmetic sized
     * it at 20 px on the dense panels while the icon it draws is 24 - hb_icon scales to the panel, and a 12 px glyph at
     * scale 2 is not 12 - so the icon's box sat 1 px above and 2 px below the strip that owns it, on wifi and gpio on
     * every board. C1 found that on its first run. The number that has to agree is read from the thing that sets it,
     * which is the same rule the notice band's row follows: a declared height and a drawn content that disagree is one
     * defect with two owners, and the owner is the content. */
    {
        lv_obj_update_layout(strip);
        lv_coord_t need = (lv_coord_t)c->strip_h;
        for (uint32_t i = 0; i < lv_obj_get_child_count(strip); i++) {
            lv_obj_t *ch = lv_obj_get_child(strip, (int32_t)i);
            if (ch == NULL || lv_obj_has_flag(ch, LV_OBJ_FLAG_HIDDEN)) continue;
            lv_area_t a;
            lv_obj_get_coords(ch, &a);
            const lv_coord_t h = (lv_coord_t)(a.y2 - a.y1 + 1);
            if (h > need) need = h;
        }
        if (need > (lv_coord_t)c->strip_h) {
            c->strip_h = (int32_t)need;
            lv_obj_set_height(strip, need);
            lv_obj_update_layout(strip);
        }
    }

    /* Two rules are chrome, and on a 135 px panel two rules plus their gaps are
     * a quarter of an option row. The box's own border already separates the
     * strip from the options, so the rules go where height is scarce. */
    if (H >= 160) { rule(box); c->n_rules++; }

    /* The content region exists from the start so the column order is fixed:
     * strip, body, options, footer. It is hidden until the app asks for it. */
    c->body = lv_obj_create(box);
    lv_obj_remove_style_all(c->body);
    lv_obj_set_width(c->body, lv_pct(100));
    lv_obj_set_flex_grow(c->body, 3);
    lv_obj_set_flex_flow(c->body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(c->body, 2, 0);
    lv_obj_add_flag(c->body, LV_OBJ_FLAG_HIDDEN);

    c->counter = hb_label(box, "OPTIONS", HB_C_TXT2, f_micro);
    /* The height the layout reserves has to be the height the label takes: a
     * content-sized label is as tall as the font's line box, which is two pixels
     * more than the cell, and those two pixels came out of the footer. */
    lv_obj_set_height(c->counter, (lv_coord_t)lh_micro);
    lv_obj_add_flag(c->counter, LV_OBJ_FLAG_HIDDEN);

    c->opts = lv_obj_create(box);
    lv_obj_remove_style_all(c->opts);
    lv_obj_set_width(c->opts, lv_pct(100));
    lv_obj_set_flex_grow(c->opts, 3);
    lv_obj_set_flex_flow(c->opts, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(c->opts, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(c->opts, LV_SCROLLBAR_MODE_AUTO);
    /* Measured, not styled, and the measurement is the reason: on the 240x135 panel this list overflows by one
     * pixel (scroll bottom 1, scroll top 0). One pixel is enough for LVGL to call it scrollable and not enough
     * for a person to see, so a bar here - styled or not - is a sliver over a scroll that does not exist. The
     * fix is to take the pixel out of the layout, not to draw a bar over it, and that needs the box measured on
     * every panel rather than a four-line style. Until then the mode is inert in practice: nothing is hidden. */

    if (H >= 160) { rule(box); c->n_rules++; }
    c->footer = hb_label(box, "", HB_C_TXT2, hb_font_for_cell(g.face->micro.cell_h));
    lv_obj_set_width(c->footer, lv_pct(100));
    lv_label_set_long_mode(c->footer, LV_LABEL_LONG_DOT);
    /* In the column, with its height reserved by the layout below. Pinned to the
     * bottom of the frame instead, it drew over the rule that separates it from
     * the options and the rule cut through its glyphs. The box divides its own
     * height, so the footer cannot fall off the panel either way. */
    /* Exactly the line box: the footer label is one line of the micro face, and
     * two pixels of margin here cost the 135 px panel its second option row. */
    lv_obj_set_height(c->footer, (lv_coord_t)lh_micro);
    /* Progressive disclosure, by measured height: on a panel where the box only
     * gets 40 px, the strip and one option row are worth more than a footer that
     * pushes the row off the screen. Nothing is dropped silently - the option
     * counter still says how many there are. */
    if (bh < 46) lv_obj_add_flag(c->footer, LV_OBJ_FLAG_HIDDEN);
    s_last_box = box;
    return box;
}

lv_obj_t *hb_appbox_body(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->body) return NULL;
    c->body_used = true;
    c->body_visible = true;
    lv_obj_clear_flag(c->body, LV_OBJ_FLAG_HIDDEN);
    return c->body;
}

void hb_appbox_body_show(lv_obj_t *box, bool show)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->body) return;
    c->body_visible = show;
    if (show) {
        c->body_used = true;
        lv_obj_clear_flag(c->body, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(c->body, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_flex_grow(c->body, 0);
    }
}

void hb_appbox_options(lv_obj_t *box, const hb_opt_t *opts, uint8_t n)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->opts) return;
    if (n > HB_OPT_MAX) n = HB_OPT_MAX;
    lv_obj_clean(c->opts);
    c->n = n;
    if (n == 0) return;

    const lv_coord_t W = lv_display_get_horizontal_resolution(lv_obj_get_display(box));
    const lv_coord_t H = lv_display_get_vertical_resolution(lv_obj_get_display(box));
    hb_geo_out_t g;
    hb_geo((uint16_t)W, (uint16_t)H, &g);

    if (c->box_h < 70) lv_obj_add_flag(c->counter, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(c->counter, LV_OBJ_FLAG_HIDDEN);
    lv_group_t *grp = hb_ui_group();

    /* Rows at the body face when they fit, at the micro face when they only fit
     * that way, and scrolling when neither fits. The face is picked by measured
     * height, never by scaling a font: the design system has four sizes and a
     * screen picks one. */
    hb_faces_t tight = *g.face;
    tight.body = g.face->micro;
    hb_geo_out_t g_tight = g;
    g_tight.face = &tight;
    const lv_font_t *lf_body = hb_font_for_cell(g.face->body.cell_h);
    const lv_font_t *lf_micro = hb_font_for_cell(g.face->micro.cell_h);
    /* The same floor the toolkit draws rows with: the line box, never less. */
    const int32_t row_body = (int32_t)g.face->body.cell_h + 6 > (int32_t)lf_body->line_height + 2
                                 ? (int32_t)g.face->body.cell_h + 6 : (int32_t)lf_body->line_height + 2;
    const int32_t row_micro = (int32_t)g.face->micro.cell_h + 6 > (int32_t)lf_micro->line_height + 2
                                  ? (int32_t)g.face->micro.cell_h + 6 : (int32_t)lf_micro->line_height + 2;
    /* The counter is one line of the micro face, not a line plus two: on a
     * 135 px panel those two pixels were the difference between one option row
     * and two. */
    const int32_t counter_h = lv_obj_has_flag(c->counter, LV_OBJ_FLAG_HIDDEN)
                                  ? 0 : (int32_t)lf_micro->line_height;
    /* The label's ink sits one row below its box: a footer given exactly a line
     * drew its descenders on the frame's bottom border. Reserve the extra row. */
    const int32_t footer_h = lv_obj_has_flag(c->footer, LV_OBJ_FLAG_HIDDEN) ? 0
                                                                           : (int32_t)lf_micro->line_height;
    const int32_t pad = lv_obj_get_style_pad_top(c->box, 0) + lv_obj_get_style_pad_bottom(c->box, 0);
    const int32_t rules = (int32_t)c->n_rules;
    /* The gaps between the column's children are as real as the children: five
     * of them at 3 px is 15 px the options were being given twice, which pushed
     * the footer out of the frame and off the bottom of the panel. */
    int32_t kids = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(c->box); i++) {
        lv_obj_t *k = lv_obj_get_child(c->box, i);
        if (!lv_obj_has_flag(k, LV_OBJ_FLAG_HIDDEN)) kids++;
    }
    const int32_t gaps = kids > 1 ? (kids - 1) * (int32_t)lv_obj_get_style_pad_row(c->box, 0) : 0;
    /* Computed, not read: lv_obj_get_height returns layout coords, and a box that
     * has not been laid out yet reports zero for its own children. The strip
     * height is the one the strip was built with, so the two cannot disagree. */
    int32_t free_h = c->box_h - pad - c->strip_h - counter_h - footer_h - rules - gaps;
    if (free_h < 0) free_h = 0;
    /* The counter costs a line, and a 135 px panel has no line to spare: if
     * keeping it leaves the options under two whole rows it gives way. The count
     * is not lost - the action that holds the list carries it ("6 found") and the
     * footer speaks the state. Measured, not guessed: this asks what is left. */
    if (!lv_obj_has_flag(c->counter, LV_OBJ_FLAG_HIDDEN) && (free_h / row_micro) < 2) {
        lv_obj_add_flag(c->counter, LV_OBJ_FLAG_HIDDEN);
        const int32_t gaps2 = kids > 2 ? (kids - 2) * (int32_t)lv_obj_get_style_pad_row(c->box, 0) : 0;
        free_h = c->box_h - pad - c->strip_h - footer_h - rules - gaps2;
        if (free_h < 0) free_h = 0;
    }

    /* More rows beat bigger rows: on a 240 px panel the options are the thing a
     * person came to change, and five small rows say more than three large ones. */
    const bool use_micro = (int32_t)n * row_body > free_h;
    const hb_geo_out_t *gr = use_micro ? &g_tight : &g;
    const int32_t row_h = use_micro ? row_micro : row_body;
    c->row_h = (uint8_t)row_h;

    /* Explicit pixel heights rather than flex growth. A grow child whose own
     * height is content-sized keeps its content height, which drew the fourth
     * option row straight through the footer on the 170 px board. The box knows
     * its own height, so it divides it: strip, content, options, footer, and the
     * options get a whole number of rows so a half row is never drawn.
     *
     * Divided, then measured, because the division is an estimate and the layout is the
     * fact. The estimate came out five pixels long on the 320x240 board - the strip is
     * taller than the height it was built with because its icon is, and the box's border
     * takes a pixel at the top and the bottom, neither of which the arithmetic subtracts -
     * and on the 170x320 board the same five pixels, plus an options block measured against
     * a content region that had not been laid out yet, put the results page's footer
     * twenty-three pixels past its panel. So the estimate decides the font and how many rows
     * the options get; the heights come from the layout: with the content region at zero the
     * block below it sits at its highest possible place, and the room between the region's
     * top and that block is what the region really has. */
    const int32_t want = (int32_t)n * row_h;
    /* The options are the surface when there are many of them: content that would leave
     * them two rows of ten has taken the screen rather than shared it, and the app offers
     * it behind an action instead. With one or two options there is nothing to protect -
     * they take their rows, and the content region gets what is left down to one line. */
    const int32_t body_min = (n > 2) ? 3 * (int32_t)lf_micro->line_height + 12
                                     : (int32_t)lf_micro->line_height + 12;
    const bool body_wanted = c->body && c->body_used && c->body_visible;
    lv_obj_set_flex_grow(c->opts, 0);
    lv_obj_set_height(c->opts, (lv_coord_t)want);
    int32_t opts_h = want;
    if (body_wanted) {
        lv_obj_set_height(c->body, 0);
        lv_obj_update_layout(c->box);
        /* The first visible sibling below the content region: the counter when it is drawn,
         * the options otherwise. Read from the layout, not assumed, because the counter
         * gives way on a short panel. */
        lv_obj_t *below = NULL;
        bool after = false;
        for (uint32_t i = 0; i < lv_obj_get_child_count(c->box); i++) {
            lv_obj_t *k = lv_obj_get_child(c->box, i);
            if (k == c->body) { after = true; continue; }
            if (!after || lv_obj_has_flag(k, LV_OBJ_FLAG_HIDDEN)) continue;
            if (k == c->opts || k == c->counter) { below = k; break; }
        }
        int32_t room = 0;
        if (below) {
            lv_area_t ra, sa;
            lv_obj_get_coords(c->body, &ra);
            lv_obj_get_coords(below, &sa);
            room = (int32_t)sa.y1 - (int32_t)ra.y1 -
                   (int32_t)lv_obj_get_style_pad_row(c->box, 0);
        }
        if (room < body_min) {
            lv_obj_add_flag(c->body, LV_OBJ_FLAG_HIDDEN);
            opts_h = room > 0 ? room : 0;
        } else {
            lv_obj_clear_flag(c->body, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_flex_grow(c->body, 0);
            lv_obj_set_height(c->body, (lv_coord_t)room);
        }
    } else {
        if (c->body) lv_obj_add_flag(c->body, LV_OBJ_FLAG_HIDDEN);
        /* No content region: the options take the room the box has, measured the same way.
         * With the options at zero height the footer sits at its highest, and the rows get
         * the space above it in whole rows. The measurement wins in both directions: it is
         * the space that is really there, and taking it only when it was smaller left
         * sixteen dead pixels under the footer and an option row that would have fit. */
        if (c->footer && !lv_obj_has_flag(c->footer, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_set_height(c->opts, 0);
            lv_obj_update_layout(c->box);
            lv_area_t ba, oa;
            lv_obj_get_coords(c->box, &ba);
            lv_obj_get_coords(c->opts, &oa);
            const int32_t inner_bottom = (int32_t)ba.y2 - 1 -
                                         (int32_t)lv_obj_get_style_pad_bottom(c->box, 0);
            const int32_t room = inner_bottom - (int32_t)lv_obj_get_height(c->footer) -
                                 (int32_t)oa.y1 -
                                 (int32_t)lv_obj_get_style_pad_row(c->box, 0);
            if (room > 0) opts_h = room;
        }
    }
    opts_h = (opts_h / row_h) * row_h;
    lv_obj_set_height(c->opts, (lv_coord_t)opts_h);
    c->opts_h = opts_h;
    /* One pass at the end so the caller measures the box it will draw rather than the
     * estimate this function started from. */
    lv_obj_update_layout(c->box);

    for (uint8_t i = 0; i < n; i++) {
        const hb_opt_t *o = &opts[i];
        lv_obj_t *row = hb_row(c->opts, gr, o->key, o->value, false, lv_pct(100));
        if (!row) {
            /* c->n is the new count but this slot still holds the previous build's row
             * and key, and that row was freed by lv_obj_clean above. hb_appbox_set_value()
             * matches on the key and then writes through the row, so the next refresh that
             * asked for a key present in both lists wrote through freed memory (Q47). */
            c->rows[i] = NULL;
            c->keys[i] = NULL;
            c->kinds[i] = HB_OPT_READOUT;   // not focusable: nothing here to focus
            continue;
        }

        /* Colour carries the kind, so the surface reads as one control
         * vocabulary: an action is the accent, a value you can change is ink
         * with an accent value, a measurement is dim, and a refusal is alert. */
        uint32_t fg = HB_C_TXT, fg2 = HB_C_TXT2;
        switch (o->kind) {
        case HB_OPT_ACTION:  fg = HB_C_BLUE; fg2 = HB_C_BLUE; break;
        case HB_OPT_CHOICE:  fg = HB_C_TXT;  fg2 = HB_C_BLUE; break;
        case HB_OPT_TOGGLE:  fg = HB_C_TXT;  fg2 = HB_C_BLUE; break;
        case HB_OPT_READOUT: fg = HB_C_TXT2; fg2 = HB_C_TXT;  break;
        case HB_OPT_LOCKED:  fg = HB_C_TXT2; fg2 = HB_C_WARN; break;
        }
        hb_row_set_colors(row, fg, fg2);

        hb_opt_t *copy = (hb_opt_t *)lv_malloc(sizeof *copy);
        if (copy) {
            *copy = *o;
            lv_obj_add_event_cb(row, row_evt_cb, LV_EVENT_ALL, copy);
            lv_obj_add_event_cb(row, opt_free_cb, LV_EVENT_DELETE, copy);
        }
        if (o->kind != HB_OPT_READOUT && o->kind != HB_OPT_LOCKED)
            lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        if (grp) lv_group_add_obj(grp, row);

        c->rows[i] = row;
        c->keys[i] = o->key;
        c->kinds[i] = o->kind;
    }
    counter_update(box);

    /* First focusable row takes the focus, so a frame shows the surface in the
     * state a person meets it rather than in an unfocused state no one sees. */
    if (grp) {
        for (uint8_t i = 0; i < n; i++) {
            if (c->kinds[i] == HB_OPT_READOUT || c->kinds[i] == HB_OPT_LOCKED) continue;
            if (c->rows[i]) { lv_group_focus_obj(c->rows[i]); break; }
        }
    }
    counter_update(box);
    hb_appbox_fit_rows(box);
}

/* A panel that hands a list a 33 px window and expects the list to round itself to whole rows is two
 * objects that never compare notes: the box decides the body's height, the app's list decides its own, and
 * neither knows the other's arithmetic. This is the one place that knows both. A child of the body marked
 * LV_OBJ_FLAG_USER_4 is a row list, and it is given whole rows of the body's content box - measured after
 * the box has laid itself out, because the height the list ends up with is decided here and not by the
 * refresh that built its rows. */
void hb_appbox_fit_rows(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->body || lv_obj_has_flag(c->body, LV_OBJ_FLAG_HIDDEN)) return;
    lv_obj_update_layout(c->body);
    lv_area_t bc;
    lv_obj_get_content_coords(c->body, &bc);
    for (uint32_t i = 0; i < lv_obj_get_child_count(c->body); i++) {
        lv_obj_t *k = lv_obj_get_child(c->body, (int32_t)i);
        if (!k || !lv_obj_has_flag(k, LV_OBJ_FLAG_USER_4)) continue;
        /* The pitch is the list's own, never the toolkit's: hb_app_row_h() is a one-line
         * row, and the Wi-Fi results list draws two-line rows, so a pitch read from the
         * toolkit set a 24 px window over 36 px rows and the row's second line was cut
         * through the middle. Two rows give the pitch; a single row gives it with the
         * list's own gap. */
        const int32_t gap = (int32_t)lv_obj_get_style_pad_row(k, 0);
        int32_t pitch = 0;
        const uint32_t nk = lv_obj_get_child_count(k);
        if (nk >= 2) {
            lv_area_t a0, a1;
            lv_obj_get_coords(lv_obj_get_child(k, 0), &a0);
            lv_obj_get_coords(lv_obj_get_child(k, 1), &a1);
            pitch = (int32_t)a1.y1 - (int32_t)a0.y1;
        }
        if (pitch <= 0) {
            const int32_t rh = nk ? (int32_t)lv_obj_get_height(lv_obj_get_child(k, 0))
                                  : (int32_t)hb_app_row_h();
            pitch = rh + gap;
        }
        if (pitch <= gap) continue;
        lv_area_t ka;
        lv_obj_get_coords(k, &ka);
        const int32_t room = (int32_t)bc.y2 - (int32_t)ka.y1 + 1;
        /* Whole rows, counted as the rows that fit rather than as the room divided by a
         * pitch: n rows occupy n*pitch - gap, and dividing the room by the pitch loses a
         * row every time the room is between those two numbers. */
        if (room < pitch - gap) continue;
        const int32_t rows = (room + gap) / pitch;
        const int32_t want = rows * pitch - gap;
        if (want == (int32_t)lv_obj_get_height(k)) continue;
        lv_obj_set_flex_grow(k, 0);
        lv_obj_set_height(k, (lv_coord_t)want);
    }
}

/* The footer has one writer at a time, and the newest answer is the one on the glass. Two writers reach it in this
 * tree - the press handler that answers, and an app's own task recording a refusal for the next tick - so an app that
 * keeps a refusal pending must drop it when a press writes its own sentence, or the older fact lands on top of the
 * newer one (item 9b: a refused scan's footer overwrote "nothing to stop" from the press after it). */
void hb_appbox_footer(lv_obj_t *box, const char *text, uint32_t color)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->footer) return;
    const char *t = text ? text : "";
    /* A footer can carry a network name, and a network can be named in Arabic. The face and the setter are chosen from
     * the string: lv_label_set_text stores the bytes as they came, so an Arabic footer drawn that way shows isolated
     * letters rather than words. A Latin footer gets the face it already had and the same bytes, and the two setters
     * draw those identically - so nothing Latin changes.
     *
     * The footer's height follows the face it is given, because the Arabic face is 24 px of line where the pixel faces
     * are 8 to 12: a fixed height would cut the letters in half, and the box's own layout divides what is left, so the
     * rows give way rather than the sentence being clipped. */
    const lv_font_t *f = hb_font_for_text(t, lv_obj_get_style_text_font(c->footer, 0));
    lv_obj_set_style_text_font(c->footer, f, 0);
    if (lv_obj_get_height(c->footer) != f->line_height) lv_obj_set_height(c->footer, f->line_height);
    if (hb_text_is_arabic(t)) lv_label_set_text_fmt(c->footer, "%s", t);
    else lv_label_set_text(c->footer, t);
    lv_obj_set_style_text_color(c->footer, hb_hex(color), 0);
}

void hb_appbox_set_footer(lv_obj_t *box, const char *text, uint32_t color)
{
    hb_appbox_footer(box, text, color);
}

void hb_appbox_footer2(lv_obj_t *box, const char *wide, const char *narrow, uint32_t color)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->footer) return;
    /* Measured against the box's own width, not guessed from the panel: the
     * sentence has to end, and a sentence cut to "nothing is tran..." is worse
     * than a shorter sentence that does. */
    const int32_t pad = lv_obj_get_style_pad_left(c->box, 0) + lv_obj_get_style_pad_right(c->box, 0);
    const int32_t inner = (int32_t)lv_display_get_horizontal_resolution(NULL) - pad - 2;
    const lv_font_t *f = lv_obj_get_style_text_font(c->footer, 0);
    const char *use = wide;
    if (!use || !use[0] || (narrow && narrow[0] && text_width(use, f) > inner)) use = narrow;
    hb_appbox_footer(box, use, color);
}

void hb_appbox_set_value(lv_obj_t *box, const char *key, const char *value)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !key) return;
    for (uint8_t i = 0; i < c->n; i++) {
        if (c->rows[i] && c->keys[i] && strcmp(c->keys[i], key) == 0) {
            hb_row_set_value(c->rows[i], value);
            return;
        }
    }
}

/* The most recently built box. The app-layer harness needs a way to the surface an
 * app just built, and a caller that has to keep the pointer itself is a caller that
 * can forget to. */
lv_obj_t *hb_appbox_current(void)
{
    return s_last_box;
}

lv_obj_t *hb_appbox_option(lv_obj_t *box, uint8_t i)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->opts) return NULL;
    uint32_t n = lv_obj_get_child_count(c->opts);
    return i < n ? lv_obj_get_child(c->opts, (int32_t)i) : NULL;
}

const char *hb_appbox_get_value(lv_obj_t *box, const char *key)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !key) return "";
    for (uint8_t i = 0; i < c->n; i++)
        if (c->keys[i] && strcmp(c->keys[i], key) == 0)
            return hb_row_get_value(c->rows[i]);
    return "";
}

const char *hb_appbox_get_state(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    return (c && c->state) ? lv_label_get_text(c->state) : "";
}

/* What the box says it may touch, for the frame record: the slot's own word, not a
 * drawing of it, so a check can read the slot on every board (Q629, closed). */
const char *hb_appbox_get_scope(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    return (c && c->scope_text) ? c->scope_text : "";
}

const char *hb_appbox_get_footer(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    return (c && c->footer) ? lv_label_get_text(c->footer) : "";
}

/* Q629 (closed): the scope gives way, the mode does not.
 *
 * The strip has two slots: the scope chip (what the box may touch - LOCAL, Network read)
 * and the state label (what it is doing now - RX ONLY, STA). They were one slot's worth of
 * room and the app had filled both with its mode, so the mode was drawn twice where the
 * row was wide and once where the row was narrow. The rule written here is the one that
 * replaces both width tests: measure the two against the row they are drawn in, and if
 * they do not fit together the scope chip is hidden. A lab that does not say it is only
 * listening is worse than one that does not say what it may touch, so the mode is the fact
 * that stays, on every panel. */
static void strip_fit(box_ctx_t *c)
{
    if (!c || !c->state) return;
    const char *st = lv_label_get_text(c->state);
    if (!st || !st[0]) return;
    const lv_font_t *f = lv_obj_get_style_text_font(c->state, 0);
    const int32_t state_w = text_width(st, f);
    lv_obj_clear_flag(c->state, LV_OBJ_FLAG_HIDDEN);
    if (c->axes) {
        /* The two-line strip: the axes takes what the mode leaves. It is a share of the row
         * measured against the mode, not 82% chosen once. The row is the axes label's own
         * parent - measuring the label against itself gives its current width plus its
         * current width, which is how the first version of this set a 17 000 px label. */
        lv_obj_t *row = lv_obj_get_parent(c->axes);
        if (!row) return;
        const int32_t avail = (int32_t)lv_obj_get_content_width(row);
        if (avail <= 0) return;
        int32_t ax_w = avail - state_w - 6;
        if (ax_w < 24) ax_w = 24;
        if (ax_w > avail) ax_w = avail;
        lv_obj_set_width(c->axes, (lv_coord_t)ax_w);
        return;
    }
    if (!c->scope_chip) return;
    const int32_t avail = (int32_t)lv_obj_get_content_width(c->strip);
    int32_t need = (int32_t)lv_obj_get_width(c->scope_chip) + 4 + state_w;
    if (need > avail) lv_obj_add_flag(c->scope_chip, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(c->scope_chip, LV_OBJ_FLAG_HIDDEN);
}

void hb_appbox_set_state(lv_obj_t *box, const char *text, uint32_t color)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->state) return;
    lv_label_set_text(c->state, text ? text : "");
    lv_obj_set_style_text_color(c->state, hb_hex(color), 0);
    /* The row the two labels live in, not the whole box: a full layout pass here re-flows
     * the body and pushed the results page's footer five pixels past its panel. */
    lv_obj_update_layout(c->strip2 ? c->strip2 : c->strip);
    strip_fit(c);
}

int hb_appbox_height(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    return c ? (int)c->box_h : 0;
}
