// deps: ../../host/port/rtos_host.c
// Tasks are recorded, then pumped - and the pump is bounded.
//
// The reason the pump exists: hb_event_init() starts a dispatcher that loops on a receive, and a
// body like that never returns. Run inside xTaskCreate it spins; so the harness records bodies and
// never pumps them, and a test pumps only bodies it knows return.
//
// The bound is on dispatches, not on a body that will not come back: an in-process pump cannot
// interrupt a loop it is inside. A body that never returns would hang the suite that pumped it, so
// the protection is the rule - the harness never pumps, and a test pumps only what returns - and
// this suite says so instead of pretending a count could save it.
//
// What this cannot show: when a real scheduler would run the body, or that a real task's blocking
// receive waits. The body runs where the test calls the pump, and nothing here may lean on more.
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static int failures, checks;
static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

static int s_ran;
static void body_once(void *arg) { (void)arg; s_ran++; }

/* A body that never returns, which is what a dispatcher loop is. It leaves through a flag the test
 * sets, so the check can end it rather than the suite hanging on a broken pump. */
int main(void)
{
    hb_rtos_reset();
    s_ran = 0;

    check("a task is accepted", xTaskCreate(body_once, "t", 2048, NULL, 4, NULL) == pdPASS);
    check("creating a task does not run it", s_ran == 0);
    check("the task is pending", hb_rtos_pending() == 1);

    hb_rtos_pump_t p = hb_rtos_pump(4);
    check("the pump ran one body", p.dispatches == 1 && s_ran == 1);
    check("and did not report a body it could not finish", !p.not_done);
    check("nothing is pending afterwards", hb_rtos_pending() == 0);

    /* The bound: the pump runs at most the dispatches it was given, and reports the rest as not
     * done rather than running them. A body that never returns is not covered by this, and the
     * header says why. */
    hb_rtos_reset();
    xTaskCreate(body_once, "a", 2048, NULL, 4, NULL);
    xTaskCreate(body_once, "b", 2048, NULL, 4, NULL);
    s_ran = 0;
    p = hb_rtos_pump(1);
    check("one dispatch runs one body", p.dispatches == 1 && s_ran == 1);
    check("the other body is reported as not done", p.not_done && hb_rtos_pending() == 1);
    p = hb_rtos_pump(4);
    check("a second pump runs what is left", p.dispatches == 1 && s_ran == 2 && !p.not_done);

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
