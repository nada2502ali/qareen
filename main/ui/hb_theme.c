#include "hb_theme.h"

/* Spleen, converted from the design package's outlines with lv_font_conv.
 * One object per cell height used by hb_faces[]. No Montserrat anywhere. */
extern const lv_font_t hb_font_5x8;
extern const lv_font_t hb_font_6x12;
extern const lv_font_t hb_font_8x16;
extern const lv_font_t hb_font_12x24;
extern const lv_font_t hb_font_16x32;
extern const lv_font_t hb_font_32x64;

static hb_fonts_t s_f;
static lv_style_t s_card, s_card_sel;

const lv_font_t *hb_font_for_cell(uint8_t cell_h)
{
    switch (cell_h) {
    case 10: return &hb_font_5x8;   /* micro, 8x16 outline at 10 px */
    case 12: return &hb_font_6x12;
    case 14: return &hb_font_8x16;
    case 23: return &hb_font_12x24;
    case 30: return &hb_font_16x32;
    case 60: return &hb_font_32x64;
    default: return &hb_font_6x12;
    }
}

lv_color_t hb_hex(uint32_t rgb) { return lv_color_hex(rgb); }

void hb_theme_init(void)
{
    s_f.f_xs  = &hb_font_5x8;
    s_f.f_sm  = &hb_font_6x12;
    s_f.f_md  = &hb_font_6x12;
    s_f.f_lg  = &hb_font_8x16;
    s_f.f_xl  = &hb_font_12x24;
    s_f.f_xxl = &hb_font_16x32;

    // SIGNAL draws no boxes: a cell is paper plus one hairline rule under it, and
    // the single accent marks only the active thing.
    lv_style_init(&s_card);
    lv_style_set_bg_opa(&s_card, LV_OPA_TRANSP);
    lv_style_set_radius(&s_card, 0);
    lv_style_set_border_width(&s_card, HB_RULE);
    lv_style_set_border_side(&s_card, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_border_color(&s_card, hb_hex(HB_C_LINE));
    lv_style_set_pad_all(&s_card, 0);
    lv_style_set_shadow_width(&s_card, 0);

    lv_style_init(&s_card_sel);
    lv_style_set_border_width(&s_card_sel, HB_RULE);
    lv_style_set_border_side(&s_card_sel, LV_BORDER_SIDE_LEFT);
    lv_style_set_border_color(&s_card_sel, hb_hex(HB_C_BLUE));
    lv_style_set_shadow_width(&s_card_sel, 0);
}

const hb_fonts_t *hb_fonts(void) { return &s_f; }

void hb_theme_card(lv_obj_t *obj, bool selected)
{
    lv_obj_add_style(obj, &s_card, 0);
    if (selected) lv_obj_add_style(obj, &s_card_sel, 0);
}

void hb_theme_label(lv_obj_t *label, uint32_t color, const lv_font_t *font)
{
    lv_obj_set_style_text_color(label, hb_hex(color), 0);
    if (font) lv_obj_set_style_text_font(label, font, 0);
}

const hb_geo_t *hb_geo_for(uint16_t w, uint16_t h)
{
    uint16_t short_side = w < h ? w : h;
    for (size_t i = 0; i < HB_GEO_CLASS_COUNT; i++)
        if (short_side <= hb_geo_class[i].short_max) return &hb_geo_class[i];
    return &hb_geo_class[HB_GEO_CLASS_COUNT - 1];
}
