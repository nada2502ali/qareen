#include "hb_scanwin.h"

hb_result_t hb_scanwin_run(uint32_t total_ms, uint32_t window_ms,
                           hb_scanwin_stop_fn stop, hb_scanwin_window_fn window,
                           void *ctx, hb_scanwin_t *out)
{
    if (!window || !out || window_ms == 0) return HB_ERR_ARG;
    out->ran_ms = 0;
    out->windows = 0;
    out->stopped = false;
    while (out->ran_ms < total_ms) {
        /* The stop is asked before the window, not after: a stop that arrives while the radio is
         * quiet must not open one more window to discover it. */
        if (stop && stop(ctx)) { out->stopped = true; break; }
        uint32_t w = total_ms - out->ran_ms;
        if (w > window_ms) w = window_ms;
        window(w, ctx);
        out->ran_ms += w;
        out->windows++;
    }
    return HB_OK;
}
