// deps: ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_console.c ../../components/qareen/src/core/hb_trust.c ../../components/qareen/src/core/hb_console_readonly.c ../../components/qareen/src/core/hb_lock.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../../components/qareen/interfaces/hb_radio.c ../tests/stub_hal.c ../tests/stub_sys_delay.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c ../../components/qareen/src/core/hb_card.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Item 33: a person can begin a real case, the id is generated, and it is unique across reboots.
//
// hb_evidence_case_begin() has no firmware caller: the only way a case is ever begun is the generation inside
// hb_evidence_init(), which names it "unassigned" because the press that would have called this does not exist. So
// every record on every device is filed under one name, and the operator has no way to say which case this is.
//
// This suite asserts the correct behaviour, so it is red until the console answers `case begin`.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_console.h"
#include "hb_lock.h"
#include "hb_evidence.h"
#include "hb_scope.h"
#include "hb_boottrust.h"
#include "hb_token.h"
#include "hb_sys.h"
#include "hb_time.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static bool name_in_package(const char *root, const char *id, const char *want)
{
    char path[256], got[512] = {0};
    snprintf(path, sizeof path, "%s/cases/%s/case.json", root, id);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    const size_t n = fread(got, 1, sizeof got - 1, f);
    fclose(f);
    got[n] = 0;
    char needle[128];
    snprintf(needle, sizeof needle, "\"name\":\"%s\"", want);
    return strstr(got, needle) != NULL;
}

/* The same file read as a plain needle: the helper above wraps what it is given in a "name" field, and these
 * assertions are about fields that are not the name. */
static bool field_in_package(const char *root, const char *id, const char *needle)
{
    char path[256], got[512] = {0};
    snprintf(path, sizeof path, "%s/cases/%s/case.json", root, id);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    const size_t n = fread(got, 1, sizeof got - 1, f);
    fclose(f);
    got[n] = 0;
    return strstr(got, needle) != NULL;
}

/* The console's other dependencies, stubbed: this suite is about the gate, not about the boot
 * decision or the token check, and a test that links half the component to ask one question hides
 * which of them refused. */
hb_boot_state_t hb_boot_trust_state(char *why, size_t wn) { (void)why; (void)wn; return (hb_boot_state_t)0; }
const char *hb_boot_state_name(hb_boot_state_t s) { (void)s; return "ok"; }
bool hb_scope_active(void) { return false; }
bool hb_scope_confirmed(void) { return false; }
/* The scope module is stubbed: this suite asks whether the console refused before the PIN and
 * recorded when it did not, not whether a token file verifies - that is hb_scope's own suite. */
static int s_scope_installs;
hb_result_t hb_scope_install_token_file(const char *p) { (void)p; s_scope_installs++; return HB_OK; }
/* The console installs a token from the cable as well as from a file, so its body calls this and the hex writer beside
 * it. This suite measures the case ledger; the scope writer is not linked, for the same reason hb_token_covers and
 * hb_perm_revoke_all are faked here. */
hb_result_t hb_scope_install_token(const uint8_t *blob, size_t len)
{
    (void)blob; (void)len;
    s_scope_installs++;
    return HB_OK;
}
bool hb_scope_hex_append(const char *hex, uint8_t *buf, size_t *len, size_t cap)
{
    (void)hex; (void)buf; (void)len; (void)cap;
    return false;
}
const char *hb_scope_last_refusal(void) { return "not a token"; }
const hb_scope_t *hb_scope_current(void) { static hb_scope_t s; return &s; }
uint32_t hb_scope_token_effects(void) { return 0; }
uint32_t hb_perm_granted(void) { return 0; }
/* N1: hb_console.c resolves a permission name before it writes the grant, and this suite stubs the store. */
bool hb_perm_from_name(const char *n, uint32_t *o) { (void)n; (void)o; return false; }
const char *hb_perm_name(uint32_t b) { (void)b; return "stubbed"; }
hb_result_t hb_perm_grant(uint32_t m) { (void)m; return HB_OK; }
/* The gate itself is stubbed to allow: this suite asks whether the console asked for the PIN, not
 * whether the device's scope token is valid - that is the gate's own suite. With the real gate in
 * the link every write stops at "no valid scope token" and the console's refusal is untestable. */
/* Q399: the console now has a revoke-all write, so its body calls this. The suite measures the gate, not the
 * permission store, one function of which it already fakes. */
void hb_perm_revoke_all(void) { }

