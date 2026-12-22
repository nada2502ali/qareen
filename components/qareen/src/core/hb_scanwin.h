#pragma once
/* A scan that can be stopped between its windows.
 *
 * The defect this answers (Q401 closed): hb_task_cancel() set a flag, and the scan was one blocking call
 * of the whole dwell, so nothing read the flag until after the work was already finished. A stop
 * button that cannot interrupt anything is a button that lies, and the screen it sat on said "scan
 * stopped" while the radio was still listening.
 *
 * The loop is here, in core, with no radio and no RTOS in it, so the stop can be tested on a host
 * with a callback that says stop at a chosen window. The caller supplies the window work and the
 * stop test; this file owns only the arithmetic and the order in which they are asked.
 */
#include "hb_types.h"
#include <stdbool.h>
#include <stdint.h>

/* Asked before every window. True means stop now, before the next window opens. */
typedef bool (*hb_scanwin_stop_fn)(void *ctx);
/* One window of listening, in milliseconds. */
/* A16: the clock the dwell is measured with, in milliseconds from any origin. The loop used to add up the
 * milliseconds it asked each window for, so "the scan stopped after N ms" was a claim about requests rather
 * than about time - and a window that took longer than it asked for, which is what a busy radio does, made
 * the number smaller than the truth. */
typedef uint32_t (*hb_scanwin_now_fn)(void *ctx);
/* N6: a window reports what it found. It used to return nothing, so a scan that was refused - the driver answering
 * instantly, the radio refusing the lease - re-entered the loop for the rest of the dwell: thousands of attempts in
 * three seconds against a driver that had just said no, where the same failure cost three calls before A16. */
typedef hb_result_t (*hb_scanwin_window_fn)(uint32_t ms, void *ctx);

typedef struct {
    uint32_t ran_ms;    /* how much of the dwell actually ran */
    unsigned windows;   /* how many windows were opened */
    bool stopped;       /* a stop was seen before the dwell finished */
    hb_result_t failed; /* the first window's own refusal, or HB_OK when every window ran */
} hb_scanwin_t;

/* Run at most total_ms in windows of window_ms, asking stop() before each one. A window that would
 * run past the total is cut to the remainder, so the dwell is never exceeded. window_ms 0 is
 * refused: a loop with no window would either never run or run without asking about a stop. A missing
 * clock is refused too: without one the only thing the loop could report is what it asked for. */
hb_result_t hb_scanwin_run(uint32_t total_ms, uint32_t window_ms,
                           hb_scanwin_stop_fn stop, hb_scanwin_window_fn window,
                           hb_scanwin_now_fn now, void *ctx, hb_scanwin_t *out);
