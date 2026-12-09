// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q377 closed: a chain state whose head is shorter than 64 hex characters is parsed as valid.
//
// chain_load() accepts the file when sscanf() reads the count and the head string; the head loop then stops at
// the first missing hex pair and leaves the rest of s_chain.head zero. So a truncated state file loads as a
// chain with a real count and a head that is mostly zeros, and every later comparison is against a head the
// file never carried. The correct behaviour is that the state is unreadable - the file opened and cannot be
// trusted - which verify already has a verdict for (HB_ERR_CHAIN_UNREADABLE).
//
// This suite asserts the correct behaviour, so it is red until the parse checks the head's length.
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
    const char *root = "/tmp/hb-short-head";
    char cmd[512], state[256], cpath[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases/CASE-9002 %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(cpath, sizeof cpath, "%s/cases/CASE-9002", root);
    snprintf(state, sizeof state, "%s/chain/CASE-9002.json", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9002", "short head") == HB_OK);

    /* Four hex characters where sixty-four belong: the file is on the card, it opens, and it is not a state. */
    put(state, "{\"count\":2,\"head\":\"abcd\"}");
    char why[256] = "";
    const hb_result_t r = hb_evidence_verify(why, sizeof why);
    printf("  short head: result %d, why \"%s\"\n", (int)r, why);
    uint8_t head[HB_CHAIN_HASH_LEN];
    uint32_t count = 0;
    hb_evidence_chain_head(head, &count);
    printf("  loaded anyway: count %u, head %02x%02x%02x%02x...\n", (unsigned)count,
           head[0], head[1], head[2], head[3]);
    check("a head shorter than 64 hex characters is not accepted as a parsed state",
          r == HB_ERR_CHAIN_UNREADABLE);

    printf("chain short head: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
