// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q548 closed: the chain state's rename was not made durable while the artifact's was.
//
// chain_save() had its own copy of the write sequence - temp, flush, fsync, rename - and stopped
// before the directory sync that write_artifact_atomic() does straight after its rename. A power
// cut after a chain save could then leave the record on the card and the chain state at the
// previous count and head, and the next write's own check (chain_agrees_with_card) would end the
// case for a reason the write ordering created.
//
// What is measured: the chain state's write syncs its directory, and it is the last thing a record
// write syncs, because the chain state is written after the artifact and the metadata. What is not
// measured: the readonly branch that a reverted chain state reaches. A write reloads the card's
// state before it checks, so a suite cannot put the card and the device into disagreement from
// outside the process - the two attempts made here (a card state behind the device's, then ahead of
// it) both agreed and both wrote, which says the branch needs the card to move inside one write
// rather than between two. That is a different row's subject and this one does not claim it.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "hb_evidence.h"
#include "hb_crypto.h"

/* the instrument in hb_store.c, host build only */
extern unsigned hb_store_sync_dir_calls;
extern char hb_store_sync_dir_last[256];

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

int main(void)
{
    const char *root = "/tmp/hb-chain-durable";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9401", "chain durability") == HB_OK);

    char why[128] = {0};
    check("the case is not readonly to start", !hb_evidence_case_readonly(why, sizeof why));

    /* One record. The artifact, the metadata and the chain state are three writes, and the chain
     * state is the last of them, so the last directory sync of this call is the chain's. */
    const unsigned before = hb_store_sync_dir_calls;
    char sha[65];
    const hb_result_t w = hb_evidence_write("durable.txt", "one record", 10, "test", sha, sizeof sha);
    check("the record is written", w == HB_OK);
    check("the write synced directories at all", hb_store_sync_dir_calls > before);
    const char *tail = strstr(hb_store_sync_dir_last, "/chain");
    check("the last directory synced is the chain state's, so its rename is durable like the artifact's",
          tail != NULL && tail[6] == 0);
    printf("  syncs during the write: %u, last: %s\n", hb_store_sync_dir_calls - before, hb_store_sync_dir_last);

    printf("test_chain_durable: %d checks, %d failures\n", s_pass + s_fail, s_fail);
    return s_fail ? 1 : 0;
}
