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
typedef void (*hb_scanwin_window_fn)(uint32_t ms, void *ctx);

typedef struct {
    uint32_t ran_ms;    /* how much of the dwell actually ran */
    unsigned windows;   /* how many windows were opened */
    bool stopped;       /* a stop was seen before the dwell finished */
} hb_scanwin_t;

/* Run at most total_ms in windows of window_ms, asking stop() before each one. A window that would
 * run past the total is cut to the remainder, so the dwell is never exceeded. window_ms 0 is
 * refused: a loop with no window would either never run or run without asking about a stop. */
hb_result_t hb_scanwin_run(uint32_t total_ms, uint32_t window_ms,
                           hb_scanwin_stop_fn stop, hb_scanwin_window_fn window,
                           void *ctx, hb_scanwin_t *out);
