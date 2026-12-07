// Renders the real UI sources to PNG-ready frames. Not part of the firmware.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "lvgl.h"
#include "hb_ui.h"
#include "hb_toolkit.h"
#include "hb_app.h"
#include "hb_theme.h"

#define W 800
#define H 480
static uint32_t s_fb[W * H];

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px)
{
    for (int y = area->y1; y <= area->y2; y++) {
        uint32_t *row = &s_fb[y * W];
        uint32_t *src = (uint32_t *)(px + (uint32_t)(y - area->y1) * (area->x2 - area->x1 + 1) * 4);
        for (int x = area->x1; x <= area->x2; x++) row[x] = *src++;
    }
    lv_display_flush_ready(disp);
}

static void settle(int ms)
{
    for (int t = 0; t < ms; t += 10) {
        lv_tick_inc(10);
        lv_timer_handler();
    }
}

static void dump(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), "/tmp/hb-render/%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f) { printf("cannot write %s\n", path); return; }
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (int i = 0; i < W * H; i++) {
        uint32_t p = s_fb[i];
        unsigned char rgb[3] = { (unsigned char)((p >> 16) & 0xFF),
                                 (unsigned char)((p >> 8) & 0xFF),
                                 (unsigned char)(p & 0xFF) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("wrote %s\n", path);
}

#include <unistd.h>
#include <sys/wait.h>

typedef struct { const char *name; const char *app; int settings; int intro; } scene_t;

static const scene_t SCENES[] = {
    { "00-intro-1",       NULL,        0, 1 },
    { "00-intro-2",       NULL,        0, 2 },
    { "00-intro-3",       NULL,        0, 3 },
    { "00-intro-4",       NULL,        0, 4 },
    { "00-intro-5",       NULL,        0, 5 },
    { "01-launcher",      NULL,        0, 0 },
    { "02-wifi-lab",      "wifi",      0, 0 },
    { "03-defense-center","defense",   0, 0 },
    { "04-mission-center","mission",   0, 0 },
    { "05-scope-denied",  "recon",     0, 0 },
    { "06-terminal",      "terminal",  0, 0 },
    { "07-settings",      NULL,        1, 0 },
};

static void geo_table(void)
{
    const uint16_t P[][2] = { {240,135}, {170,320}, {320,240}, {480,320}, {800,480}, {1024,600} };
    for (size_t i = 0; i < sizeof(P)/sizeof(P[0]); i++) {
        hb_geo_out_t g;
        hb_geo(P[i][0], P[i][1], &g);
        printf("%4ux%-4u cls=%u m=%u rail=%u x0=%u avail=%u cols=%u cell_w=%u cell_min=%ux%u detail=%u rows20=%u\n",
               P[i][0], P[i][1], g.cls, g.m, g.rail, g.x0, g.avail, g.cols, g.cell_w,
               g.cell_min_w, g.cell_min_h, g.detail, hb_geo_rows(&g, 20));
    }
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "geo")) { geo_table(); return 0; }
    lv_init();
    lv_display_t *d = lv_display_create(W, H);
    static uint8_t buf[W * 40 * 4];
    lv_display_set_flush_cb(d, flush_cb);
    lv_display_set_buffers(d, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    hb_apps_register_all();
    hb_ui_init();
    settle(200);

    // Each scene runs in its own process so a crash in one screen still leaves
    // the others rendered.
    for (size_t i = 0; i < sizeof(SCENES) / sizeof(SCENES[0]); i++) {
        pid_t pid = fork();
        if (pid == 0) {
            if (SCENES[i].intro) {
                hb_ui_boot();
                settle(150);
                hb_screen_boot_force_stage(SCENES[i].intro);
                settle(250);
            } else if (SCENES[i].settings) hb_ui_show_settings();
            else if (SCENES[i].app) hb_ui_open_app(SCENES[i].app);
            settle(600);
            dump(SCENES[i].name);
            _exit(0);
        }
        int st = 0;
        waitpid(pid, &st, 0);
        if (!WIFEXITED(st)) printf("scene %s crashed\n", SCENES[i].name);
    }
    return 0;
}
