// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q209 closed: a chain state that is still in the old location - inside the case directory, where a rollback can
// remove it - must be reported as that, not accepted as a clean chain. The reader that used to accept it
// silently is chain_load()'s legacy fallback; the verdict is hb_evidence_verify()'s HB_ERR_CHAIN_LEGACY.
//
// This suite builds the state the row is about: a case whose chain.json exists only at the old path. Verify
// must name the old location, and when the state is at the new path the legacy verdict must not appear.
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
    const char *root = "/tmp/hb-legacy-test";
    char cmd[512], legacy[256], modern[256], dir[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases/CASE-9001 %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(dir, sizeof dir, "%s/cases/CASE-9001", root);
    snprintf(legacy, sizeof legacy, "%s/chain.json", dir);
    snprintf(modern, sizeof modern, "%s/chain/CASE-9001.json", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9001", "legacy case") == HB_OK);

    /* The state the row is about: the state is at the old location and it cannot be moved, because the new
     * path is blocked. A legacy state that CAN be moved is migrated on load and then the verdict is not this
     * one - so the block is what makes the row's state, not a detail of the fixture. */
    {
        char block[256], c[300];
        snprintf(block, sizeof block, "%s/chain", root);
        snprintf(c, sizeof c, "chmod 0500 %s", block);
        if (system(c) != 0) { printf("cannot block %s\n", block); return 1; }
    }
    put(legacy, "{\"count\":1,\"head\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}");
    char why[256] = "";
    hb_result_t r = hb_evidence_verify(why, sizeof why);
    printf("  legacy only: result %d, why \"%s\"\n", (int)r, why);
    check("a chain state in the old location is reported as legacy", r == HB_ERR_CHAIN_LEGACY);
    check("the verdict says where it is", strstr(why, "old location") != NULL);
    check("the verdict says a rollback can remove it", strstr(why, "rollback") != NULL);

    /* Unblock the new path and drop the old file: the legacy verdict must not appear. */
    {
        char c[300];
        snprintf(c, sizeof c, "chmod 0755 %s/chain", root);
        if (system(c) != 0) { printf("cannot unblock the new path\n"); return 1; }
    }
    remove(legacy);
    put(modern, "{\"count\":1,\"head\":\"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}");
    /* A case change is what makes the device re-read the state; the load is cached otherwise, which is Q3 closed. */
    /* The re-open is here to force a chain re-read, and the chain at this point carries a count with no index:
     * the ordinary open refuses that, by design. The labelled override is the documented way to open a case the
     * device cannot vouch for, so the suite uses it and the record says so. */
    check("the case begins again", hb_evidence_case_begin_unverified("CASE-9001", "legacy case",
            "the suite re-opens to force a chain re-read") == HB_OK);
    why[0] = 0;
    r = hb_evidence_verify(why, sizeof why);
    printf("  new location: result %d, why \"%s\"\n", (int)r, why);
    check("a chain state at the new location is not reported as legacy", r != HB_ERR_CHAIN_LEGACY);

    printf("chain legacy: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
