// deps: ../../components/qareen/src/core/hb_app.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q22 closed: the authorisation record's failure branch, walked with a card that is present and refuses a write.
//
// check_auth_record.py holds the rule in the source - the write's result is assigned, a result that is
// neither HB_OK nor HB_ERR_ALREADY_RECORDED returns HB_ERR_STATE, and both happen before the app starts.
// What it cannot do is take the branch. Until now nothing could: the storage stub could report no card
// or a full one, and both are refused before the writer is reached, so the refusal had never run in a
// suite or on the host. The stub's fail-a-write mode is the state that reaches it.
//
// This suite links the real hb_app.c and the real hb_evidence.c, so the write under test is the product's.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdlib.h>
#include <dirent.h>
#include <glob.h>
#include <sys/stat.h>
#include "hb_app.h"
#include "hb_gate.h"
#include "hb_scope.h"
#include "hb_evidence.h"
#include "hb_event.h"
#include "hb_log.h"

void stub_storage_fail_write(bool on);   /* the mode this suite is about */

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static bool logged_naming(const char *needle)
{
    hb_log_entry_t e;
    for (size_t i = 0; i < hb_log_count(); i++) {
        if (hb_log_get(i, &e) && strstr(e.msg, needle) != NULL) { return true; }
    }
    return false;
}

/* The device symbols hb_app.c reads. Each has a line in stubs-allowed.txt. */
bool hb_perm_check(uint32_t bits) { (void)bits; return true; }
hb_gate_decision_t hb_gate_check(hb_effect_t e, hb_authority_t a) { (void)e; (void)a; return HB_GATE_ALLOW; }
static hb_scope_t s_scope;
const hb_scope_t *hb_scope_current(void) { return &s_scope; }
bool hb_scope_confirmed(void) { return true; }
uint32_t hb_boot_id(void) { return 7; }
int64_t esp_timer_get_time(void) { return 1000; }   /* fixed: the same launch twice is byte-identical */
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }

static int s_starts_ok, s_starts_blocked;
static hb_result_t start_ok(void) { s_starts_ok++; return HB_OK; }
static hb_result_t start_blocked(void) { s_starts_blocked++; return HB_OK; }
static void stop_nothing(void) { }
static lv_obj_t *view_nothing(lv_obj_t *parent) { return parent; }

/* The record lands in <root>/cases/<case>/captures/authorisation.log. The case id is chosen by the
 * writer, so the check is by glob rather than by a name this suite would have to keep in step. */
static int count_records(const char *root)
{
    char pat[512];
    snprintf(pat, sizeof(pat), "%s/cases/*/captures/authorisation*", root);
    glob_t g;
    int n = 0;
    if (glob(pat, 0, NULL, &g) == 0) { n = (int)g.gl_pathc; }
    globfree(&g);
    return n;
}

static void rm_rf(const char *path)
{
    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", path);
    if (system(cmd) != 0) { printf("  (cleanup of %s failed)\n", path); }
}

int main(void)
{
    const char *root = "/tmp/hb-auth-record-card";
    /* A formatted card has the layout the writer expects. The stub's job is the card, not the layout. */
    char prep[600];
    snprintf(prep, sizeof(prep), "rm -rf '%s' && mkdir -p '%s/cases'", root, root);
    if (system(prep) != 0) { printf("  (preparing %s failed)\n", root); }
    setenv("HB_CARD_ROOT", root, 1);
    /* A device begins a case at boot, and the captures directory is that case's. The launch under test is
     * a launch on a device that has a case open, which is the state the product is in. */
    check("a case opens on the card", hb_evidence_case_begin("CASE-0001", "auth record") == HB_OK);

    const hb_app_t offensive = {
        .id = "test-off", .name = "off", .summary = "", .cat = HB_CAT_OFFENSIVE, .perms = 0,
        .needs_scope = false, .needs_confirm = false, .icon = "",
        .start = start_ok, .stop = stop_nothing, .tick = NULL, .view = view_nothing,
    };
    const hb_app_t second = {
        .id = "test-off2", .name = "off2", .summary = "", .cat = HB_CAT_OFFENSIVE, .perms = 0,
        .needs_scope = false, .needs_confirm = false, .icon = "",
        .start = start_blocked, .stop = stop_nothing, .tick = NULL, .view = view_nothing,
    };
    hb_log_init();
    check("both offensive apps register", hb_app_register(&offensive) == HB_OK && hb_app_register(&second) == HB_OK);

    /* 1. The card that works: the record is written before the app runs. */
    const hb_result_t r1 = hb_app_launch("test-off");
    check("with a working card the launch succeeds", r1 == HB_OK);
    check("with a working card the app is running", hb_app_state("test-off") == HB_APP_RUNNING);
    check("with a working card the record file exists", count_records(root) == 1);
    check("with a working card the hook ran once", s_starts_ok == 1);

    /* 2. The card that is present and refuses the write: the launch stops, and says why. */
    stub_storage_fail_write(true);
    const hb_result_t r2 = hb_app_launch("test-off2");
    check("a refused write refuses the launch with the state code", r2 == HB_ERR_STATE);
    check("a refused write leaves the app stopped", hb_app_state("test-off2") == HB_APP_STOPPED);
    check("a refused write does not run the start hook", s_starts_blocked == 0);
    check("a refused write is logged and the line names the record",
          logged_naming("authorisation record not written"));
    check("a refused write does not add a second record", count_records(root) == 1);
    stub_storage_fail_write(false);

    /* 3. The duplicate branch is a success, not a refusal, and that is a property of the writer: the same
     * bytes twice returns HB_ERR_ALREADY_RECORDED. The launch's payload carries the clock, so a second
     * launch is not byte-identical and cannot demonstrate it - saying so here is better than a check that
     * would pass for the wrong reason. */
    char sha_a[65], sha_b[65];
    const char *same = "duplicate bytes for the writer";
    const hb_result_t d1 = hb_evidence_write("dup.txt", same, strlen(same), "test", sha_a, sizeof(sha_a));
    const hb_result_t d2 = hb_evidence_write("dup.txt", same, strlen(same), "test", sha_b, sizeof(sha_b));
    check("the first write of a pair succeeds", d1 == HB_OK);
    check("the second write of the same bytes is ALREADY_RECORDED, which the launch treats as success",
          d2 == HB_ERR_ALREADY_RECORDED);
    check("the duplicate pair reports the same digest", strcmp(sha_a, sha_b) == 0);

    rm_rf(root);
    printf("test_auth_record: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
