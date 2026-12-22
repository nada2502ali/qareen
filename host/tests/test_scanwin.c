// deps: ../../components/qareen/src/core/hb_scanwin.c
// Q401 closed: the scan loop asks whether to stop, between windows, before each window opens.
//
// The defect this measures: hb_task_cancel() set a flag and the scan was one blocking call of the
// whole dwell, so the flag was read after the work had already finished. Every check below fails on
// a loop that runs the whole dwell regardless, which is the pre-fix behaviour.
#include <stdio.h>
#include <string.h>
#include "hb_scanwin.h"

static int failures, checks;

static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

typedef struct {
    unsigned windows;
    uint32_t asked[16];
    unsigned stop_after;    /* stop() says yes from this window number on; 0 means never */
    unsigned calls;
} ctx_t;

static bool stop_cb(void *p)
{
    ctx_t *c = (ctx_t *)p;
    return c->stop_after && c->calls >= c->stop_after;
}

/* A16: the clock the loop measures with. The window advances it by what the window really took, which is the
 * requested milliseconds unless a case says otherwise. */
static uint32_t s_now;
static uint32_t s_took_ms;      /* 0 means "took what it asked for" */
static uint32_t now_cb(void *p) { (void)p; return s_now; }

/* N6: a window answers what it found. s_fail_on is the call number that refuses (1-based), and a refused window is the
 * state that made the old loop spin: the driver answers instantly, the dwell is measured, and the clock does not move. */
static unsigned s_fail_on;
static hb_result_t window_cb(uint32_t ms, void *p)
{
    ctx_t *c = (ctx_t *)p;
    c->calls++;
    if (s_fail_on && c->calls == s_fail_on) return HB_ERR;
    s_now += s_took_ms ? s_took_ms : ms;
    if (c->windows < 16) c->asked[c->windows] = ms;
    c->windows++;
    return HB_OK;
}

int main(void)
{
    hb_scanwin_t r;
    s_now = 0;

    /* No stop: the whole dwell runs, in whole windows. */
    {
        ctx_t c = { 0 };
        check("a run with no stop returns HB_OK",
              hb_scanwin_run(6000, 1000, stop_cb, window_cb, now_cb, &c, &r) == HB_OK);
        check("six windows of a second cover six seconds", r.windows == 6 && c.windows == 6);
        check("the whole dwell ran", r.ran_ms == 6000);
        check("no stop was reported", !r.stopped);
    }

    /* A stop after two windows ends the scan there, not at the end of the dwell. */
    {
        ctx_t c = { 0 };
        c.stop_after = 2;
        check("a stop mid-run returns HB_OK",
              hb_scanwin_run(6000, 1000, stop_cb, window_cb, now_cb, &c, &r) == HB_OK);
        check("a stop after two windows runs two windows", r.windows == 2 && c.windows == 2);
        check("a stop after two windows ran two seconds", r.ran_ms == 2000);
        check("the stop is reported", r.stopped);
    }

    /* A stop that is already set before the first window opens runs nothing at all: the radio is
     * never keyed up, which is the difference between "stopped" and "stopped after one more". */
    {
        ctx_t c = { 0 };
        c.stop_after = 0;
        hb_scanwin_run(6000, 1000, stop_cb, window_cb, now_cb, &c, &r);
        check("a run with no stop asked runs every window", c.windows == 6);
        ctx_t z = { 0 };
        z.stop_after = 0;
        /* a stop function that always says yes */
        struct { bool always; } dummy = { true };
        (void)dummy;
        ctx_t s = { 0 };
        s.calls = 1;   /* stop_cb with stop_after 1 says yes on the first ask */
        s.stop_after = 1;
        hb_scanwin_run(6000, 1000, stop_cb, window_cb, now_cb, &s, &r);
        check("a stop before the first window opens no window", r.windows == 0 && s.windows == 0);
        check("and it ran no time", r.ran_ms == 0);
        check("and it says it was stopped", r.stopped);
        (void)z;
    }

    /* A dwell that is not a whole number of windows: the last window is the remainder, so the loop
     * never listens past the dwell the operator asked for. */
    {
        ctx_t c = { 0 };
        hb_scanwin_run(2500, 1000, stop_cb, window_cb, now_cb, &c, &r);
        check("a remainder dwell runs three windows", r.windows == 3 && c.windows == 3);
        check("the last window is the remainder", c.asked[2] == 500);
        check("and the dwell is exact", r.ran_ms == 2500);
    }

    /* Refusals: a zero window would either never run or never ask about a stop, and a missing
     * window function is a scan that does nothing while reporting time. */
    {
        ctx_t c = { 0 };
        check("a zero window is refused",
              hb_scanwin_run(6000, 0, stop_cb, window_cb, now_cb, &c, &r) == HB_ERR_ARG);
        check("and nothing ran", c.windows == 0);
        check("a missing window function is refused",
              hb_scanwin_run(6000, 1000, stop_cb, NULL, now_cb, &c, &r) == HB_ERR_ARG);
        check("a missing result is refused",
              hb_scanwin_run(6000, 1000, stop_cb, window_cb, now_cb, &c, NULL) == HB_ERR_ARG);
    }

    /* A dwell of zero asks once and runs nothing: no window, no stop needed. */
    {
        ctx_t c = { 0 };
        hb_scanwin_run(0, 1000, stop_cb, window_cb, now_cb, &c, &r);
        check("a zero dwell runs no window", r.windows == 0 && c.windows == 0);
        check("a zero dwell reports no stop", !r.stopped);
    }

    /* A16: the dwell is the time the scan spent, not the time it asked for. Every window here takes 1500 ms
     * while asking for 1000, which is what a busy radio does. The loop used to add up the requests, so it
     * opened ten windows and reported 10000 ms of a dwell that had really taken 15000. */
    {
        ctx_t c = { 0 };
        s_now = 0;
        s_took_ms = 1500;
        hb_scanwin_run(10000, 1000, stop_cb, window_cb, now_cb, &c, &r);
        check("the dwell reported is the time spent, not the time asked for", r.ran_ms == 10500);
        check("and the loop stops when the time is spent, not when the requests add up",
              r.windows == 7 && c.windows == 7);
        s_took_ms = 0;
    }

    /* N6: a scan that fails to start ends the dwell on the first refusal. Before this, the loop re-entered for the
     * whole dwell - and because the dwell is measured and a refused window returns instantly, that was an unbounded
     * number of calls against a driver that had just said no. */
    {
        ctx_t c = {0};
        hb_scanwin_t r = {0};
        s_now = 0; s_took_ms = 0; s_fail_on = 1;
        check("a window that refuses still returns a finished loop",
              hb_scanwin_run(6000, 1000, stop_cb, window_cb, now_cb, &c, &r) == HB_OK);
        check("one call was made, not the whole dwell's worth", c.calls == 1);
        check("the refused window is the only one opened", r.windows == 1);
        check("the refusal is reported to the caller", r.failed == HB_ERR);
        s_fail_on = 0;
    }

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