hb_gate_decision_t hb_gate_check_target(hb_effect_t e, uint32_t ip_be, hb_authority_t auth)
{
    (void)e; (void)ip_be;
    return HB_GATE_ALLOW;
}
hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e, uint32_t ip_be,
                                  int64_t now_unix, hb_clock_t clock)
{
    (void)t; (void)e; (void)ip_be; (void)now_unix; (void)clock;
    return HB_TOKEN_OK;
}
const hb_sys_state_t *hb_sys_state(void) { static hb_sys_state_t st; return &st; }
const char *hb_sys_time_str(void) { return "--:--"; }
hb_clock_t hb_time_clock(void) { return HB_CLOCK_UNSET; }
void vTaskDelay(uint32_t t) { (void)t; }

static int s_ap_on_calls;
hb_result_t hb_netmgr_effect_ap_on(void) { s_ap_on_calls++; return HB_OK; }
hb_result_t hb_netmgr_effect_ap_off(void) { return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_on(void) { return HB_OK; }
hb_result_t hb_netmgr_effect_xfer_off(void) { return HB_OK; }
const char *hb_netmgr_ap_ssid(void) { return "hb-test"; }
const char *hb_netmgr_token(void) { return "tok"; }
bool hb_netmgr_ap_running(void) { return s_ap_on_calls > 0; }
bool hb_netmgr_xfer_enabled(void) { return false; }
hb_result_t hb_netmgr_join(const char *ssid, const char *pass) { (void)ssid; (void)pass; return HB_OK; }

int main(void)
{
    const char *root = "/tmp/hb-casebegin";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    check("init", hb_evidence_init() == HB_OK);
    /* No stopgap: a device that has never been told which case this is has no case, and says so. */
    check("no case is open before the press", hb_evidence_case()[0] == 0);

    /* The press. A generated id, a name that came from the person, and no id typed anywhere. */
    hb_console_line("case begin survey");
    char id1[24];
    snprintf(id1, sizeof id1, "%s", hb_evidence_case());
    check("the command begins a case", id1[0] != 0);
    check("the id is namespace then counter", strncmp(id1, "00000000-", 9) == 0 && id1[9] >= '0' && id1[9] <= '9');
    check("the name is in the package", name_in_package(root, id1, "survey"));

    /* A second press is a second case: the counter only goes up. */
    hb_console_line("case begin second");
    char id2[24];
    snprintf(id2, sizeof id2, "%s", hb_evidence_case());
    check("a second press gives a different id", strcmp(id2, id1) != 0);

    /* Across a reboot: the store is the source, the card is only a floor. */
    check("the case reloads", hb_evidence_init() == HB_OK);
    check("and it is the one that was begun", strcmp(hb_evidence_case(), id2) == 0);
    hb_console_line("case begin third");
    char id3[24];
    snprintf(id3, sizeof id3, "%s", hb_evidence_case());
    check("a press after a reboot gives a third id", strcmp(id3, id2) != 0 && strcmp(id3, id1) != 0);

    /* No name is not broken: the case still begins and the id is still generated. */
    hb_console_line("case begin");
    char id4[24];
    snprintf(id4, sizeof id4, "%s", hb_evidence_case());
    check("a press with no name still begins a case", strcmp(id4, id3) != 0);
    check("and its id is generated too", strncmp(id4, "00000000-", 9) == 0);

    /* How the case was opened is in the record, not only in RAM. The labelled override is the one path that records
     * it as not verified, with the verifier's sentence, so a case read off the card next year says how it was opened
     * instead of looking like every other one.
     *
     * D25: an ordinary open of a case with nothing in it records null, not true. The field used to claim the strongest
     * thing it can - verified - beside a note saying there was nothing to verify, which is the pair this suite was
     * asserting. Three answers: true (read and agreed), false (read and disagreed), null (nothing to read). */
    check("an ordinary open of an empty case records that there was nothing to check",
          field_in_package(root, id4, "\"chain_verified\":null"));
    check("and the device does not call an empty chain verified", !hb_evidence_case_chain_verified());
    hb_console_line("case unverified CASE-9101 operator override");
    check("the labelled override opens a case", strcmp(hb_evidence_case(), "CASE-9101") == 0);
    check("and the device knows the chain was not vouched for", !hb_evidence_case_chain_verified());
    check("the record carries the flag", field_in_package(root, "CASE-9101", "\"chain_verified\":false"));
    check("the record carries the reason", field_in_package(root, "CASE-9101", "unverified chain"));
    hb_console_line("case begin after the override");
    check("a later ordinary open is not left carrying the override's answer", !hb_evidence_case_chain_verified());
    check("and its record says there was nothing to check",
          field_in_package(root, hb_evidence_case(), "\"chain_verified\":null"));

    /* The open checks the chain it is about to file into, and that check is why a case cannot be re-opened on top of
     * evidence this build cannot vouch for. Everything below is one plant and the one way past it. */
    hb_console_line("case begin with evidence");
    char id5[24];
    snprintf(id5, sizeof id5, "%s", hb_evidence_case());
    check("a fresh case for the plant", id5[0] != 0);
    char sha[65];
    check("a record is filed into it",
          hb_evidence_write("plant.txt", "one", 3, "suite", sha, sizeof sha) == HB_OK);
    hb_console_line("case begin another");
    char id6[24];
    snprintf(id6, sizeof id6, "%s", hb_evidence_case());
    check("another case opens, so the planted one is not the case in force", strcmp(id6, id5) != 0);

    /* 1. The ordinary open of a case whose chain carries a record refuses. On the host there is no station key, so
     *    the chain cannot be vouched for and the verdict is the unsigned one; the point is that the open refuses and
     *    the sentence says which check failed, not that a case could not be opened. */
    check("re-opening a case with records is refused", hb_evidence_case_begin(id5, "with evidence") != HB_OK);
    check("the refusal names the chain as the reason", strstr(hb_evidence_case_refusal(), "signed head") != NULL);
    check("the case in force is unchanged", strcmp(hb_evidence_case(), id6) == 0);
    check("and the refused case gained nothing", hb_evidence_count() == 0);

    /* 2. Two plants, because the refusal has to name the link and not just the chain: an artifact on the card that
     *    no record names, then a record whose bytes no longer hash to it. The capture is stored under a name built
     *    from the artifact's own digest, so the path is taken from the digest hb_evidence_write returned. */
    {
        char cp[256];
        snprintf(cp, sizeof cp, "%s/cases/%s/captures/stray.txt", root, id5);
        FILE *f = fopen(cp, "wb");
        if (f == NULL) { printf("cannot plant at %s\n", cp); return 1; }
        fputs("nobody recorded this", f);
        fclose(f);
    }
    check("re-opening a case with an unrecorded artifact is refused",
          hb_evidence_case_begin(id5, "with evidence") != HB_OK);
    check("the refusal names the artifact",
          strstr(hb_evidence_case_refusal(), "no record names") != NULL &&
          strstr(hb_evidence_case_refusal(), "stray.txt") != NULL);
    {
        char cp[256];
        snprintf(cp, sizeof cp, "%s/cases/%s/captures/stray.txt", root, id5);
        remove(cp);
    }

    /* The record's own bytes, changed under it. */
    {
        char cp[256];
        snprintf(cp, sizeof cp, "%s/cases/%s/captures/plant-%.16s.json", root, id5, sha);
        FILE *f = fopen(cp, "wb");
        if (f == NULL) { printf("cannot plant at %s\n", cp); return 1; }
        fputs("tampered", f);
        fclose(f);
    }
    check("re-opening a tampered case is refused", hb_evidence_case_begin(id5, "with evidence") != HB_OK);
    check("the refusal names the record and the file",
          strstr(hb_evidence_case_refusal(), "record 1") != NULL &&
          strstr(hb_evidence_case_refusal(), "does not hash") != NULL &&
          strstr(hb_evidence_case_refusal(), "plant-") != NULL);
    check("the case in force is still unchanged", strcmp(hb_evidence_case(), id6) == 0);

    /* 3. The console path: attaching to that id is refused and the screen carries the verifier's sentence. */
    {
        char line[128];
        snprintf(line, sizeof line, "case attach %s with evidence", id5);
        hb_console_line(line);
        check("the console refusal carries the verifier's sentence",
              strstr(hb_evidence_case_refusal(), "does not hash") != NULL);
    }

    /* 4. The override opens it anyway, and the record carries that this is how it was opened. */
    check("the override opens the case the chain could not vouch for",
          hb_evidence_case_begin_unverified(id5, "with evidence", "operator opened it on an unverified chain") == HB_OK);
    check("and it is the case in force", strcmp(hb_evidence_case(), id5) == 0);
    check("the record says the chain was not vouched for", field_in_package(root, id5, "\"chain_verified\":false"));
    check("the record carries the reason", field_in_package(root, id5, "operator opened it on an unverified chain"));
    check("the device agrees", !hb_evidence_case_chain_verified());
    check("the refusal sentence is cleared by a successful open", hb_evidence_case_refusal()[0] == 0);

    printf("test_case_begin: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
