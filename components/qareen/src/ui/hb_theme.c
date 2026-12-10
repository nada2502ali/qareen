#include "hb_theme.h"

/* The faces tools/gen_font.py writes: Montserrat at the two sizes the sheet uses and LVGL
 * does not ship. Declared here rather than in a header because nothing outside this file
 * chooses a face - that is the rule the rest of the tree follows too. */
extern const lv_font_t hb_font_montserrat_7;
extern const lv_font_t hb_font_montserrat_5;

/* One face for the whole UI: Montserrat. The 5x7 pixel faces this file used to declare
 * are gone - they drew 5 and S, 0 and O, 8 and B, 6 and b as the same shape at every size
 * they exist in, and a number read at a glance cannot be a coin toss against a letter
 * (G1 in check_layout.py measures it). The header here said "No Montserrat anywhere" for
 * as long as the code below returned Montserrat, with six dead Spleen externs between the
 * two statements (Q46). */

static hb_fonts_t s_f;
static lv_style_t s_card, s_card_sel;

const lv_font_t *hb_font_for_cell(uint8_t cell_h)
{
    // One face for the whole UI: Montserrat. The 5x7 pixel faces this used to
    // draw in render 5 and S, 0 and O, 8 and B, 6 and b as the same shape at
    // every size they exist in, and a number the user reads at a glance cannot
    // be a coin toss against a letter (G1 in check_layout.py measures it).
    switch (cell_h) {
    /* Two faces the tree generates for itself, because LVGL ships none at either size and the
     * approved sheet draws the launcher's card at 7.2 px and its line at 4.6 px. They are built
     * by tools/gen_font.py from the same Montserrat the rest of the UI uses, and committed as
     * src/ui/fonts/lv_font_montserrat_7.c and _5.c, so a size the sheet names is a face the
     * build actually has rather than the nearest one it happens to ship. */
    case 5:  return &hb_font_montserrat_5;
    case 7:  return &hb_font_montserrat_7;
    case 8:  return &lv_font_montserrat_10;
    case 10: return &lv_font_montserrat_12;
    case 12: return &lv_font_montserrat_14;
    case 14: return &lv_font_montserrat_16;
    case 23: return &lv_font_montserrat_24;
    case 30: return &lv_font_montserrat_28;
    case 60: return &lv_font_montserrat_28;
    default: return &lv_font_montserrat_14;
    }
}

const lv_font_t *hb_font_num(uint8_t cell_h)
{
    if (cell_h >= 22) return &lv_font_montserrat_24;
    if (cell_h >= 16) return &lv_font_montserrat_20;
    return &lv_font_montserrat_16;
}

lv_color_t hb_hex(uint32_t rgb) { return lv_color_hex(rgb); }

void hb_theme_init(void)
{
    s_f.f_xs  = &lv_font_montserrat_12;
    s_f.f_sm  = &lv_font_montserrat_14;
    s_f.f_md  = &lv_font_montserrat_14;
    s_f.f_lg  = &lv_font_montserrat_16;
    s_f.f_xl  = &lv_font_montserrat_24;
    s_f.f_xxl = &lv_font_montserrat_28;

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
