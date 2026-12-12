// deps: ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// The confirmation step: an arm covers one launch, and it does not outlive its reason.
//
// hb_app_launch() has refused an app whose table says needs_confirm since the step was written, and nothing in the tree
// called hb_app_arm() - so the confirmation the product promises in its own words was prose, and the Recon page could not
// be launched at all. This suite holds the four sentences that make the step real, and each one can fail alone:
//
//   1. an unarmed app is refused, and the refusal is HB_ERR_STATE rather than a permissions answer
//   2. an arm lets the next launch through
//   3. a launch consumes the arm, so a second launch needs a second yes
//   4. a stop, and a closed scope, take the arm with them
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

/* The device state hb_app.c reads, stubbed the way test_app_start stubs it. */
bool hb_perm_check(uint32_t bits) { (void)bits; return true; }
hb_gate_decision_t hb_gate_check(hb_effect_t e, hb_authority_t a) { (void)e; (void)a; return HB_GATE_ALLOW; }
static hb_scope_t s_scope;
const hb_scope_t *hb_scope_current(void) { return &s_scope; }
bool hb_scope_confirmed(void) { return true; }
uint32_t hb_boot_id(void) { return 7; }
hb_result_t hb_evidence_write(const char *name, const void *data, size_t len, const char *source,
                              char *out_sha, size_t sha_len)
{
    (void)name; (void)data; (void)len; (void)source;
    if (out_sha != NULL && sha_len > 2) { out_sha[0] = 'a'; out_sha[1] = 'b'; out_sha[2] = '\0'; }
    return HB_OK;
}
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }
int64_t esp_timer_get_time(void) { return 0; }

static int s_starts, s_starts_plain;
static hb_result_t start(void) { s_starts++; return HB_OK; }
static hb_result_t start_plain(void) { s_starts_plain++; return HB_OK; }
static void stop(void) { }

/* The subject: an app that asks for confirmation, which is what Recon is. */
static const hb_app_t s_gated = {
    .id = "test-gated", .name = "Gated", .summary = "", .cat = (hb_app_cat_t)0,
    .perms = 0, .needs_scope = false, .needs_confirm = true, .icon = "",
    .start = start, .stop = stop, .tick = NULL, .view = NULL,
};
/* And one that does not, so a rule that armed everything would be visible here. */
static const hb_app_t s_plain = {
    .id = "test-plain", .name = "Plain", .summary = "", .cat = (hb_app_cat_t)0,
    .perms = 0, .needs_scope = false, .needs_confirm = false, .icon = "",
    .start = start_plain, .stop = stop, .tick = NULL, .view = NULL,
};

int main(void)
{
    printf("test_app_arm: the confirmation step\n");
    check("both apps register", hb_app_register(&s_gated) == HB_OK && hb_app_register(&s_plain) == HB_OK);

    /* 1. Unarmed is refused, with the code that says "wrong state" rather than the one that sends the operator to a
     * permissions screen that cannot fix it. */
    const hb_result_t r = hb_app_launch("test-gated");
    check("an unarmed app is refused with HB_ERR_STATE", r == HB_ERR_STATE);
    check("and it did not start", s_starts == 0 && hb_app_state("test-gated") == HB_APP_STOPPED);
    check("and it is still not armed", !hb_app_is_armed("test-gated"));

    /* An app that does not ask for confirmation is unaffected by the rule. */
    check("an app that asks for no confirmation still launches",
          hb_app_launch("test-plain") == HB_OK && s_starts_plain == 1 && s_starts == 0);
    hb_app_stop("test-plain");

    /* 2. The arm lets the next launch through. */
    check("arming succeeds", hb_app_arm("test-gated") == HB_OK && hb_app_is_armed("test-gated"));
    check("the armed app launches", hb_app_launch("test-gated") == HB_OK);
    check("and it started", s_starts == 1 && hb_app_state("test-gated") == HB_APP_RUNNING);

    /* 3. The launch consumed the arm. */
    check("the launch consumed the arm", !hb_app_is_armed("test-gated"));

    /* 4a. A stop takes the arm with it. */
    hb_app_arm("test-gated");
    hb_app_stop("test-gated");
    check("a stop disarms", !hb_app_is_armed("test-gated"));
    check("so the next launch is refused again", hb_app_launch("test-gated") == HB_ERR_STATE);

    /* 4b. And so does the scope ending: the confirmation was given for that scope. */
    hb_app_arm("test-gated");
    hb_app_disarm_all("the scope it was armed for ended");
    check("a closed scope disarms", !hb_app_is_armed("test-gated"));

    printf("test_app_arm: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
