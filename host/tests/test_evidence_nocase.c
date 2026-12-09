// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// A record written before any case is open is refused with a code that names the missing case.
//
// s_case is initialised to the old shared constant, so the module cannot represent "no case open": a write before
// hb_evidence_init() targets a case named CASE-0001, the mkdir for its directory fails with ENOENT because nothing
// created it, and the caller is told HB_ERR - "failed", with no sentence about a case. The module is guarded by a
// side effect of a call nobody makes.
//
// This suite asserts the correct behaviour, so it is red until s_case starts empty and the writer refuses by name.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include "hb_evidence.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    const char *root = "/tmp/hb-nocase";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    /* Nothing has been initialised: no case is open, and the module has to be able to say so. */
    char sha[65] = {0};
    const hb_result_t before = hb_evidence_write("one.txt", "one", 3, "suite", sha, sizeof sha);
    check("a write before any case is open is refused", before != HB_OK);
    check("the refusal names the missing case", before == HB_ERR_NOCASE);
    check("and no case name is invented", hb_evidence_case()[0] == 0);

    /* Init does not invent a case either: it used to generate one named "unassigned" because nothing called
     * case_begin, and that stopgap is gone now that the console can begin a real one. A device that has never been
     * told which case this is stays in "no case", and says so. */
    check("init", hb_evidence_init() == HB_OK);
    check("init does not invent a case", hb_evidence_case()[0] == 0);
    const hb_result_t still = hb_evidence_write("one.txt", "one", 3, "suite", sha, sizeof sha);
    check("a write after init is still refused by name", still == HB_ERR_NOCASE);

    /* And the same write lands once a case is opened, which is what makes the refusal about the case and not the
     * card. */
    check("a case is opened", hb_evidence_case_new("suite") == HB_OK);
    check("a case is in force", hb_evidence_case()[0] != 0);
    const hb_result_t after = hb_evidence_write("one.txt", "one", 3, "suite", sha, sizeof sha);
    check("the same write lands once a case is open", after == HB_OK);

    printf("test_evidence_nocase: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
