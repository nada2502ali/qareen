#include "hb_apps.h"
#include "hb_theme.h"
#include <string.h>

lv_obj_t *hb_app_panel(lv_obj_t *parent, const char *title, int h)
{
    lv_obj_t *c = hb_card(parent, lv_pct(100), h, false);
    // A panel asked for 148 px on a 135 px board used to keep its 148 and draw
    // its last line below the panel, off the screen: the page looked finished and
    // had silently dropped a fact. The requested height is a wish; the panel may
    // not exceed what the workspace has, and on a short board it spends 4 px on
    // padding rather than 12.
    const lv_coord_t dh = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    lv_obj_set_style_max_height(c, lv_pct(100), 0);
    lv_obj_set_style_pad_all(c, dh < 200 ? 3 : 12, 0);
    if (title) hb_label(c, title, HB_C_TXT2, hb_fonts()->f_xs);
    return c;
}

lv_obj_t *hb_app_row(lv_obj_t *parent, const char *left, const char *right, uint32_t color)
{
    lv_obj_t *r = lv_obj_create(parent);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), 26);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_LINE), 0);
    // Both cells are content-sized inside a space-between row, so a long name
    // used to be laid out into its own value: two strings in one box. The name
    // shortens with a dot instead.
    lv_obj_t *l = hb_label(r, left, HB_C_TXT, hb_fonts()->f_sm);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_flex_grow(l, 1);
    lv_obj_set_style_pad_right(l, 8, 0);
    hb_label(r, right, color, hb_fonts()->f_sm);
    return r;
}

lv_obj_t *hb_app_note(lv_obj_t *parent, const char *text, uint32_t color)
{
    lv_obj_t *l = hb_label(parent, text, color, hb_fonts()->f_xs);
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    return l;
}
