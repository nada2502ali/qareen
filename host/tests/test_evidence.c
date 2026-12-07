// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// libs: mbedcrypto
// Q197: the record path has never run on the host. hb_evidence_write was a stub in the render
// harness, so every claim about what a record does - a duplicate, a missing artifact, a chain
// that recomputes - rested on reading the code. This suite runs the real writer against a card
// in /tmp and asserts what it leaves there.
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
    const char *root = "/tmp/hb-evidence-test";
    char cmd[512];
    /* The device's evidence volume is formatted with cases/ already there; a bare temp
     * directory is not, and the writer does not create its own parent. */
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases", root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9001", "test case") == HB_OK);
    check("the case is the one that began", strcmp(hb_evidence_case(), "CASE-9001") == 0);

    const char *bytes = "the same bytes, twice\n";
    char sha1[65] = "", sha2[65] = "";
    const hb_result_t w1 = hb_evidence_write("note.txt", bytes, strlen(bytes), "test", sha1, sizeof sha1);
    check("a first write is a write", w1 == HB_OK);
    if (w1 != HB_OK) printf("  (first write returned %d: %s)\n", (int)w1, hb_result_name(w1));
    check("the digest comes back, full width", strlen(sha1) == 64);

    /* Q199 face 1: the same bytes are a record that exists, not a failure and not a second
     * record. */
    check("identical bytes are a record that exists",
          hb_evidence_write("note.txt", bytes, strlen(bytes), "test", sha2, sizeof sha2)
              == HB_ERR_ALREADY_RECORDED);
    check("and the digest is the same either way", strcmp(sha1, sha2) == 0);

    char art[512];
    snprintf(art, sizeof art, "%s/cases/CASE-9001/captures/note-%.16s.json", root, sha1);
    check("the artifact the metadata names exists", exists(art));
    remove(art);
    check("it can be removed behind the record's back", !exists(art));
    check("a record whose artifact is missing is still a record",
          hb_evidence_write("note.txt", bytes, strlen(bytes), "test", NULL, 0)
              == HB_ERR_ALREADY_RECORDED);
    check("and the artifact is put back", exists(art));

    /* A metadata file that names some other artifact is not evidence that anything was
     * recorded: the branch refuses instead of following it. */
    char meta[512];
    /* The metadata path appends ".json" to a name that already ends in ".json", so the file on
     * the card is note-<digest>.json.json. Ugly, and consistent: the writer reads the same path
     * it writes. Recorded as a review note rather than changed here, because renaming it would
     * orphan the metadata of every record already written. */
    snprintf(meta, sizeof meta, "%s/cases/CASE-9001/metadata/note-%.16s.json.json", root, sha1);
    FILE *m = fopen(meta, "wb");
    if (m) {
        fprintf(m, "{\"file\":\"somewhere-else.json\",\"bytes\":1}\n");
        fclose(m);
    }
    const hb_result_t w4 = hb_evidence_write("note.txt", bytes, strlen(bytes), "test", NULL, 0);
    if (w4 != HB_ERR_UNRECORDED) printf("  (corrupt metadata write returned %d: %s)\n", (int)w4, hb_result_name(w4));
    check("metadata naming another artifact is refused", w4 == HB_ERR_UNRECORDED);

    char why[128] = "";
    const hb_result_t v = hb_evidence_verify(why, sizeof why);
    printf("  verify: %d (%s)\n", (int)v, why);
    check("the chain does not claim to be intact after that damage", v != HB_OK);

    snprintf(cmd, sizeof cmd, "rm -rf %s", root);
    if (system(cmd) != 0) printf("  (could not remove %s)\n", root);
    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
