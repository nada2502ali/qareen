// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q669: a record exists only when it is complete. The duplicate path returns ALREADY_RECORDED as
// soon as the metadata names an artifact that opens, without looking at the chain link or the index,
// and hb_gate.c answers ALLOW on that code. So the states a power cut can leave - metadata and
// artifact with no index line, or with no chain link - come back as "already recorded", which reads
// as permission.
//
// This suite produces those states by deleting the file the interruption would have been writing,
// which is the same card, and asserts what the writer does with them. It is expected RED on the tree
// before the fix: the last two checks are the defect.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <unistd.h>
#include "hb_evidence.h"
#include "hb_hal.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static bool exists(const char *p)
{
    FILE *f = fopen(p, "rb");
    if (f) { fclose(f); return true; }
    return false;
}

static int count_lines(const char *p)
{
    FILE *f = fopen(p, "rb");
    if (!f) return -1;
    int n = 0, c;
    while ((c = fgetc(f)) != EOF) if (c == '\n') n++;
    fclose(f);
    return n;
}

int main(void)
{
    const char *root = "/tmp/hb-evidence-complete";
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases %s/chain", root, root, root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", root); return 1; }
    setenv("HB_CARD_ROOT", root, 1);

    check("init", hb_evidence_init() == HB_OK);
    check("a case begins", hb_evidence_case_begin("CASE-9101", "the completeness suite") == HB_OK);
    check("the case is the one that began", strcmp(hb_evidence_case(), "CASE-9101") == 0);

    const char *bytes = "one record, written once\n";
    char sha[65] = "";
    check("the first write is a write",
          hb_evidence_write("note.txt", bytes, strlen(bytes), "suite", sha, sizeof sha) == HB_OK);

    char idx[512], chain[512], art[512], meta[512];
    snprintf(idx, sizeof idx, "%s/cases/CASE-9101/index.jsonl", root);
    snprintf(chain, sizeof chain, "%s/chain/CASE-9101.json", root);
    snprintf(art, sizeof art, "%s/cases/CASE-9101/captures/note-%.16s.json", root, sha);
    snprintf(meta, sizeof meta, "%s/cases/CASE-9101/metadata/note-%.16s.json.json", root, sha);

    check("the artifact is on the card", exists(art));
    check("the metadata is on the card", exists(meta));
    check("the index has one line", count_lines(idx) == 1);

    /* the positive control: a complete record, written twice, is one record and one index line */
    check("a complete record written twice is a record that exists",
          hb_evidence_write("note.txt", bytes, strlen(bytes), "suite", NULL, 0) == HB_ERR_ALREADY_RECORDED);
    check("and the index still has one line", count_lines(idx) == 1);

    /* ---- the states a power cut leaves ------------------------------------
     * 1. The index line never landed: the chain append is before it, so this is what a cut between
     *    the chain and the index looks like. The retry must repair the line and report success.
     *    Today it reports ALREADY_RECORDED and the line stays missing, which is the defect. */
    check("the index line can be removed behind the record's back", remove(idx) == 0);
    const hb_result_t r1 = hb_evidence_write("note.txt", bytes, strlen(bytes), "suite", NULL, 0);
    printf("  retry with the index line missing returned %d (%s)\n", (int)r1, hb_result_name(r1));
    check("a record whose index line is missing is not 'already recorded'",
          r1 != HB_ERR_ALREADY_RECORDED);
    check("the index line is put back", count_lines(idx) == 1);

    /* 2. The chain link never landed: metadata and artifact are on the card and the chain does not
     *    name the record. The retry must append the link (and then the index) or refuse, but it must
     *    not answer "already recorded" while the chain is short. */
    check("the chain state can be removed behind the record's back", remove(chain) == 0);
    const hb_result_t r2 = hb_evidence_write("note.txt", bytes, strlen(bytes), "suite", NULL, 0);
    printf("  retry with the chain link missing returned %d (%s)\n", (int)r2, hb_result_name(r2));
    check("a record whose chain link is missing is not 'already recorded'",
          r2 != HB_ERR_ALREADY_RECORDED);
    char why[192] = "";
    const hb_result_t v = hb_evidence_verify(why, sizeof why);
    printf("  verify after the repair: %d (%s)\n", (int)v, why);
    check("the repaired record is chained once", strstr(why, "1 record") != NULL);

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
