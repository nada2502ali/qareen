#include "hb_apps.h"
#include "hb_theme.h"
#include <string.h>

lv_obj_t *hb_app_panel(lv_obj_t *parent, const char *title, int h)
{
    lv_obj_t *c = hb_card(parent, lv_pct(100), h, false);
    lv_obj_set_style_pad_all(c, 12, 0);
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
    hb_label(r, left, HB_C_TXT, hb_fonts()->f_sm);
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
