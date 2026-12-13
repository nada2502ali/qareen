#include "hb_apps.h"
#include "hb_fmt.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_event.h"
#include <stdio.h>

static lv_obj_t *s_body;

/* Q302 closed: every figure on this page goes through hb_stat_fmt, so a value the HAL could not read is drawn as --
 * and a value that came from the board profile is marked ~. The page used to print the number whatever its
 * source was, which turned "nothing was read" and "this is what the profile says" into the same digits as a
 * measurement. The colour follows the source too: a figure nobody measured is not coloured as if it were. */
static void stat_row(const char *label, hb_stat_src_t src, const char *value, uint32_t colour)
{
    char f[48];
    hb_app_row(s_body, label, hb_stat_fmt(src, value, f, sizeof f),
               src == HB_SRC_MEASURED ? colour : HB_C_TXT2);
}

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    /* Q306: one shape for the whole page. Each row used to decide alone whether its pair fitted, so on a 170 px
     * panel "SoC temperature" put its value underneath while "RAM free" kept it beside - same page, same row
     * type, two shapes. The widest value each row can draw is what the decision is made from, not the value it
     * happens to hold now, so a page cannot change shape between refreshes. */
    {
        static const char *const pairs[] = {
            "SoC temperature", "~000.0 C",
            "Internal RAM",    "~000%",
            "RAM free",        "~000000 KB",
            "PSRAM free",      "~000000 KB",
            "Storage used",    "~000%",
            "Uptime",          "~0000000 s",
            "Radio",           "~sub-ghz / owner",
            "Events dropped",  "~0000",
        };
        hb_app_rows_fit(s_body, pairs, sizeof pairs / sizeof pairs[0] / 2);
    }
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
    hb_app_row(s_body, "Uptime", b, HB_C_TXT2);
    snprintf(b, sizeof(b), "%s%s%s", hb_radio_mode_name((hb_radio_mode_t)hb_hal_radio_mode()),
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
    // The bar is built first so its height is measured, not assumed: a bar sized
    // to a number is a number the body was then sized around.
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button(bar, "REFRESH", HB_C_BLUE, refresh_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "SYSTEM", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 1, 0);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "monitor", .name = "Monitor", .summary = "Thermals, memory, storage, radio",
    .cat = HB_CAT_DEFENSIVE, .perms = 0, .icon = "monitor", .view = view,
};

void hb_app_monitor_register(void) { hb_app_register(&APP); }
