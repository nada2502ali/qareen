#include "hb_appbox.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_ui.h"
#include "hb_hal.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define HB_OPT_MAX 12

typedef struct {
    lv_obj_t *box, *strip, *body, *opts, *counter, *footer, *state;
    int32_t box_h, opts_h;
    uint8_t row_h;
    bool body_used;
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
    const lv_coord_t pad = small ? 3 : 6;

    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    /* The workspace still carries the previous page's size when a view is
     * built, so its own height is the wrong question. The page resolves the
     * workspace height the same way every time; ask that, and the box gets a
     * definite height before it lays out ten option rows. */
    lv_coord_t bh = (lv_coord_t)hb_ui_workspace_height();
    if (bh <= 0) bh = (lv_coord_t)(H - 34 - 52);
    lv_obj_set_size(box, lv_pct(100), bh);
    lv_obj_set_style_bg_color(box, hb_hex(HB_C_SURF), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_border_color(box, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_radius(box, 0, 0);
    lv_obj_set_style_pad_all(box, pad, 0);
    lv_obj_set_style_pad_row(box, small ? 2 : 3, 0);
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
     * scope word is the box's own statement, not a claim badge; the page header
     * above already carries the claim state, and one vocabulary per place is
     * what stops a reader taking a category for a verdict. */
    lv_obj_t *strip = lv_obj_create(box);
    c->strip = strip;
    lv_obj_remove_style_all(strip);
    lv_obj_set_size(strip, lv_pct(100), bh < 70 ? g.face->micro.cell_h + 2 : g.face->body.cell_h + 4);
    lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(strip, small ? 4 : 6, 0);
    lv_obj_clear_flag(strip, LV_OBJ_FLAG_SCROLLABLE);

    if (icon_key && icon_key[0])
        hb_icon(strip, hb_icon_from_key(icon_key), small ? 8 : 16, HB_C_TXT2);

    if (scope && scope[0]) {
        lv_obj_t *chip = lv_obj_create(strip);
        lv_obj_remove_style_all(chip);
        lv_obj_set_size(chip, LV_SIZE_CONTENT, g.face->micro.cell_h + 2);
        lv_obj_set_style_border_width(chip, 1, 0);
        lv_obj_set_style_border_color(chip, hb_hex(HB_C_LINE), 0);
        lv_obj_set_style_pad_hor(chip, 4, 0);
        lv_obj_set_style_pad_ver(chip, 0, 0);
        lv_obj_clear_flag(chip, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_flow(chip, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        hb_label(chip, scope, HB_C_TXT2, hb_font_for_cell(g.face->micro.cell_h));
    }

    /* Fixture data says so on the frame. A value that came from a test harness
     * and a value that came from a radio look identical on a screen, which is
     * exactly why this tag is drawn by the product and not by the harness. */
    if (hb_hal_simulated()) {
        lv_obj_t *sim = lv_obj_create(strip);
        lv_obj_remove_style_all(sim);
        lv_obj_set_size(sim, LV_SIZE_CONTENT, g.face->micro.cell_h + 2);
        lv_obj_set_style_border_width(sim, 1, 0);
        lv_obj_set_style_border_color(sim, hb_hex(HB_C_WARN), 0);
        lv_obj_set_style_pad_hor(sim, 4, 0);
        lv_obj_clear_flag(sim, LV_OBJ_FLAG_SCROLLABLE);
        hb_label(sim, "SIM", HB_C_WARN, hb_font_for_cell(g.face->micro.cell_h));
    }

    c->state = hb_label(strip, "", HB_C_TXT2, hb_font_for_cell(g.face->micro.cell_h));
    lv_obj_set_style_pad_left(c->state, 4, 0);
    // 170 px holds an icon, a scope chip and one word; a second word is what
    // pushed the strip into itself, so on a narrow panel the state goes first.
    if (W < 240) lv_obj_add_flag(c->state, LV_OBJ_FLAG_HIDDEN);

    rule(box);

    /* The content region exists from the start so the column order is fixed:
     * strip, body, options, footer. It is hidden until the app asks for it. */
    c->body = lv_obj_create(box);
    lv_obj_remove_style_all(c->body);
    lv_obj_set_width(c->body, lv_pct(100));
    lv_obj_set_flex_grow(c->body, 3);
    lv_obj_set_flex_flow(c->body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(c->body, 2, 0);
    lv_obj_add_flag(c->body, LV_OBJ_FLAG_HIDDEN);

    c->counter = hb_label(box, "OPTIONS", HB_C_TXT2, hb_font_for_cell(g.face->micro.cell_h));
    lv_obj_add_flag(c->counter, LV_OBJ_FLAG_HIDDEN);

    c->opts = lv_obj_create(box);
    lv_obj_remove_style_all(c->opts);
    lv_obj_set_width(c->opts, lv_pct(100));
    lv_obj_set_flex_grow(c->opts, 3);
    lv_obj_set_flex_flow(c->opts, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(c->opts, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(c->opts, LV_SCROLLBAR_MODE_AUTO);

    rule(box);
    c->footer = hb_label(box, "", HB_C_TXT2, hb_font_for_cell(g.face->micro.cell_h));
    lv_obj_set_width(c->footer, lv_pct(100));
    lv_label_set_long_mode(c->footer, LV_LABEL_LONG_DOT);
    /* Pinned to the bottom of the frame rather than placed in the column: the
     * footer is the box's last word and it must not be the thing that falls off
     * the panel when the options list is long. */
    lv_obj_add_flag(c->footer, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_align(c->footer, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    /* Progressive disclosure, by measured height: on a panel where the box only
     * gets 40 px, the strip and one option row are worth more than a footer that
     * pushes the row off the screen. Nothing is dropped silently - the option
     * counter still says how many there are. */
    if (bh < 46) lv_obj_add_flag(c->footer, LV_OBJ_FLAG_HIDDEN);
    return box;
}

lv_obj_t *hb_appbox_body(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->body) return NULL;
    lv_obj_clear_flag(c->body, LV_OBJ_FLAG_HIDDEN);
    c->body_used = true;
    return c->body;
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
    /* Under 70 px there is no honest way to show content and options in one
     * frame: the options are the thing a person came to change, so the content
     * region gives up its share rather than leaving both at two rows each. */
    if (c->box_h < 70 && c->body) {
        lv_obj_add_flag(c->body, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_flex_grow(c->body, 0);
    }
    lv_group_t *grp = hb_ui_group();

    /* Rows at the body face when they fit, at the micro face when they only fit
     * that way, and scrolling when neither fits. The face is picked by measured
     * height, never by scaling a font: the design system has four sizes and a
     * screen picks one. */
    hb_faces_t tight = *g.face;
    tight.body = g.face->micro;
    hb_geo_out_t g_tight = g;
    g_tight.face = &tight;
    const int32_t fixed = (int32_t)g.face->body.cell_h + 4 + (int32_t)g.face->micro.cell_h +
                          (int32_t)g.face->micro.cell_h + 3;
    int32_t avail = c->box_h - fixed - (c->body_used ? (c->box_h * 2) / 5 : 0);
    const int32_t need_body = (int32_t)n * (g.face->body.cell_h + 6);
    const int32_t need_micro = (int32_t)n * (g.face->micro.cell_h + 6);
    const bool use_micro = (need_body > avail) && (need_micro <= avail);
    const hb_geo_out_t *gr = use_micro ? &g_tight : &g;
    c->row_h = (uint8_t)(gr->face->body.cell_h + 6);

    /* Explicit pixel heights rather than flex growth. A grow child whose own
     * height is content-sized keeps its content height, which drew the fourth
     * option row straight through the footer on the 170 px board. The box knows
     * its own height, so it can divide it: strip, content, options, footer, and
     * the options get a whole number of rows so a half row is never drawn. */
    {
        const int32_t pad = lv_obj_get_style_pad_top(c->box, 0) + lv_obj_get_style_pad_bottom(c->box, 0);
        /* Computed, not read: lv_obj_get_height returns layout coords, and a
         * box that has not been laid out yet reports zero for its own children.
         * That read zero here and handed the options twelve extra pixels. */
        const int32_t strip_h = (c->box_h < 70) ? (int32_t)g.face->micro.cell_h + 2
                                                : (int32_t)g.face->body.cell_h + 4;
        /* Reserved, not measured: the footer and the counter are given their
         * text after the options are built, so measuring them here read zero and
         * the last option row was drawn where the footer then landed. */
        const int32_t line_h = (int32_t)g.face->micro.cell_h + 2;
        const int32_t counter_h = lv_obj_has_flag(c->counter, LV_OBJ_FLAG_HIDDEN) ? 0 : line_h;
        const int32_t footer_h = lv_obj_has_flag(c->footer, LV_OBJ_FLAG_HIDDEN) ? 0 : line_h;
        const int32_t rules = 2;
        int32_t free_h = c->box_h - pad - strip_h - counter_h - footer_h - rules;
        if (free_h < 0) free_h = 0;
        int32_t opts_h;
        if (c->body_used && !lv_obj_has_flag(c->body, LV_OBJ_FLAG_HIDDEN)) {
            const int32_t body_h = free_h / 3;
            opts_h = free_h - body_h;
            lv_obj_set_height(c->body, (lv_coord_t)body_h);
            lv_obj_set_flex_grow(c->body, 0);
        } else {
            opts_h = free_h;
        }
        opts_h = (opts_h / (int32_t)c->row_h) * (int32_t)c->row_h;
        lv_obj_set_height(c->opts, (lv_coord_t)opts_h);
        lv_obj_set_flex_grow(c->opts, 0);
        c->opts_h = (int32_t)opts_h;
        if (getenv("HB_APPBOX_DEBUG")) fprintf(stderr,
            "appbox: box_h %d pad %d strip %d counter %d footer %d free %d opts %d row %d body %d\n",
            (int)c->box_h, (int)pad, (int)strip_h, (int)counter_h, (int)footer_h,
            (int)free_h, (int)opts_h, (int)c->row_h,
            (int)(c->body ? lv_obj_get_height(c->body) : 0));
    }

    for (uint8_t i = 0; i < n; i++) {
        const hb_opt_t *o = &opts[i];
        lv_obj_t *row = hb_row(c->opts, gr, o->key, o->value, false, lv_pct(100));
        if (!row) continue;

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
}

void hb_appbox_footer(lv_obj_t *box, const char *text, uint32_t color)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->footer) return;
    lv_label_set_text(c->footer, text ? text : "");
    lv_obj_set_style_text_color(c->footer, hb_hex(color), 0);
}

void hb_appbox_set_footer(lv_obj_t *box, const char *text, uint32_t color)
{
    hb_appbox_footer(box, text, color);
}

void hb_appbox_set_value(lv_obj_t *box, const char *key, const char *value)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !key) return;
    for (uint8_t i = 0; i < c->n; i++) {
        if (c->keys[i] && strcmp(c->keys[i], key) == 0) {
            hb_row_set_value(c->rows[i], value);
            return;
        }
    }
}

void hb_appbox_set_state(lv_obj_t *box, const char *text, uint32_t color)
{
    box_ctx_t *c = ctx_of(box);
    if (!c || !c->state) return;
    lv_label_set_text(c->state, text ? text : "");
    lv_obj_set_style_text_color(c->state, hb_hex(color), 0);
}

int hb_appbox_height(lv_obj_t *box)
{
    box_ctx_t *c = ctx_of(box);
    return c ? (int)c->box_h : 0;
}
