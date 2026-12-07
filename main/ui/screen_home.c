#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_app.h"
#include "hb_sys.h"
#include "hb_scope.h"
#include "hb_log.h"
#include <stdio.h>
#include <string.h>

static lv_obj_t *s_grid;

static void card_clicked(lv_event_t *e)
{
    const char *id = (const char *)lv_event_get_user_data(e);
    extern void hb_ui_open_app(const char *id);
    hb_ui_open_app(id);
}

static void add_stat(lv_obj_t *row, const char *label, const char *value, int pct, uint32_t color)
{
    lv_obj_t *g = hb_gauge(row, 186, label, value, pct, color);
    (void)g;
}

void hb_screen_home_build(lv_obj_t *parent)
{
    const hb_fonts_t *f = hb_fonts();
    const hb_sys_state_t *st = hb_sys_state();
    lv_obj_set_style_pad_all(parent, 14, 0);
    lv_obj_set_style_pad_row(parent, 10, 0);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(parent, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_ACTIVE);

    // hero: identity + mission state
    lv_obj_t *hero = lv_obj_create(parent);
    lv_obj_remove_style_all(hero);
    lv_obj_set_size(hero, lv_pct(100), 62);
    lv_obj_set_flex_flow(hero, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(hero, 10, 0);
    lv_obj_clear_flag(hero, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *id = hb_card(hero, 380, 62, false);
    lv_obj_set_style_pad_all(id, 10, 0);
    hb_label(id, "DEVICE", HB_C_TXT2, f->f_xs);
    lv_obj_t *idv = hb_label(id, st->device_id, HB_C_TXT, f->f_lg);
    lv_obj_align(idv, LV_ALIGN_TOP_LEFT, 0, 16);
    lv_obj_t *prof = hb_chip(id, st->profile, HB_C_BLUE);
    lv_obj_align(prof, LV_ALIGN_TOP_RIGHT, 0, 2);

    lv_obj_t *mis = hb_card(hero, 380, 62, hb_scope_confirmed());
    lv_obj_set_style_pad_all(mis, 10, 0);
    hb_label(mis, "MISSION SCOPE", HB_C_TXT2, f->f_xs);
    const hb_scope_t *sc = hb_scope_current();
    const char *state = hb_scope_confirmed() ? "CONFIRMED" : (hb_scope_active() ? "AWAITING CONFIRM" : "NO SCOPE");
    uint32_t col = hb_scope_confirmed() ? HB_C_OK : (hb_scope_active() ? HB_C_WARN : HB_C_DISABLED);
    lv_obj_t *sv = hb_label(mis, state, col, f->f_md);
    lv_obj_align(sv, LV_ALIGN_TOP_LEFT, 0, 18);
    char target[40];
    snprintf(target, sizeof(target), "%s", hb_scope_active() ? sc->cidr : "gated apps stay locked");
    lv_obj_t *tv = hb_label(mis, target, HB_C_TXT2, f->f_xs);
    lv_obj_align(tv, LV_ALIGN_TOP_RIGHT, 0, 22);

    // system gauges
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), 74);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row, 10, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    char buf[16];
    snprintf(buf, sizeof(buf), "%.0f \xC2\xB0" "C", (double)st->cpu_temp_c);
    add_stat(row, "SOC TEMP", buf, (int)(st->cpu_temp_c), st->cpu_temp_c > 60 ? HB_C_DANGER : HB_C_CYAN);
    snprintf(buf, sizeof(buf), "%d%%", st->ram_pct);
    add_stat(row, "MEMORY", buf, st->ram_pct, HB_C_BLUE);
    snprintf(buf, sizeof(buf), "%d%%", st->storage_pct);
    add_stat(row, "STORAGE", buf, st->storage_pct, HB_C_BLUE);
    snprintf(buf, sizeof(buf), "%d%%", st->battery_pct);
    add_stat(row, "BATTERY", buf, st->battery_pct, st->battery_pct > 30 ? HB_C_OK : HB_C_WARN);

    // applications
    lv_obj_t *hdr = lv_obj_create(parent);
    lv_obj_remove_style_all(hdr);
    lv_obj_set_size(hdr, lv_pct(100), 22);
    lv_obj_set_flex_flow(hdr, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(hdr, LV_OBJ_FLAG_SCROLLABLE);
    hb_label(hdr, "APPLICATIONS", HB_C_TXT2, f->f_xs);
    char cnt[24];
    snprintf(cnt, sizeof(cnt), "%u INSTALLED", (unsigned)hb_app_count());
    hb_label(hdr, cnt, HB_C_DISABLED, f->f_xs);

    s_grid = lv_obj_create(parent);
    lv_obj_remove_style_all(s_grid);
    lv_obj_set_size(s_grid, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(s_grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_row(s_grid, 10, 0);
    lv_obj_set_style_pad_column(s_grid, 10, 0);
    lv_obj_clear_flag(s_grid, LV_OBJ_FLAG_SCROLLABLE);

    for (size_t i = 0; i < hb_app_count(); i++) {
        const hb_app_t *a = hb_app_at(i);
        if (!a) continue;
        lv_obj_t *c = hb_card(s_grid, 186, 84, false);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_pad_all(c, 10, 0);
        lv_obj_add_event_cb(c, card_clicked, LV_EVENT_CLICKED, (void *)a->id);

        uint32_t accent = a->cat == HB_CAT_OFFENSIVE ? HB_C_WARN
                        : a->cat == HB_CAT_DEFENSIVE ? HB_C_OK
                        : a->cat == HB_CAT_HARDENING ? HB_C_BLUE : HB_C_CYAN;
        lv_obj_t *ic = hb_icon(c, hb_icon_from_key(a->icon), 24, accent);
        lv_obj_align(ic, LV_ALIGN_TOP_LEFT, 0, 0);

        lv_obj_t *dot = lv_obj_create(c);
        lv_obj_remove_style_all(dot);
        lv_obj_set_size(dot, 6, 6);
        lv_obj_set_style_radius(dot, 3, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(dot, hb_hex(hb_app_state(a->id) == HB_APP_RUNNING ? HB_C_OK : HB_C_DISABLED), 0);
        lv_obj_align(dot, LV_ALIGN_TOP_RIGHT, 0, 2);

        lv_obj_t *n = hb_label(c, a->name, HB_C_TXT, f->f_sm);
        lv_obj_set_width(n, 166);
        lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
        lv_obj_align(n, LV_ALIGN_BOTTOM_LEFT, 0, -14);

        lv_obj_t *cat = hb_label(c, hb_cat_name(a->cat), HB_C_DISABLED, f->f_xs);
        lv_obj_align(cat, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }
}
