#include "hb_scanwin.h"

hb_result_t hb_scanwin_run(uint32_t total_ms, uint32_t window_ms,
                           hb_scanwin_stop_fn stop, hb_scanwin_window_fn window,
                           hb_scanwin_now_fn now, void *ctx, hb_scanwin_t *out)
{
    if (!window || !out || !now || window_ms == 0) return HB_ERR_ARG;
    out->ran_ms = 0;
    out->windows = 0;
    out->stopped = false;
    out->failed = HB_OK;
    /* A16: the dwell is measured, not added up. The loop asked each window for N ms and then added N, so a
     * window that took longer - a busy radio, a slow driver - left ran_ms smaller than the time the scan
     * really spent, and the line the page draws ("scan stopped after N ms") was a claim about requests. The
     * window is still cut to the remainder, so the dwell is never exceeded by asking; what changed is that
     * the number reported is the clock's. */
    const uint32_t t0 = now(ctx);
    uint32_t elapsed = 0;
    while (elapsed < total_ms) {
        /* The stop is asked before the window, not after: a stop that arrives while the radio is
         * quiet must not open one more window to discover it. */
        if (stop && stop(ctx)) { out->stopped = true; break; }
        uint32_t w = total_ms - elapsed;
        if (w > window_ms) w = window_ms;
        const hb_result_t wr = window(w, ctx);
        if (wr != HB_OK) {
            /* N6: the window said no. Re-entering would ask a driver that just refused, as fast as the loop can go,
             * for the rest of the dwell - and the dwell is measured, so a window that returns instantly does not
             * advance it. The refusal is the loop's answer: it ends here and the caller reads out->failed. */
            out->failed = wr;
            out->windows++;
            return HB_OK;
        }
        elapsed = now(ctx) - t0;
        out->ran_ms = elapsed;
        out->windows++;
    }
    return HB_OK;
}
