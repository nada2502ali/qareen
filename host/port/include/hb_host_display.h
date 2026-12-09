#pragma once

#include "lvgl.h"

/* Item 7: the one host display, created here so the render harness and the suites draw through the same path.
 *
 * The setup lived inside main_render.c, which meant a suite that wanted to read widget state had to copy it - and a
 * copied display is a display the frames are not drawn on, which is the fixture that builds its own precondition. */
lv_display_t *hb_host_display_init(int w, int h);

/* The framebuffer the flush callback writes into. The harness reads it to write a frame; a suite normally does not. */
uint32_t *hb_host_display_fb(void);
