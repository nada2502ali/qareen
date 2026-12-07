#include "hb_apps.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_event.h"
#include <stdio.h>

static lv_obj_t *s_body;

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    const hb_sys_state_t *st = hb_sys_state();
    char b[48];
    snprintf(b, sizeof(b), "%.1f C", (double)st->cpu_temp_c);
    hb_app_row(s_body, "SoC temperature", b, st->cpu_temp_c > 60 ? HB_C_DANGER : HB_C_TXT);
    // Two rows rather than one long value: "34%  (214 KB free)" does not fit a
    // 240 px row beside its own name, and a value that wraps is a value clipped by
    // the row it sits in. The percentage keeps the row, the figure gets its own.
    snprintf(b, sizeof(b), "%d%%", st->ram_pct);
    hb_app_row(s_body, "Internal RAM", b, st->ram_pct > 80 ? HB_C_WARN : HB_C_TXT);
    snprintf(b, sizeof(b), "%lu KB", (unsigned long)st->ram_free_kb);
    hb_app_row(s_body, "RAM free", b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu KB", (unsigned long)st->psram_free_kb);
    hb_app_row(s_body, "PSRAM free", b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%d%%", st->storage_pct);
    hb_app_row(s_body, "Storage used", b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu s", (unsigned long)st->uptime_s);
    hb_app_row(s_body, "Uptime", b, HB_C_TXT2);
    static const char *M[3] = { "idle", "scan", "monitor" };
    snprintf(b, sizeof(b), "%s%s%s", M[hb_hal_radio_mode()],
             hb_hal_radio_owner()[0] ? " / " : "", hb_hal_radio_owner());
    hb_app_row(s_body, "Radio", b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_event_dropped());
    hb_app_row(s_body, "Events dropped", b, hb_event_dropped() ? HB_C_WARN : HB_C_TXT2);
}

static void refresh_cb(lv_event_t *e) { (void)e; refresh(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape: the body takes what the
    // bar leaves and scrolls, instead of a number measured on one board.
    const int region = hb_app_region_h();
    const int bar_h = 44;
    int body_h = region - bar_h - 16;
    const int lh = hb_fonts()->f_xs->line_height;
    if (body_h < 3 * lh) body_h = 3 * lh;
    // Whole lines only: a body ending mid-line shows half of the row below it.
    body_h = (body_h / lh) * lh;
    lv_obj_t *p = hb_app_panel(parent, "SYSTEM", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 1, 0);
    s_body = body;
    lv_obj_t *bar = hb_app_panel(parent, NULL, bar_h);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    hb_button(bar, "REFRESH", HB_C_BLUE, refresh_cb, NULL);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "monitor", .name = "System Monitor", .summary = "Thermals, memory, radio mode",
    .cat = HB_CAT_DEFENSIVE, .perms = 0, .icon = "monitor", .view = view,
};

void hb_app_monitor_register(void) { hb_app_register(&APP); }
