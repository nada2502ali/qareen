#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_screens.h"
#include "hb_ui.h"

static lv_obj_t *s_page;

/* The page's own state: whether the front end is on this board. The head carries it as the page's word, and the first
 * row carries the sentence - the same fact in the two places the sheet gives it, not twice in one place. */
static bool s_present;

static void page_fill(lv_obj_t *parent)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);

    s_present = hb_hal_ir_present();
    /* The 18 Dec audit, item 12: this page said "not present" and the head word "NO FRONT END" from a constant false,
     * on the one board whose manifest claims an IR part - so it told the operator their hardware was missing when the
     * truth is that this build has no driver for it. Those are different repairs and only one of them is the device's
     * fault. Nothing probed the part, so the page may not say whether it is there; what it can say is what is missing
     * here, which is the driver. */
    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, parent, "QAREEN > RADIO > IR", "INFRARED", s_present ? "FRONT END" : "NO DRIVER");
    s_page = pg.page;
    lv_obj_t *body = pg.body;

    hb_sheet_row_static(body, "FRONT END", "Whether this build can use the receiver",
                 s_present ? "detected" : "no driver in this build",
                 s_present ? HB_C_OK : HB_C_DISABLED, false);
    hb_sheet_row_static(body, "CAPTURE", "Reading a remote's frames", "driver pending", HB_C_DISABLED, false);
    hb_sheet_row_static(body, "TRANSMIT", "Sending a frame", "driver pending", HB_C_DISABLED, false);

    {
        lv_obj_t *w = hb_label(body, "Nothing has probed the receiver, so this page does not say whether the board "
                                     "carries one. What is missing is the driver: the RMT encoder lands with the "
                                     "hardware bench test.", HB_C_TXT2, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(w, lv_pct(100));
        lv_obj_set_style_pad_left(w, 2, 0);
        lv_obj_set_style_pad_top(w, 2, 0);
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    page_fill(parent);
    return s_page;
}

static const hb_app_t APP = {
    .id = "ir", .name = "IR", .summary = "Infrared front end; transmit not implemented",
    .cat = HB_CAT_RADIO, .perms = HB_PERM_HW_IR, .icon = "ir", .view = view,
};

hb_result_t hb_app_ir_register(void) { return hb_app_register(&APP); }
