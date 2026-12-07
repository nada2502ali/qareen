#include "hb_apps.h"
#include "hb_hal.h"
#include <stdio.h>
#include <dirent.h>
#include <sys/stat.h>
#include <string.h>

static lv_obj_t *s_body;

static void list_dir(const char *path, int depth)
{
    DIR *d = opendir(path);
    if (!d) return;
    struct dirent *e;
    int shown = 0;
    while ((e = readdir(d)) != NULL && shown < 14) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char full[128];
        snprintf(full, sizeof(full), "%.96s/%.24s", path, e->d_name);
        struct stat st;
        if (stat(full, &st) != 0) continue;
        char right[24];
        if (S_ISDIR(st.st_mode)) {
            snprintf(right, sizeof(right), "dir");
            hb_app_row(s_body, e->d_name, right, HB_C_BLUE);
            if (depth < 1) list_dir(full, depth + 1);
        } else {
            snprintf(right, sizeof(right), "%ld B", (long)st.st_size);
            hb_app_row(s_body, e->d_name, right, HB_C_TXT2);
        }
        shown++;
    }
    closedir(d);
}

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    if (!hb_hal_storage_mounted()) {
        hb_app_note(s_body, "Storage is not mounted.", HB_C_WARN);
        return;
    }
    list_dir(hb_hal_storage_root(), 0);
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
    lv_obj_t *p = hb_app_panel(parent, "STORAGE", body_h);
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
    .id = "files", .name = "Files", .summary = "Case and export storage browser",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_STORAGE_R, .icon = "files", .view = view,
};

void hb_app_files_register(void) { hb_app_register(&APP); }
