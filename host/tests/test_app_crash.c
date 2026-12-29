// deps: ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_task.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../host/port/rtos_host.c
// Q400: a task that ended is not a task that crashed, and the crash counter has a caller.
//
// The shape is start, pump, assert. xTaskCreate records the body and hb_rtos_pump() runs it where
// this test asks, so the exit callback fires inside the pump rather than on another core. What that
// cannot show: when a real scheduler would run the body, or that a real task's blocking receive
// waits. Nothing here may lean on more.
//
// The three cases are the rule the product promises: a body that returns without being asked to
// stop counts as a crash and restarts the app once; a second one leaves it FAILED and does not
// restart it; a body that was cancelled counts as nothing.
#include <stdio.h>
#include <string.h>
#include "hb_app.h"
#include "hb_task.h"
#include "hb_gate.h"
#include "hb_scope.h"
#include "hb_evidence.h"
#include "hb_event.h"

bool hb_perm_check(uint32_t bits) { (void)bits; return true; }
hb_gate_decision_t hb_gate_check(hb_effect_t e, hb_authority_t a) { (void)e; (void)a; return HB_GATE_ALLOW; }
static hb_scope_t s_scope;
const hb_scope_t *hb_scope_current(void) { return &s_scope; }
bool hb_scope_confirmed(void) { return true; }
uint32_t hb_boot_id(void) { return 7; }
int64_t esp_timer_get_time(void) { return 0; }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }
hb_result_t hb_evidence_write(const char *name, const void *data, size_t len, const char *source,
                              char *out_sha, size_t sha_len)
{
    (void)name; (void)data; (void)len; (void)source;
    if (out_sha != NULL && sha_len > 2) { out_sha[0] = 'a'; out_sha[1] = 'b'; out_sha[2] = '\0'; }
    return HB_OK;
}

static int failures, checks;
static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

static int s_starts;
static hb_result_t start_ok(void) { s_starts++; return HB_OK; }

static hb_task_t s_task;
static void body_returns(void *arg) { (void)arg; }
static void body_cancelled(void *arg) { (void)arg; s_task.cancel = true; }

static void exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel) hb_app_note_crash("crashy");
}

/* The 18 Dec audit, item 8: a start hook that owns a task. Every radio app does, and the suite's own hooks only
 * count, which is why the defect survived a green run. */
static hb_task_t s_owned;
static int s_owned_starts;
static hb_result_t s_owned_start_result;
static void body_returns_owned(void *arg) { (void)arg; }
static hb_result_t owned_start(void)
{
    s_owned_starts++;
    s_owned_start_result = hb_task_start(&s_owned, "owned", body_returns_owned, NULL, 2048, 4);
    return s_owned_start_result;
}
static void owned_exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel) hb_app_note_crash("owner");
}

static hb_result_t bad_start(void) { return HB_ERR_STATE; }
static void bad_exited(hb_task_t *t, void *ctx)
{
    (void)ctx;
    if (!t->cancel) hb_app_note_crash("badstart");
}

int main(void)
{
    static const hb_app_t APP = {
        .id = "crashy", .name = "Crashy", .summary = "test", .cat = HB_CAT_TOOLS,
        .perms = 0, .icon = "wifi", .start = start_ok,
    };
    hb_app_register(&APP);
    hb_rtos_reset();

    check("the app launches", hb_app_launch("crashy") == HB_OK && s_starts == 1);

    hb_task_set_exit(&s_task, exited, NULL);
    check("the task starts", hb_task_start(&s_task, "t", body_returns, NULL, 2048, 4) == HB_OK);
    check("starting it did not run it", hb_app_crashes() == 0);
    hb_rtos_pump_t p = hb_rtos_pump(4);
    check("the pump ran the body", p.dispatches == 1 && !p.not_done);
    check("the exit callback counted a crash", hb_app_crashes() == 1);
    check("the app was restarted once", s_starts == 2);
    check("one crash does not leave it failed", hb_app_state("crashy") != HB_APP_FAILED);

    hb_rtos_reset();
    hb_task_set_exit(&s_task, exited, NULL);
    hb_task_start(&s_task, "t", body_returns, NULL, 2048, 4);
    hb_rtos_pump(4);
    check("a second crash is counted", hb_app_crashes() == 2);
    check("a second crash leaves the app failed", hb_app_state("crashy") == HB_APP_FAILED);
    check("a second crash does not restart it", s_starts == 2);

    {
        const uint32_t before = hb_app_crashes();
        hb_rtos_reset();
        hb_task_set_exit(&s_task, exited, NULL);
        hb_task_start(&s_task, "t", body_cancelled, NULL, 2048, 4);
        hb_rtos_pump(4);
        check("a cancelled task raises no crash", hb_app_crashes() == before);
    }


    /* One crash of an app that owns a task restarts it, and the restarted worker really starts. Before the fix the
     * restart's start hook got HB_ERR_STATE from hb_task_start, because the crashing task still read as running. */
    {
        static const hb_app_t OWNER = {
            .id = "owner", .name = "Owner", .summary = "test", .cat = HB_CAT_TOOLS,
            .perms = 0, .icon = "wifi", .start = owned_start,
        };
        hb_app_register(&OWNER);
        hb_rtos_reset();
        check("an app that owns a task launches", hb_app_launch("owner") == HB_OK && s_owned_starts == 1);
        check("and its task is running", s_owned.running);
        hb_task_set_exit(&s_owned, owned_exited, NULL);
        hb_rtos_pump(4);
        check("one crash restarts it", s_owned_starts == 2);
        /* The question is what the restart's start hook got, not what the page says afterwards: this pump also runs
         * the body the restart created, so the host reaches a second crash in one call where a device would not. */
        check("and the restart's start hook got a task, rather than HB_ERR_STATE from the one still finishing",
              s_owned_start_result == HB_OK);
        hb_task_finish(&s_owned);
    }

    /* A11: a restart that is refused is not a restart. An app whose start hook fails came back from one crash
     * reading STOPPED - "the app is not running" - while the log said it had been restarted, so a device with an
     * app that could not come back looked like one that had. */
    {
        static const hb_app_t BAD = {
            .id = "badstart", .name = "Bad start", .summary = "test", .cat = HB_CAT_TOOLS,
            .perms = 0, .icon = "wifi", .start = bad_start,
        };
        hb_app_register(&BAD);
        hb_rtos_reset();
        hb_task_set_exit(&s_task, bad_exited, NULL);
        hb_task_start(&s_task, "t", body_returns, NULL, 2048, 4);
        hb_rtos_pump(4);
        check("a refused restart leaves the app failed, not stopped",
              hb_app_state("badstart") == HB_APP_FAILED);
    }

    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
