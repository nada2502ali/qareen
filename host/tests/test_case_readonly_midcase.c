// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// The read-only state is entered mid-case, at the write that noticed, not only at an open.
//
// A device can run for hours with a chain file that was changed underneath it. The write that notices refuses with
// "the authorisation could not be recorded" and then the case carries on accepting records, which is the case being
// told about a failed write instead of being stopped.
//
// This suite asserts the correct behaviour, so it is red until a failed read-back puts the case into read-only.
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
    const char *root = "/tmp/hb-readonly-mid";
    char cmd[512], state[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(state, sizeof state, "%s/chain/CASE-9102.json", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9102", "midcase") == HB_OK);
    char sha[65];
    check("a record lands", hb_evidence_write("one.txt", "one", 3, "suite", sha, sizeof sha) == HB_OK);

    put(state, "{\"count\":7,\"head\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\"}\n");
    const hb_result_t first = hb_evidence_write("two.txt", "two", 3, "suite", sha, sizeof sha);
    check("the write that notices is refused", first == HB_ERR_UNRECORDED);

    /* The next one must not be a repeat of the same message: the case has stopped accepting, and that is the thing
     * the operator has to be told. */
    const hb_result_t second = hb_evidence_write("three.txt", "three", 5, "suite", sha, sizeof sha);
    check("the case then refuses as read-only", second != HB_ERR_UNRECORDED);
    check("and says so in the sentence", strstr(hb_result_name(second), "read-only") != NULL);

    printf("test_case_readonly_midcase: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
