// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q214 closed: a device with no key reported a present checkpoint as CHAIN BROKEN.
//
// A checkpoint carries a key id in its first four bytes. A device that does not hold that key cannot check the
// signature at all, and that is not a finding about the evidence: it is a checkpoint this device cannot read.
// The three verdicts must stay three - present and unverifiable (CHAIN_UNCHECKED), absent (CHAIN_UNSIGNED),
// wrong signature (CHAIN_BROKEN) - because the middle one is the only one that tells an operator the records
// themselves are fine.
//
// This suite goes red if the three collapse back into two.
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
    const char *root = "/tmp/hb-no-key";
    char cmd[512], sig[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(sig, sizeof sig, "%s/cases/CASE-9005/chain.sig", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9005", "no key") == HB_OK);
    char sha[65] = "";
    const char *bytes = "one record under a checkpoint this device cannot check\n";
    check("a record is written", hb_evidence_write("note.txt", bytes, strlen(bytes), "test", sha, sizeof sha) == HB_OK);

    /* A checkpoint under a key id this device does not hold, with a signature-shaped tail. */
    const unsigned key_id = 0xDEADBEEFu;
    uint8_t blob[4 + 64];
    blob[0] = (uint8_t)(key_id & 0xff);
    blob[1] = (uint8_t)((key_id >> 8) & 0xff);
    blob[2] = (uint8_t)((key_id >> 16) & 0xff);
    blob[3] = (uint8_t)((key_id >> 24) & 0xff);
    for (int i = 0; i < 64; i++) blob[4 + i] = (uint8_t)(i + 1);
    FILE *f = fopen(sig, "wb");
    check("the checkpoint is written", f != NULL);
    if (f) { fwrite(blob, 1, sizeof blob, f); fclose(f); }

    char why[256] = "";
    const hb_result_t r = hb_evidence_verify(why, sizeof why);
    printf("  no key: result %d, why \"%s\"\n", (int)r, why);
    check("a checkpoint this device cannot check is not a broken chain", r != HB_ERR_CHAIN_BROKEN);
    check("and it is not absence either", r != HB_ERR_CHAIN_UNSIGNED);
    check("it is the unverified verdict", r == HB_ERR_CHAIN_UNCHECKED);
    check("the sentence names the key that would check it", strstr(why, "3735928559") != NULL);
    check("the sentence says the records agree", strstr(why, "agree with each other") != NULL);

    printf("chain no key: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
