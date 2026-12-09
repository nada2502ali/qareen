// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q371 closed: a chain.sig that is on the card and shorter than 5 bytes is reported as no checkpoint at all.
//
// The read is fread() into a 640-byte buffer and the only test on it is got > 4, so a checkpoint of four bytes
// or fewer falls through to the same branch as a card with no chain.sig on it, and the operator is told "no
// signed head checkpoint on this card". That sentence is false: a checkpoint is on the card. The distinction
// the code already makes elsewhere - present and unverifiable (CHAIN_UNCHECKED) versus absent (CHAIN_UNSIGNED)
// - is the one this path loses.
//
// The record is written by the device's own writer, not by hand: the sig block is reached only after the index
// walk agrees with the records, and a suite that never reaches it proves nothing about this row.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_evidence.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    const char *root = "/tmp/hb-short-sig";
    char cmd[512], sig[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(sig, sizeof sig, "%s/cases/CASE-9003/chain.sig", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9003", "short sig") == HB_OK);
    char sha[65] = "";
    const char *bytes = "one record, so the walk reaches the checkpoint\n";
    check("a record is written", hb_evidence_write("note.txt", bytes, strlen(bytes), "test", sha, sizeof sha) == HB_OK);

    /* Control: with no chain.sig on the card the absent-checkpoint sentence is what the operator gets, so the
     * sentence below is the one this row is about and not a coincidence of the fixture. */
    char why[256] = "";
    hb_result_t r = hb_evidence_verify(why, sizeof why);
    printf("  no sig:    result %d, why \"%s\"\n", (int)r, why);
    check("with no checkpoint the verdict is unsigned", r == HB_ERR_CHAIN_UNSIGNED);

    /* Three bytes where a checkpoint belongs. A station's blob is a key id and a signature. */
    FILE *f = fopen(sig, "wb");
    check("the checkpoint file is written", f != NULL);
    if (f) { fwrite("\x01\x02\x03", 1, 3, f); fclose(f); }

    why[0] = 0;
    r = hb_evidence_verify(why, sizeof why);
    printf("  short sig: result %d, why \"%s\"\n", (int)r, why);
    check("a checkpoint present on the card is not reported as no checkpoint at all",
          r != HB_ERR_CHAIN_UNSIGNED);
    check("the sentence does not tell the operator there is no checkpoint on the card",
          strstr(why, "no signed head") == NULL);

    printf("chain short sig: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
