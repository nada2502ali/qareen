/* The sim's entry point: the eleven functions `site/sim.js` calls, on the harness that already draws every frame.
 *
 * This is the piece that was never committed. The five modules under `site/sim/` are builds of this firmware, but
 * nothing in the tree could produce them and no file defined the exports the page calls - so they are a binary
 * artifact with no commit id, and no tree state can be tied to them. This file is the adapter that makes the
 * firmware buildable to a module again: the page keeps doing what it does (own the canvas, the frame loop and the
 * input queue), and every press it sends goes through the board's own reader and LVGL indev, because the entry
 * point feeds the harness's input rather than a second path written for the browser.
 *
 * One module per board. The board is compiled in (-DHB_SIM_BOARD), so a module can only be the board it names, and
 * the tree it came from is compiled in too (-DQAREEN_BUILD_ID) and answerable at runtime through qareen_build().
 *
 * The framebuffer: `site/sim.js` reads it as four bytes per pixel, R then G then B. LVGL's 32-bit pixel here is a
 * uint32 0xAARRGGBB, so the module publishes a converted copy rather than a pointer into the harness's buffer. The
 * conversion is in one place, and it is the page's blit - not the shipped modules - that defines the order. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lvgl.h"
#include "hb_types.h"
#include "hb_host_display.h"
#include "hb_ui.h"
#include "hb_apps.h"
#include "hb_board_profile.h"
#include "hb_sys.h"
#include "hb_time.h"
#include "hb_log.h"
#include "hb_input_indev.h"
#include "hb_hal.h"
#include "stubs.h"

#ifndef HB_SIM_BOARD
#define HB_SIM_BOARD "cardputer"
#endif
#ifndef QAREEN_BUILD_ID
#define QAREEN_BUILD_ID "unknown"
#endif

static int s_w, s_h;
static uint32_t s_since_sys;
static unsigned char *s_rgba;

/* What the page reads, refreshed at the end of every tick: one conversion per frame, in one place. */
static void publish_fb(void)
{
    const uint32_t *src = hb_host_display_fb();
    if (src == NULL || s_rgba == NULL) return;
    const size_t n = (size_t)s_w * (size_t)s_h;
    for (size_t i = 0; i < n; i++) {
        const uint32_t p = src[i];
        s_rgba[i * 4 + 0] = (unsigned char)((p >> 16) & 0xFFu);
        s_rgba[i * 4 + 1] = (unsigned char)((p >> 8) & 0xFFu);
        s_rgba[i * 4 + 2] = (unsigned char)(p & 0xFFu);
        s_rgba[i * 4 + 3] = 0xFFu;
    }
}

/* The device's own bring-up, in the device's order (components/qareen/src/qareen.c): the profile, the clock, the
 * log, the display, the app registry, the UI. The harness's scene fixtures are not here on purpose - a module that
 * started with a page chosen for it would be showing a picture rather than the device. */
int qareen_init(int w, int h)
{
    if (w <= 0 || h <= 0) return 0;
    s_w = w;
    s_h = h;
    s_since_sys = 0;
    setenv("TZ", "UTC", 1);
    tzset();
    hb_time_init();
    hb_log_init();
    /* The board's input is present from the first frame: a module whose indev was created before any key had
     * arrived would draw a device with no controls, and the first press would land nowhere. */
    hb_stub_rt_on();
    hb_profile_select(HB_SIM_BOARD);
    hb_sys_init();
    if (hb_host_display_init(w, h) == NULL) return 0;
    hb_apps_register_all();
    hb_ui_init();
    /* The harness owns the display, so it owns the input device too: hb_display.c is not compiled here, and the
     * indev that hb_display_init() would have made is this call instead. Without it the module draws a device with
     * no controls and every press lands nowhere. */
    hb_input_indev_init();
    hb_input_indev_attach_group(hb_ui_group());
    s_rgba = malloc((size_t)w * (size_t)h * 4u);
    if (s_rgba == NULL) return 0;
    memset(s_rgba, 0, (size_t)w * (size_t)h * 4u);
    publish_fb();
    return 1;
}

/* The boot sequence, the way the device starts it. The boot screen hands over to the launcher itself when its
 * animation finishes, so this is the whole of it. */
void qareen_boot(void)
{
    hb_ui_boot();
}

/* One frame: the tick the device's display driver advances, then the toolkit's handler, and the one-second system
 * tick the device keeps beside it. dt is clamped the way the page clamps it, so a tab that was hidden for a while
 * does not arrive as a jump no clock in the firmware can survive. */
void qareen_tick(int dt)
{
    if (dt < 1) dt = 1;
    if (dt > 100) dt = 100;
    lv_tick_inc((uint32_t)dt);
    lv_timer_handler();
    s_since_sys += (uint32_t)dt;
    if (s_since_sys >= 1000u) {
        s_since_sys = 0;
        hb_sys_tick();
    }
    publish_fb();
}

unsigned char *qareen_fb(void)
{
    return s_rgba;
}

/* The page's readout: the app that is up, or the empty string for the launcher, which the page names itself. */
const char *qareen_page(void)
{
    const char *app = hb_ui_current_app();
    return app != NULL ? app : "";
}

void qareen_key(int c)
{
    hb_stub_rt_key((char)c);
}

void qareen_key_down(void)
{
    hb_stub_rt_press(true);
}

void qareen_key_up(void)
{
    hb_stub_rt_press(false);
}

void qareen_hold(int ms)
{
    hb_stub_rt_hold(ms);
}

void qareen_user_key(int down)
{
    hb_stub_rt_user_key(down != 0);
    /* TEMPORARY PROBE (removed in the next commit): what the HAL hands the reader for a user-key press. */
    {
        hb_input_state_t st;
        hb_hal_input_poll(&st);
        printf("userkey|down=%d|key=%d|ticks=%d|pressed=%d|user_key=%d|user_key_edge=%d\n",
               down, (int)st.key, (int)st.ticks, (int)st.pressed, (int)st.user_key, (int)st.user_key_edge);
        fflush(stdout);
    }
}

/* The tree this module was built from. A module that cannot name it cannot be checked against anything. */
const char *qareen_build(void)
{
    return QAREEN_BUILD_ID;
}
