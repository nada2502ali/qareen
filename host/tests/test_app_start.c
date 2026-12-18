// deps: ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// Q364 closed: the launch refusal path, walked before any hook in the tree can fail for real.
//
// Every app start hook returns HB_OK today, so hb_app_launch's failure branch has never executed in the product or
// in a test - and no suite links hb_app.c at all. This suite gives it a hook that fails, on purpose, so the branch
// is measured before it becomes reachable.
//
// The first check below - state STOPPED after the failure - is the one that would have passed on the code as it
// stands. It is here because it is the claim most people would write, and a suite with only that claim proves
// nothing about the code it is looking at. The other three are the ones that matter: the hook's own code comes
// back (not folded into a generic failure), the hook ran exactly once, and the failure is logged.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include "hb_app.h"
#include "hb_gate.h"
#include "hb_scope.h"
#include "hb_evidence.h"
#include "hb_event.h"
#include "hb_log.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* The log, read back from the ring the device build uses. "The failure is logged" is a claim about a line, so the
 * line is read from the ring, and the log module linked here is the real one, not a fake that would prove only that
 * a fake was called. */
static bool logged_naming(const char *needle)
{
    hb_log_entry_t e;
    for (size_t i = 0; i < hb_log_count(); i++) {
        if (hb_log_get(i, &e) && strstr(e.msg, needle) != NULL) { return true; }
    }
    return false;
}

/* The device state hb_app.c reads. Every one of these is a symbol the device build defines, so each has a line in
 * stubs-allowed.txt with what would remove it. */
static int s_perm_calls;
bool hb_perm_check(uint32_t bits) { (void)bits; s_perm_calls++; return true; }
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

/* Two apps: one whose hook fails with a code of its own, one that starts. The failing code is the one the plan
 * picks - a resource that could not be acquired - and it is deliberately not HB_ERR_STATE, which means "already
 * running, show the page" and would draw the app instead of the refusal. */
static int s_starts;
static int s_fail_starts;

static hb_result_t start_ok(void) { s_starts++; return HB_OK; }
/* A hook that cannot get the radio, the way app_defense and app_csi now behave: it names the resource through
 * hb_app_refuse() and returns that call's code. */
static hb_result_t start_fails(void) { s_fail_starts++; return hb_app_refuse("the radio, held by test-owner"); }
static void stop_nothing(void) { }
static lv_obj_t *view_nothing(lv_obj_t *parent) { return parent; }

int main(void)
{
    const hb_app_t failing = {
        .id = "test-fails", .name = "fails", .summary = "", .cat = (hb_app_cat_t)0, .perms = 0,
        .needs_scope = false, .needs_confirm = false, .icon = "",
        .start = start_fails, .stop = stop_nothing, .tick = NULL, .view = view_nothing,
    };
    const hb_app_t working = {
        .id = "test-ok", .name = "ok", .summary = "", .cat = (hb_app_cat_t)0, .perms = 0,
        .needs_scope = false, .needs_confirm = false, .icon = "",
        .start = start_ok, .stop = stop_nothing, .tick = NULL, .view = view_nothing,
    };
    check("both apps register", hb_app_register(&failing) == HB_OK && hb_app_register(&working) == HB_OK);

    /* The refusal path: a hook that cannot acquire its resource. */
    hb_log_init();
    const hb_result_t r = hb_app_launch("test-fails");
    check("the launch reports the hook's own code, not a generic failure", r == HB_ERR_RESOURCE);
    /* Q364 closed claim 3: the refusal sentence names the resource that could not be acquired, so a person reading the
     * page knows whether to wait for the other app or look for a fault. */
    check("the refusal sentence names the resource", strstr(hb_app_refusal(), "radio") != NULL &&
          strstr(hb_app_refusal(), "test-owner") != NULL);
    check("the refusal sentence is not the app's own name only",
          strstr(hb_app_refusal(), "fails") == NULL);
    check("the state after a failed start is STOPPED", hb_app_state("test-fails") == HB_APP_STOPPED);
    check("the hook ran exactly once", s_fail_starts == 1);
    check("the failure is logged, and the line names the app", logged_naming("test-fails"));
    check("a stopped app is not foreground", hb_app_foreground() == NULL ||
          strcmp(hb_app_foreground(), "test-fails") != 0);

    /* And the path that already worked, so the suite is not only about failure. */
    check("a hook that starts returns HB_OK", hb_app_launch("test-ok") == HB_OK);
    check("a launch that works clears the refusal, so the next refusal page cannot show a stale sentence",
          hb_app_refusal()[0] == '\0');
    check("the state after a successful start is RUNNING", hb_app_state("test-ok") == HB_APP_RUNNING);
    check("the working hook ran", s_starts == 1);
    check("a second launch of a running app says so rather than starting it again",
          hb_app_launch("test-ok") == HB_ERR_STATE && s_starts == 1);

    /* The 18 Dec audit, item 19: a duplicate id and a full table both answered out of memory, and the sentence said
     * so. A duplicate is a registration written twice; a full table is a build with more apps than the table holds.
     * Two faults, two codes, and each sentence is the one that repairs it. */
    check("registering an id twice is wrong state, not out of memory",
          hb_app_register(&working) == HB_ERR_STATE);

    {
        static hb_app_t many[HB_MAX_APPS];
        static char ids[HB_MAX_APPS][10];
        int filled = 0;
        hb_result_t last = HB_OK;
        for (int i = 0; i < HB_MAX_APPS; i++) {
            snprintf(ids[i], sizeof ids[i], "fill-%d", i);
            many[i] = working;
            many[i].id = ids[i];
            many[i].start = NULL;
            last = hb_app_register(&many[i]);
            if (last != HB_OK) break;
            filled++;
        }
        check("the table fills to its declared size and then says out of memory", last == HB_ERR_NOMEM);
        check("and it took the apps it had room for", filled > 0 && hb_app_count() == HB_MAX_APPS);
        /* The fault item 19 names: with the table full, a duplicate id took the out-of-memory branch first, so the
         * operator was told the table was full when the real answer was that this app was already registered. */
        check("a duplicate on a full table is still wrong state, not out of memory",
              hb_app_register(&working) == HB_ERR_STATE);
    }

    printf("test_app_start: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
