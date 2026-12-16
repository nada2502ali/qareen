#include "hb_apps.h"
#include "hb_fmt.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_event.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>

static lv_obj_t *s_body;
static lv_obj_t *s_page;
static lv_obj_t *s_parent;

/* Q302 closed: every figure on this page goes through hb_stat_fmt, so a value the HAL could not read is drawn as --
 * and a value that came from the board profile is marked ~. The page used to print the number whatever its
 * source was, which turned "nothing was read" and "this is what the profile says" into the same digits as a
 * measurement. The colour follows the source too: a figure nobody measured is not coloured as if it were. */
static void stat_row(const char *label, hb_stat_src_t src, const char *value, uint32_t colour)
{
    char f[48];
    hb_sheet_row_static(s_body, label, NULL, hb_stat_fmt(src, value, f, sizeof f),
                 src == HB_SRC_MEASURED ? colour : HB_C_TXT2, false);
}

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    /* Q306: one shape for the whole page. Each row used to decide alone whether its pair fitted, so on a 170 px
     * panel "SoC temperature" put its value underneath while "RAM free" kept it beside - same page, same row
     * type, two shapes. The widest value each row can draw is what the decision is made from, not the value it
     * happens to hold now, so a page cannot change shape between refreshes. */
    /* Q306's table is gone with the rows it shaped: it existed because each app row decided alone whether its pair
     * fitted and the page drew two shapes for one row type. A sheet row puts the value at the right edge or not at all,
     * so there is one shape to choose. */
    const hb_sys_state_t *st = hb_sys_state();
    char b[48], tnum[12];
    hb_fmt_dec(tnum, sizeof tnum, st->cpu_temp_c, 1);   /* Q843: no %f on the device */
    snprintf(b, sizeof(b), "%s C", tnum);
    stat_row("SoC temperature", st->temp_src, b, st->cpu_temp_c > 60 ? HB_C_DANGER : HB_C_TXT);
    // Two rows rather than one long value: "34%  (214 KB free)" does not fit a
    // 240 px row beside its own name, and a value that wraps is a value clipped by
    // the row it sits in. The percentage keeps the row, the figure gets its own.
    snprintf(b, sizeof(b), "%d%%", st->ram_pct);
    stat_row("Internal RAM", st->ram_src, b, st->ram_pct > 80 ? HB_C_WARN : HB_C_TXT);
    snprintf(b, sizeof(b), "%lu KB", (unsigned long)st->ram_free_kb);
    stat_row("RAM free", st->ram_src, b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu KB", (unsigned long)st->psram_free_kb);
    stat_row("PSRAM free", st->ram_src, b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%d%%", st->storage_pct);
    stat_row("Storage used", st->storage_src, b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu s", (unsigned long)st->uptime_s);
    hb_sheet_row_static(s_body, "Uptime", NULL, b, HB_C_TXT2, false);
    snprintf(b, sizeof(b), "%s%s%s", hb_radio_mode_name((hb_radio_mode_t)hb_hal_radio_mode()),
             hb_hal_radio_owner()[0] ? " / " : "", hb_hal_radio_owner());
    hb_sheet_row_static(s_body, "Radio", NULL, b, HB_C_TXT2, false);
    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_event_dropped());
    hb_sheet_row_static(s_body, "Events dropped", NULL, b, hb_event_dropped() ? HB_C_WARN : HB_C_TXT2, false);
}

static void page_fill(void);

/* The same press defect the sensors page carried: refresh() cleans the body and redraws the readings, and REFRESH is
 * added after it, so pressing it deleted the row and left a page that could not be refreshed twice. A press rebuilds
 * the page instead. */
static void refresh_cb(lv_event_t *e) { (void)e; page_fill(); }

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    const hb_sys_state_t *st = hb_sys_state();

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > SYSTEM > MONITOR", "SYSTEM",
                        st->cpu_temp_c > 60 ? "HOT" : "NOMINAL");
    s_page = pg.page;
    s_body = pg.body;
    refresh();
    {
        lv_obj_t *r = hb_sheet_row(s_body, "REFRESH", "Read every figure again", "PRESS", HB_C_BLUE, true);
        if (r) { lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(r, refresh_cb, LV_EVENT_CLICKED, NULL); }
    }
    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place((lv_display_get_vertical_resolution(NULL) - HB_STRIP_H) >= 200 ? "row" : "");
    s_parent = parent;
    page_fill();
    return s_page;
}

static const hb_app_t APP = {
    .id = "monitor", .name = "Monitor", .summary = "Thermals, memory, storage, radio",
    .cat = HB_CAT_DEFENSIVE, .perms = 0, .icon = "monitor", .view = view,
};

void hb_app_monitor_register(void) { hb_app_register(&APP); }
