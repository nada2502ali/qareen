// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// The write path extends a chain it believes, and the card is the only other witness.
//
// hb_evidence_write() appends to the in-RAM chain, saves the state file and appends the index line, and it checks
// each of those three steps. What it never does is ask the card whether the chain it is about to extend is the chain
// the card holds. So a state file edited while the device was running - a count moved, a head replaced - is
// overwritten by the next save and the record lands on top of a chain the device never had, with every check on the
// path reporting success.
//
// This suite asserts the correct behaviour, so it is red until the writer reads the state back before extending it.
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

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (f) { fputs(text, f); fclose(f); }
}

int main(void)
{
    const char *root = "/tmp/hb-readback";
    char cmd[512], state[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases/CASE-9004 %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(state, sizeof state, "%s/chain/CASE-9004.json", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9004", "readback") == HB_OK);

    /* A record lands on an empty chain, and the state file now names it. */
    char sha[65];
    check("the first record is written",
          hb_evidence_write("one.txt", "one", 3, "suite", sha, sizeof sha) == HB_OK);

    /* The card is edited behind the device: the head is replaced with a hash of nothing in this case and the count
     * moved by one. Nothing else on the card changes. */
    char bogus[160];
    snprintf(bogus, sizeof bogus,
             "{\"count\":7,\"head\":\"%s\"}\n",
             "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff");
    put(state, bogus);

    /* The next write must refuse: the chain it is about to extend is not the chain the card holds. Today the save
     * overwrites the edited file and the record lands, which is the defect this suite is red on. */
    const hb_result_t second = hb_evidence_write("two.txt", "two", 3, "suite", sha, sizeof sha);
    check("a write over a state the card disagrees with is refused", second != HB_OK);
    check("and the refusal says the record is not recorded", second == HB_ERR_UNRECORDED);

    /* The refusal has to leave the card alone: the edited state file is still what a later verify will read, so the
     * device must not have overwritten the evidence of the disagreement with its own version. */
    char got[160] = {0};
    FILE *f = fopen(state, "rb");
    if (f) { size_t n = fread(got, 1, sizeof got - 1, f); got[n] = 0; fclose(f); }
    check("the state file on the card is still the edited one", strcmp(got, bogus) == 0);

    printf("test_chain_readback: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
