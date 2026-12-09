// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q394 closed: the CHAIN_UNREADABLE sentence names the case-directory copy as still on the card without looking.
//
// When the state at <root>/chain/<CASE>.json opens and does not parse, verify answers CHAIN_UNREADABLE and says
// "the copy in the case directory is still on the card". Nothing checked that. On a card written by this build
// there is no case-directory copy: chain_save() writes the new path and a successful load removes the legacy
// file (Q209 closed). So the one sentence an operator acts on points at a file that is not there, and the verdict
// reads as "a good copy exists" when the chain is in fact gone.
//
// This suite asserts the correct behaviour, so it is red until the sentence checks before it claims.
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

static bool exists(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0;
}

int main(void)
{
    const char *root = "/tmp/hb-unreadable-sentence";
    char cmd[512], state[256], legacy[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(state, sizeof state, "%s/chain/CASE-9004.json", root);
    snprintf(legacy, sizeof legacy, "%s/cases/CASE-9004/chain.json", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9004", "unreadable sentence") == HB_OK);
    char sha[65] = "";
    const char *bytes = "one record, so there is a state to corrupt\n";
    check("a record is written", hb_evidence_write("note.txt", bytes, strlen(bytes), "test", sha, sizeof sha) == HB_OK);
    check("the state is at the new path", exists(state));
    check("and there is no copy in the case directory", !exists(legacy));

    /* Corrupt the state the way a bad write does, then make the device read it again: the load is cached, so
     * a case change is what forces the read (Q3 closed). */
    FILE *f = fopen(state, "wb");
    check("the state can be corrupted", f != NULL);
    if (f) { fputs("{\"count\":", f); fclose(f); }
    /* Override: the re-open is to force a chain re-read, and this chain is the unreadable one on purpose. */
    check("the case begins again", hb_evidence_case_begin_unverified("CASE-9004", "unreadable sentence",
            "the suite re-opens to force a chain re-read") == HB_OK);

    char why[256] = "";
    const hb_result_t r = hb_evidence_verify(why, sizeof why);
    printf("  unreadable: result %d, why \"%s\"\n", (int)r, why);
    check("the verdict is CHAIN_UNREADABLE", r == HB_ERR_CHAIN_UNREADABLE);
    check("no copy is in the case directory to be named", !exists(legacy));
    check("the sentence does not promise a copy that is not on the card",
          strstr(why, "copy in the case directory") == NULL);

    printf("chain unreadable sentence: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
