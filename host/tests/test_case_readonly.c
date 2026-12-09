// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// A case whose chain does not agree with itself opens read-only, and says so.
//
// The decision: the operator is not locked out of their own evidence when the chain breaks, and nothing is filed into
// a case the device cannot vouch for. Today a case opens into the same writable state whatever the card says, so the
// first record after a disagreement lands on top of it and the operator is told nothing.
//
// This suite asserts the correct behaviour, so it is red until the open reads the state back and the writer refuses.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <glob.h>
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

/* A capture lands under a hashed name, so the check is that a file in the case still carries the record's hash -
 * which is what "the evidence is still there to be exported" means. */
static bool capture_with(const char *dir, const char *needle)
{
    char pat[256];
    snprintf(pat, sizeof pat, "%s/*", dir);
    glob_t g;
    if (glob(pat, 0, NULL, &g) != 0) return false;
    bool found = false;
    for (size_t i = 0; i < g.gl_pathc && !found; i++) {
        FILE *f = fopen(g.gl_pathv[i], "rb");
        if (!f) continue;
        char b[4096];
        const size_t n = fread(b, 1, sizeof b - 1, f);
        fclose(f);
        b[n] = 0;
        if (strstr(b, needle) || strstr(g.gl_pathv[i], needle)) found = true;
    }
    globfree(&g);
    return found;
}

int main(void)
{
    const char *root = "/tmp/hb-readonly";
    char cmd[512], state[256], cdir[256];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);
    snprintf(state, sizeof state, "%s/chain/CASE-9101.json", root);
    snprintf(cdir, sizeof cdir, "%s/cases/CASE-9101/captures", root);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9101", "readonly") == HB_OK);
    char sha[65];
    check("a record lands", hb_evidence_write("one.txt", "one", 3, "suite", sha, sizeof sha) == HB_OK);
    check("and it is on the card", capture_with(cdir, "one"));

    /* The card is edited behind the device while it was off, which is the case the open is supposed to catch. */
    put(state, "{\"count\":7,\"head\":\"00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff\"}\n");
    check("the case reopens", hb_evidence_init() == HB_OK);

    const hb_result_t w = hb_evidence_write("two.txt", "two", 3, "suite", sha, sizeof sha);
    check("a record is refused into a case whose chain disagrees", w != HB_OK);
    check("the refusal says the case is open read-only", strstr(hb_result_name(w), "read-only") != NULL);
    check("the evidence already in the case is still readable", capture_with(cdir, "one"));

    printf("test_case_readonly: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
