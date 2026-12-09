// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q225 closed: the legacy chain is deleted when the new file is parsed, not when it exists.
//
// The dangerous state is a card carrying both: a state at the new path that opened and did not parse, and a
// good copy in the case directory. The load sets s_chain_unreadable and must leave the case-directory copy
// exactly as it is - the only good copy of the chain must not go with the open. This suite builds that state and
// asserts the copy survives byte for byte, so the branch that removes it on the strength of the open alone goes
// red here.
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

static char *slurp(const char *p)
{
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    static char buf[512];
    const size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    return buf;
}

int main(void)
{
    const char *root = "/tmp/hb-legacy-kept";
    char cmd[512], state[256], legacy[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(state, sizeof state, "%s/chain/CASE-9006.json", root);
    snprintf(legacy, sizeof legacy, "%s/cases/CASE-9006/chain.json", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9006", "legacy kept") == HB_OK);
    char sha[65] = "";
    const char *bytes = "one record, then two copies of the state\n";
    check("a record is written", hb_evidence_write("note.txt", bytes, strlen(bytes), "test", sha, sizeof sha) == HB_OK);

    /* A good copy in the case directory, the way a card written before Q209 closed has one. */
    char *good = slurp(state);
    check("the new state can be read", good != NULL);
    char copy[512] = "";
    if (good) snprintf(copy, sizeof copy, "%s", good);
    FILE *f = fopen(legacy, "wb");
    check("the case-directory copy is written", f != NULL);
    if (f) { fputs(copy, f); fclose(f); }

    /* Then the new state is corrupted, the way a bad write leaves it. */
    f = fopen(state, "wb");
    check("the new state can be corrupted", f != NULL);
    if (f) { fputs("{\"count\":", f); fclose(f); }
    /* Override: the re-open is to force a chain re-read, and the chain here cannot be vouched for (see
     * test_chain_legacy). */
    check("the case begins again", hb_evidence_case_begin_unverified("CASE-9006", "legacy kept",
            "the suite re-opens to force a chain re-read") == HB_OK);

    char why[256] = "";
    const hb_result_t r = hb_evidence_verify(why, sizeof why);
    printf("  unreadable, good copy present: result %d, why \"%s\"\n", (int)r, why);
    check("the verdict is CHAIN_UNREADABLE", r == HB_ERR_CHAIN_UNREADABLE);

    char *after = slurp(legacy);
    check("the good copy in the case directory is still there", after != NULL);
    check("and it is unchanged, byte for byte", after && strcmp(after, copy) == 0);

    printf("chain legacy kept: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
