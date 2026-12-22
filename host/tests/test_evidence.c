// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// Q197: the record path has never run on the host. hb_evidence_write was a stub in the render
// harness, so every claim about what a record does - a duplicate, a missing artifact, a chain
// that recomputes - rested on reading the code. This suite runs the real writer against a card
// in /tmp and asserts what it leaves there.
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "hb_evidence.h"
#include "hb_crypto.h"
#include "hb_record.h"
#include "stub_hal.h"

static int s_pass, s_fail;
/* Test-only, compiled into the host build by hb_evidence.c under HB_HOST_BUILD. */
extern unsigned hb_evidence_index_opens_test;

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

/* The names in one directory of the open case, newline separated, and how many there are. A record's file name is
 * the writer's business; a test that predicts it tests its own arithmetic. */
static int listdir(const char *cs, const char *sub, char *out, size_t n)
{
    char dir[512];
    snprintf(dir, sizeof dir, "/tmp/hb-evidence-test/cases/%s/%s", cs, sub);
    DIR *d = opendir(dir);
    if (!d) return -1;
    out[0] = 0;
    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        if (count) strncat(out, "\n", n - strlen(out) - 1);
        strncat(out, e->d_name, n - strlen(out) - 1);
        count++;
    }
    closedir(d);
    return count;
}

/* The one name in `after` that is not in `before`: the file the last write created. */
static bool added(const char *before, const char *after, char *out, size_t n)
{
    char buf[4096];
    snprintf(buf, sizeof buf, "%s", after);
    for (char *line = strtok(buf, "\n"); line; line = strtok(NULL, "\n")) {
        char probe[256];
        snprintf(probe, sizeof probe, "\n%s\n", line);
        char wrapped[512];
        snprintf(wrapped, sizeof wrapped, "\n%s\n", before);
        if (!strstr(wrapped, probe)) { snprintf(out, n, "%s", line); return true; }
    }
    return false;
}

/* The bytes of a file, as a count. -1 when it cannot be read, so a missing record and an empty one are different
 * answers. */
static int slurp(const char *p, char *buf, size_t n)
{
    FILE *f = fopen(p, "rb");
    if (!f) return -1;
    const size_t got = fread(buf, 1, n, f);
    fclose(f);
    return (int)got;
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
    /* The case-less boot write, measured again after item 33. It used to be accepted: the module's case defaulted to
     * the old shared constant, the writer made a directory for it, and a boot record appeared under a case nobody
     * began. The fail-frame spec's timed variant turns on which of the two is true, and it is the refusal now. */
    check("init", hb_evidence_init() == HB_OK);
    char sha0[65] = "";
    const hb_result_t w0 = hb_evidence_write("boot-note.txt", "boot\n", 5, "test", sha0, sizeof sha0);
    check("a write with no case open is refused", w0 == HB_ERR_NOCASE);
    check("and no case was invented for it", hb_evidence_case()[0] == 0);
    check("a case begins", hb_evidence_case_begin("CASE-9001", "test case") == HB_OK);
    check("the case is the one that began", strcmp(hb_evidence_case(), "CASE-9001") == 0);
    /* The record count below is this suite's, so the refused write above must leave nothing behind: no case
     * directory, no record, no digest. */
    check("the refused write left no digest", sha0[0] == 0);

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

    /* Q197's fifth check was `v != HB_OK`, which CHAIN_UNSIGNED satisfies on an undamaged case -
     * the auditor measured -41 on two clean records - so it passed whether or not the damage
     * happened. This is the assertion that check was trying to make, made positively: a clean case
     * is exactly CHAIN_UNSIGNED, and the sentence carries the count it verified. */
    {
        char whyc[160] = "";
        const hb_result_t vc = hb_evidence_verify(whyc, sizeof whyc);
        printf("  verify on a clean case: %d (%s)\n", (int)vc, whyc);
        check("a clean case with no signed head is CHAIN_UNSIGNED", vc == HB_ERR_CHAIN_UNSIGNED);
        check("and the sentence carries the count it verified", strstr(whyc, "1 record") != NULL);
    }

    /* Q566: an artifact no record names is a fact about the card that needs no signature to see. Before the scan
     * moved above the checkpoint ladder this could not be reached at all on a case with no chain.sig - the ladder's
     * first rung returned CHAIN_UNSIGNED - so a file copied onto the card by hand was reported as "no signed head".
     * Red on hb_evidence.c before the move, green after. */
    {
        char stray[512];
        snprintf(stray, sizeof stray, "%s/cases/CASE-9001/captures/note-ffffffffffffffff.json", root);
        FILE *f = fopen(stray, "wb");
        if (f) { fputs("{\"copied\":\"by hand\"}\n", f); fclose(f); }
        char whyu[192] = "";
        const hb_result_t vu = hb_evidence_verify(whyu, sizeof whyu);
        printf("  verify with an unlisted artifact: %d (%s)\n", (int)vu, whyu);
        check("an artifact no record names is UNLISTED, not 'no signed head'", vu == HB_ERR_CHAIN_UNLISTED);
        check("and the sentence names what it found", strstr(whyu, "no record names") != NULL);
        remove(stray);
    }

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
    printf("  verify after the metadata was rewritten: %d (%s)\n", (int)v, why);
    check("the chain does not claim to be intact after that damage", v != HB_OK);
    /* and the damage is named for what it is, not just "not ok" */
    check("the verdict names a broken chain", v == HB_ERR_CHAIN_BROKEN);

    /* Q207: chain.json lived inside the case directory, so deleting the directory took the
     * count with it and verify's first branch returned HB_OK - the strongest verdict in the
     * product, on a fresh boot, for a case that had been rolled back. Three assertions, one per
     * layer of the fix: the chain state survives the case directory, the count in NVS catches
     * the state being removed too, and an empty case is its own verdict instead of a pass.
     * hb_evidence_case_begin forgets the cached chain, which is what a reboot does. */
    check("a second, different record is written",
          hb_evidence_write("note2.txt", "different bytes\n", 16, "test", NULL, 0) == HB_OK);
    uint8_t head2[32];
    uint32_t cnt2 = 0;
    hb_evidence_chain_head(head2, &cnt2);
    check("the chain covers two records", cnt2 == 2);

    /* N3: the evidence reserve, driven at both ends. The guard used to be the A8 condition itself -
     * `usage == HB_OK && total > used` - so a card reported full skipped the reserve and took the record, and the
     * decision hb_store.h described in the present tense had no caller here at all. What is asserted is the write and
     * the chain, not the sentence: a full card refuses the record even though this filesystem would have accepted it,
     * and a refusal adds no chain entry. */
    {
        extern void stub_storage_set(bool mounted, uint32_t used_kb, uint32_t total_kb);
        stub_storage_set(true, 3900000, 3900000);
        check("a full card refuses the record",
              hb_evidence_write("full.txt", "no room\n", 8, "test", NULL, 0) != HB_OK);
        stub_storage_set(true, 3899990, 3900000);   /* 10 KB free: inside the 64 KB evidence reserve */
        check("a card inside the reserve refuses the record",
              hb_evidence_write("tight.txt", "no room\n", 8, "test", NULL, 0) != HB_OK);
        uint8_t head3[32];
        uint32_t cnt3 = 0;
        hb_evidence_chain_head(head3, &cnt3);
        check("and neither refusal adds a chain entry", cnt3 == 2);
        stub_storage_set(true, 1300000, 3900000);
        check("a card with room takes the record",
              hb_evidence_write("room.txt", "room\n", 5, "test", NULL, 0) == HB_OK);
    }

    snprintf(cmd, sizeof cmd, "rm -rf %s/cases/CASE-9001", root);
    check("the case directory can be removed behind the chain's back", system(cmd) == 0);
    check("the case opens again, which is what a reboot does",
          hb_evidence_case_begin_unverified("CASE-9001", "test case", "the suite re-opens to force a chain re-read") == HB_OK);
    char why2[160] = "";
    const hb_result_t v2 = hb_evidence_verify(why2, sizeof why2);
    printf("  verify after the case directory was deleted: %d (%s)\n", (int)v2, why2);
    check("a deleted case directory is not an ok chain", v2 != HB_OK);
    check("it is a broken chain: the state still covers the records",
          v2 == HB_ERR_CHAIN_BROKEN);

    snprintf(cmd, sizeof cmd, "rm -rf %s/chain", root);
    check("the chain state can be removed too", system(cmd) == 0);
    check("the case opens again", hb_evidence_case_begin_unverified("CASE-9001", "test case", "the suite re-opens to force a chain re-read") == HB_OK);
    char why3[160] = "";
    const hb_result_t v3 = hb_evidence_verify(why3, sizeof why3);
    printf("  verify after the chain state was deleted: %d (%s)\n", (int)v3, why3);
    check("a case rolled back to nothing is a rollback, not an ok chain",
          v3 == HB_ERR_CHAIN_ROLLBACK);

    check("a case that never held a record begins",
          hb_evidence_case_begin("CASE-9002", "empty") == HB_OK);
    char why4[160] = "";
    const hb_result_t v4 = hb_evidence_verify(why4, sizeof why4);
    printf("  verify on a case with nothing recorded: %d (%s)\n", (int)v4, why4);
    check("nothing recorded is not chain ok", v4 == HB_ERR_NO_RECORDS);

    /* Q209 closed: a card written before the chain state moved out of the case directory keeps a copy
     * inside it, and the fallback prefers that copy exactly when the new file is missing - which
     * is the file a rollback deletes. Two checks: a legacy-only card is migrated on first load
     * rather than left with two copies of the truth, and the rolled-back case that restores the
     * old copy is still caught by the count outside the card. */
    check("a third case begins", hb_evidence_case_begin("CASE-9003", "migration") == HB_OK);
    check("two records for it",
          hb_evidence_write("m1.txt", "migration one\n", 14, "test", NULL, 0) == HB_OK &&
          hb_evidence_write("m2.txt", "migration two\n", 14, "test", NULL, 0) == HB_OK);
    snprintf(cmd, sizeof cmd,
             "mv %s/chain/CASE-9003.json %s/cases/CASE-9003/chain.json && rmdir %s/chain", root, root, root);
    check("the card can be put back in the old layout", system(cmd) == 0);
    check("the case opens again", hb_evidence_case_begin_unverified("CASE-9003", "migration", "the suite re-opens to force a chain re-read") == HB_OK);
    char why5[160] = "";
    const hb_result_t v5 = hb_evidence_verify(why5, sizeof why5);
    printf("  verify on a card in the old layout: %d (%s)\n", (int)v5, why5);
    check("a migrated card verifies as a clean unsigned chain", v5 == HB_ERR_CHAIN_UNSIGNED);
    snprintf(cmd, sizeof cmd, "%s/cases/CASE-9003/chain.json", root);
    check("the old copy inside the case directory is gone", !exists(cmd));
    snprintf(cmd, sizeof cmd, "%s/chain/CASE-9003.json", root);
    check("the state lives outside the case directory now", exists(cmd));

    /* Q225 closed: the state at the new path opened and did not parse. The code removed the legacy copy on
     * the strength of the open alone, so a card whose only good state was in the case directory lost
     * it and verify then said BROKEN. Both halves are asserted: the verdict is its own, and the good
     * copy is still on the card afterwards. */
    check("a fifth case begins", hb_evidence_case_begin("CASE-9005", "unreadable") == HB_OK);
    check("one record for it",
          hb_evidence_write("u1.txt", "unreadable one\n", 15, "test", NULL, 0) == HB_OK);
    snprintf(cmd, sizeof cmd, "cp %s/chain/CASE-9005.json %s/cases/CASE-9005/chain.json", root, root);
    check("a good copy is put in the case directory", system(cmd) == 0);
    snprintf(cmd, sizeof cmd, "printf 'not a chain' > %s/chain/CASE-9005.json", root);
    check("the new state is replaced with something that does not parse", system(cmd) == 0);
    check("the case opens again", hb_evidence_case_begin_unverified("CASE-9005", "unreadable", "the suite re-opens to force a chain re-read") == HB_OK);
    char whyu[200] = "";
    const hb_result_t vu = hb_evidence_verify(whyu, sizeof whyu);
    printf("  verify with an unreadable new state and a good old copy: %d (%s)\n", (int)vu, whyu);
    check("it is not reported as a broken chain", vu != HB_ERR_CHAIN_BROKEN);
    check("it has its own verdict", vu == HB_ERR_CHAIN_UNREADABLE);
    snprintf(cmd, sizeof cmd, "%s/cases/CASE-9005/chain.json", root);
    check("the good copy in the case directory was not deleted", exists(cmd));

    /* Q214 closed: a checkpoint this device cannot check is not a broken chain. The middle branch needs no
     * writer: the blob is written onto the card directly, which is what a station's checkpoint
     * would be. On the pre-Q214 closed tree this returns CHAIN_BROKEN, so the check is discriminating. */
    {
        char sig[512];
        snprintf(sig, sizeof sig, "%s/cases/CASE-9003/chain.sig", root);
        FILE *sf = fopen(sig, "wb");
        if (sf) {
            const unsigned char key_id[4] = { 0x44, 0x33, 0x22, 0x11 };
            unsigned char body[64] = { 0 };
            fwrite(key_id, 1, 4, sf);
            fwrite(body, 1, sizeof body, sf);
            fclose(sf);
        }
        check("a checkpoint can be placed on the card", exists(sig));
        check("the case opens again", hb_evidence_case_begin_unverified("CASE-9003", "migration", "the suite re-opens to force a chain re-read") == HB_OK);
        char why9[200] = "";
        const hb_result_t v9 = hb_evidence_verify(why9, sizeof why9);
        printf("  verify with a checkpoint and no key: %d (%s)\n", (int)v9, why9);
        check("a checkpoint this device cannot check is UNCHECKED, not BROKEN",
              v9 == HB_ERR_CHAIN_UNCHECKED);
        check("and it is not reported as a broken chain", v9 != HB_ERR_CHAIN_BROKEN);
        remove(sig);
    }

    /* The attack the auditor ran: keep a two-record state, write two more, then put the old state
     * back in the old location and shorten the index to match it. */
    check("a fourth case begins", hb_evidence_case_begin("CASE-9004", "rollback") == HB_OK);
    check("two records", hb_evidence_write("r1.txt", "rollback one\n", 13, "test", NULL, 0) == HB_OK &&
                         hb_evidence_write("r2.txt", "rollback two\n", 13, "test", NULL, 0) == HB_OK);
    snprintf(cmd, sizeof cmd, "cp %s/chain/CASE-9004.json /tmp/hb-two-records.json", root);
    check("the two-record state is saved", system(cmd) == 0);
    check("two more records", hb_evidence_write("r3.txt", "rollback three\n", 15, "test", NULL, 0) == HB_OK &&
                               hb_evidence_write("r4.txt", "rollback four\n", 14, "test", NULL, 0) == HB_OK);
    snprintf(cmd, sizeof cmd,
             "cp /tmp/hb-two-records.json %s/cases/CASE-9004/chain.json && rm -rf %s/chain && "
             "head -2 %s/cases/CASE-9004/index.jsonl > /tmp/hb-idx && "
             "mv /tmp/hb-idx %s/cases/CASE-9004/index.jsonl",
             root, root, root, root);
    check("the card can be rolled back to the two-record state", system(cmd) == 0);
    check("the case opens again", hb_evidence_case_begin_unverified("CASE-9004", "rollback", "the suite re-opens to force a chain re-read") == HB_OK);
    char why6[160] = "";
    const hb_result_t v6 = hb_evidence_verify(why6, sizeof why6);
    printf("  verify after a rollback through the old chain file: %d (%s)\n", (int)v6, why6);
    check("a rollback through the old chain file is not a clean chain",
          v6 != HB_ERR_CHAIN_UNSIGNED);
    check("it is caught by the count outside the card", v6 == HB_ERR_CHAIN_ROLLBACK);

    /* Q210 closed: a count of 0 with records on the card means the detector cannot run - NVS erased, or a
     * card written before the count was raised at write time. Its own verdict, not a skipped
     * comparison and not a rollback refusal; the count is raised so the next verify can detect one. */
    {
        extern void stub_config_erase(void);
        check("a fifth case begins", hb_evidence_case_begin_unverified("CASE-9005", "no count", "the suite re-opens to force a chain re-read") == HB_OK);
        check("one record", hb_evidence_write("n1.txt", "no count here\n", 15, "test", NULL, 0) == HB_OK);
        stub_config_erase();
        check("the case opens again", hb_evidence_case_begin_unverified("CASE-9005", "no count", "the suite re-opens to force a chain re-read") == HB_OK);
        char why7[160] = "";
        const hb_result_t v7 = hb_evidence_verify(why7, sizeof why7);
        printf("  verify with no count outside the card: %d (%s)\n", (int)v7, why7);
        check("no count outside the card is its own verdict", v7 == HB_ERR_CHAIN_NOCOUNT);
        char why8[160] = "";
        const hb_result_t v8 = hb_evidence_verify(why8, sizeof why8);
        printf("  verify again, after the count was raised: %d (%s)\n", (int)v8, why8);
        check("and the next verify can run the comparison again", v8 == HB_ERR_CHAIN_UNSIGNED);
    }


    /* Q369 closed: the state was loaded in the middle of the write, after the artifact and its metadata were on the
     * card. chain_load() left the chain at count 0 with a zero head, the append succeeded over it, and
     * chain_save() replaced the unreadable file - so the write returned HB_OK and the case's whole chain was
     * gone. The state is loaded before anything is created now, and an unreadable state refuses the record. */
    {
        check("a sixth case begins", hb_evidence_case_begin("CASE-9006", "unreadable, write path") == HB_OK);
        check("one record for it",
              hb_evidence_write("w1.txt", "the first record\n", 17, "test", NULL, 0) == HB_OK);
        snprintf(cmd, sizeof cmd, "printf 'not a chain' > %s/chain/CASE-9006.json", root);
        check("the state is replaced with something that does not parse", system(cmd) == 0);
        snprintf(cmd, sizeof cmd, "cp %s/chain/CASE-9006.json /tmp/hb-q369-before.json", root);
        check("a copy of the unreadable state is kept", system(cmd) == 0);
        check("the case opens again",
              hb_evidence_case_begin_unverified("CASE-9006", "unreadable, write path", "the suite re-opens to force a chain re-read") == HB_OK);
        const hb_result_t w6 = hb_evidence_write("w2.txt", "the second record\n", 18, "test", NULL, 0);
        printf("  write with an unreadable state: %d (%s)\n", (int)w6, hb_result_name(w6));
        check("the write is refused, with its own code", w6 == HB_ERR_CHAIN_UNREADABLE);
        snprintf(cmd, sizeof cmd, "cmp -s /tmp/hb-q369-before.json %s/chain/CASE-9006.json", root);
        check("the unreadable state is byte-identical afterwards", system(cmd) == 0);
        snprintf(cmd, sizeof cmd, "test $(ls %s/cases/CASE-9006/captures | wc -l) -eq 1", root);
        check("no artifact was created for the refused record", system(cmd) == 0);
        /* The count reads 0 because the state that carries it is the unreadable one: that is the whole reason
         * the record is refused, and the assertion says so rather than pretending the count is intact. */
        check("the count is the unreadable state's, and the refusal is what stops it being written as 1",
              hb_evidence_count() == 0);
    }


    /* Q390 closed: the same defect one path over. chain_load() sets s_chain_unreadable only in the branch for the state at
     * the new path; a legacy state (inside the case directory) that opens and does not parse leaves the flag clear,
     * so the writer appends over an empty chain, saves a fresh state, and deletes the legacy copy - HB_OK over a
     * lost chain, on the path an older card takes. Same three assertions as CASE-9006. */
    {
        check("a seventh case begins", hb_evidence_case_begin("CASE-9007", "unreadable, legacy path") == HB_OK);
        check("one record for it",
              hb_evidence_write("l1.txt", "the first record\n", 17, "test", NULL, 0) == HB_OK);
        snprintf(cmd, sizeof cmd, "mkdir -p %s/cases/CASE-9007 && printf 'not a chain' > %s/cases/CASE-9007/chain.json",
                 root, root);
        check("a legacy state is placed that does not parse", system(cmd) == 0);
        snprintf(cmd, sizeof cmd, "rm -f %s/chain/CASE-9007.json", root);
        check("the new-path state is absent, so the legacy one is what loads", system(cmd) == 0);
        snprintf(cmd, sizeof cmd, "cp %s/cases/CASE-9007/chain.json /tmp/hb-q390-before.json", root);
        check("a copy of the legacy state is kept", system(cmd) == 0);
        check("the case opens again",
              hb_evidence_case_begin_unverified("CASE-9007", "unreadable, legacy path", "the suite re-opens to force a chain re-read") == HB_OK);
        const hb_result_t w7 = hb_evidence_write("l2.txt", "the second record\n", 18, "test", NULL, 0);
        printf("  write with an unreadable legacy state: %d (%s)\n", (int)w7, hb_result_name(w7));
        check("the write is refused, with its own code", w7 == HB_ERR_CHAIN_UNREADABLE);
        snprintf(cmd, sizeof cmd, "cmp -s /tmp/hb-q390-before.json %s/cases/CASE-9007/chain.json", root);
        check("the legacy state is byte-identical afterwards", system(cmd) == 0);
        snprintf(cmd, sizeof cmd, "%s/chain/CASE-9007.json", root);
        check("no state was written at the new path over it", !exists(cmd));
        snprintf(cmd, sizeof cmd, "test $(ls %s/cases/CASE-9007/captures | wc -l) -eq 1", root);
        check("no artifact was created for the refused record", system(cmd) == 0);
    }


    /* Q375 closed: hb_evidence_case_begin() discarded both config writes and the case.json write, so a device whose NVS
     * write failed said the new case had begun while the store still named the previous one - and init reloads the
     * case from that store at every boot, so the next boot filed records under the case the screen had left. */
    {
        check("an eighth case begins", hb_evidence_case_begin("CASE-9008", "first") == HB_OK);
        check("and it is the active one", strcmp(hb_evidence_case(), "CASE-9008") == 0);
        extern int stub_config_fail_set_str_at;
        stub_config_fail_set_str_at = 1;
        const hb_result_t b = hb_evidence_case_begin("CASE-9009", "second");
        stub_config_fail_set_str_at = 0;
        printf("  case_begin with the store refusing the write: %d (%s)\n", (int)b, hb_result_name(b));
        check("a case that could not be recorded is not reported as begun", b != HB_OK);
        check("the active case is still the one the store names", strcmp(hb_evidence_case(), "CASE-9008") == 0);
        snprintf(cmd, sizeof cmd, "%s/cases/CASE-9009/case.json", root);
        check("no package file is left behind for the case that did not begin", !exists(cmd));
    }

    /* Q375 closed, the second site: case_seq_next() dropped the store's answer and hb_evidence_case_new() created the case
     * directory anyway, so a device whose counter write failed handed the next case the number this one used. */
    {
        extern int stub_config_fail_set_str_at;
        char prev[32];
        snprintf(prev, sizeof prev, "%s", hb_evidence_case());
        char cmd2[256];
        snprintf(cmd2, sizeof cmd2, "ls %s/cases | wc -l", root);
        int dirs_before = -1;
        FILE *pp = popen(cmd2, "r");
        if (pp) { if (fscanf(pp, "%d", &dirs_before) != 1) dirs_before = -1; pclose(pp); }
        check("the case count is readable", dirs_before > 0);
        extern void stub_config_fail_set_str_next(void);
        stub_config_fail_set_str_next();
        const hb_result_t nw = hb_evidence_case_new("counter refused");
        stub_config_fail_set_str_at = 0;
        printf("  case_new with the store refusing the counter: %d (%s)\n", (int)nw, hb_result_name(nw));
        check("a case whose counter could not be raised is not reported as begun", nw != HB_OK);
        check("the active case is still the one before it", strcmp(hb_evidence_case(), prev) == 0);
        int dirs_after = -2;
        pp = popen(cmd2, "r");
        if (pp) { if (fscanf(pp, "%d", &dirs_after) != 1) dirs_after = -2; pclose(pp); }
        check("and no case directory was created for it", dirs_after == dirs_before);
    }

    /* A name that is not ASCII is a name the cut can break. The artifact filename is written to the card, so a
     * fragment here is a file no other tool can read: the stem was cut at 16 bytes and the cut could land inside
     * a character. It runs last and in its own case, so the chain counts the records the cases above made and
     * not this one. */
    {
        check("a case for the arabic name begins", hb_evidence_case_begin("CASE-ARABIC", "utf8") == HB_OK);
        const char *arabic = "\xd8\xaa\xd9\x82\xd8\xb1\xd9\x8a\xd8\xb1-\xd8\xa7\xd9\x84\xd8\xaa\xd9\x82\xd9\x8a\xd9\x8a\xd9\x85.txt";
        char asha[65] = "";
        check("a name the cut can break is accepted",
              hb_evidence_write(arabic, "arabic\n", 7, "test", asha, sizeof asha) == HB_OK);
        char dir[512];
        snprintf(dir, sizeof dir, "%s/cases/CASE-ARABIC/captures", root);
        DIR *d = opendir(dir);
        int names = 0, broken = 0, found = 0;
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (e->d_name[0] == '.') continue;
                names++;
                size_t i = 0;
                int ok = 1;
                while (e->d_name[i]) {
                    const unsigned char c = (unsigned char)e->d_name[i];
                    size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
                    if (!len) { ok = 0; break; }
                    for (size_t k = 1; k < len; k++)
                        if (((unsigned char)e->d_name[i + k] & 0xC0u) != 0x80u) { ok = 0; break; }
                    if (!ok) break;
                    i += len;
                }
                if (!ok) { broken++; printf("  broken name: %s\n", e->d_name); }
                if (strstr(e->d_name, "\xd8\xaa\xd9\x82\xd8\xb1")) found++;
            }
            closedir(d);
        }
        check("the captures directory was read", names > 0);
        check("no artifact name is a fragment", broken == 0);
        check("the arabic record is there under a readable name", found > 0);
    }

    /* Q379 closed: the artifact count was a RAM counter zeroed at boot, so a restarted device showed 0 artifacts for a case
     * whose chain says N - the screen contradicting the card. init() is the boot path. */
    {
        check("a case for the count begins", hb_evidence_case_begin("CASE-9015", "counted") == HB_OK);
        char csha[65] = "";
        check("one record lands", hb_evidence_write("c1.txt", "one\n", 4, "test", csha, sizeof csha) == HB_OK);
        check("a second record lands", hb_evidence_write("c2.txt", "two\n", 4, "test", NULL, 0) == HB_OK);
        check("the count is two before the restart", hb_evidence_count() == 2);
        check("the device restarts", hb_evidence_init() == HB_OK);
        printf("  count after restart: %u (case %s)\n", (unsigned)hb_evidence_count(), hb_evidence_case());
        check("and the count is still two, from the chain on the card", hb_evidence_count() == 2);
        check("the case is the same one", strcmp(hb_evidence_case(), "CASE-9015") == 0);
    }

    /* Q378 closed: the inbox upload records a card write with the digest of the file it stored, or it does not store the
     * file. That digest is one function over the file, so there is no branch in which a record is made with an empty
     * digest - and a path that opens and cannot be read is a read failure, not a digest of the bytes that arrived. */
    {
        const char *fp = "/tmp/hb-file-digest.txt";
        FILE *f = fopen(fp, "wb");
        if (f) { fputs("digest me\n", f); fclose(f); }
        char hex[65] = "";
        check("a file's digest is taken", hb_crypto_file_sha256(fp, hex) == HB_OK);
        uint8_t want[32];
        char wanthex[65] = "";
        if (hb_sha256("digest me\n", 10, want) == HB_OK)
            for (int i = 0; i < 32; i++) snprintf(wanthex + i * 2, 3, "%02x", want[i]);
        check("and it is the digest of those bytes", hex[0] && strcmp(hex, wanthex) == 0);
        check("a directory opens and cannot be read, and that is a read failure",
              hb_crypto_file_sha256(root, hex) == HB_ERR_CARD_READ);
        check("and no digest is left behind", hex[0] == 0);
        check("a path that is not there is a missing file",
              hb_crypto_file_sha256("/tmp/hb-no-such-file-q378", hex) == HB_ERR_NO_HW);
    }

    /* The append-only property, measured rather than asserted (order of 2026-12-10): after a case holds records, a
     * later write must leave every earlier record's bytes untouched, and the same bytes must not become a second
     * record. Files are discovered by listing the case's directory before and after a write, because a test that
     * builds the name itself would pass on a name the writer does not use. */
    {
        /* The labelled override, not a hole: the card already holds records from the sections above and no signed
         * head, so a plain begin is refused (and that refusal is itself the behaviour the store wants). The
         * override writes the reason into the case record, which is what it is for. */
        const hb_result_t cb = hb_evidence_case_begin_unverified("CASE-9015", "append only",
                                                                 "the append-only measurement writes its own records");
        if (cb != HB_OK) printf("  append-only: case_begin refused: %d (%s) - %s\n", (int)cb,
                                hb_result_name(cb), hb_evidence_case_refusal());
        check("a case for the append-only measurement begins", cb == HB_OK);
        char l0[2048], l1[2048], l2[2048], l3[2048];
        const int n0 = listdir("CASE-9015", "captures", l0, sizeof l0);
        check("the case's captures directory lists", n0 >= 0);
        const char *b1 = "first row of the store\n";
        const char *b2 = "second row of the store\n";
        char sha1[65] = "", sha2[65] = "";
        check("row one lands",
              hb_evidence_write("row.txt", b1, strlen(b1), "test", sha1, sizeof sha1) == HB_OK);
        const int n1 = listdir("CASE-9015", "captures", l1, sizeof l1);
        check("row one added exactly one file", n1 == n0 + 1);
        char a1[128] = "";
        check("and its name can be found", added(l0, l1, a1, sizeof a1) && a1[0]);
        check("row two lands",
              hb_evidence_write("row.txt", b2, strlen(b2), "test", sha2, sizeof sha2) == HB_OK);
        const int n2 = listdir("CASE-9015", "captures", l2, sizeof l2);
        check("a second payload adds a second file rather than reusing the first", n2 == n0 + 2);
        char a2[128] = "";
        check("and the second file is a different one", added(l1, l2, a2, sizeof a2) && strcmp(a1, a2) != 0);
        check("the two payloads are two digests", sha1[0] && sha2[0] && strcmp(sha1, sha2) != 0);
        char art[512], meta[512];
        snprintf(art, sizeof art, "%s/cases/CASE-9015/captures/%s", root, a1);
        snprintf(meta, sizeof meta, "%s/cases/CASE-9015/metadata/%s.json", root, a1);
        static char abefore[8192], aafter[8192], mbefore[8192], mafter[8192];
        const int an = slurp(art, abefore, sizeof abefore);
        const int mn = slurp(meta, mbefore, sizeof mbefore);
        check("the first record's artifact can be read back", an > 0);
        check("the first record's metadata can be read back", mn > 0);
        char sha3[65] = "";
        check("row three lands",
              hb_evidence_write("row.txt", "third row of the store\n", 22, "test", sha3, sizeof sha3) == HB_OK);
        check("and the first record's artifact is byte-identical after it",
              slurp(art, aafter, sizeof aafter) == an && memcmp(abefore, aafter, (size_t)an) == 0);
        check("and the first record's metadata is byte-identical after it",
              slurp(meta, mafter, sizeof mafter) == mn && memcmp(mbefore, mafter, (size_t)mn) == 0);
        char sha1b[65] = "";
        const hb_result_t again = hb_evidence_write("row.txt", b1, strlen(b1), "test", sha1b, sizeof sha1b);
        check("the same bytes are the record that exists, not a second one", again == HB_ERR_ALREADY_RECORDED);
        check("and that record is still byte-identical",
              slurp(art, aafter, sizeof aafter) == an && memcmp(abefore, aafter, (size_t)an) == 0);
        const int n3 = listdir("CASE-9015", "captures", l3, sizeof l3);
        check("the repeat added no file at all", n3 == n0 + 3);
        printf("  append-only: %d file(s) before the writes, %d after one, %d after two, %d after a third and a\n"
               "  repeat of the first; the first file is %s and its bytes did not change\n", n0, n1, n2, n3, art);
    }

    /* Q376 closed: a card read error became a digest of the bytes that arrived, and the verifier answered with a tamper
     * claim - "does not hash to its record" - when the truth was that the reader failed. A directory at the
     * artifact's path is the reachable form of that on this host: fopen succeeds and the read fails, which is the
     * state a failing card leaves the reader in. */
    {
        check("a case for the read failure begins", hb_evidence_case_begin("CASE-9011", "read failure") == HB_OK);
        char srr[65] = "";
        const char *body = "one record, then the card stops answering\n";
        check("a record lands first",
              hb_evidence_write("read.txt", body, strlen(body), "test", srr, sizeof srr) == HB_OK);
        char artp[512];
        snprintf(artp, sizeof artp, "%s/cases/CASE-9011/captures/read-%.16s.json", root, srr);
        check("the artifact is there", exists(artp));
        char rm[600];
        snprintf(rm, sizeof rm, "rm -f %s && mkdir %s", artp, artp);
        check("the artifact is replaced by something that opens and cannot be read", system(rm) == 0);
        char whyr[256] = "";
        const hb_result_t vr = hb_evidence_verify(whyr, sizeof whyr);
        printf("  verify with the card failing to read: %d (%s) - %s\n", (int)vr, hb_result_name(vr), whyr);
        check("the verifier says the card could not be read", vr == HB_ERR_CARD_READ);
        check("it does not accuse the record of not hashing", vr != HB_ERR_IMAGE_HASH);
        check("and the sentence names a read failure, not a mismatch",
              strstr(whyr, "could not be read") != NULL && strstr(whyr, "not a hash mismatch") != NULL);
    }

    /* The record's body names the artifact's digest and the index line names it too, and verify used to read only the
     * index: a record that named a different artifact verified clean. This forges that record through the record's own
     * sealing path - accept the real one, change one digit of its digest, seal it again - so the case is reachable from
     * the public API and needs no hook in the firmware. Without the compare the verdict here is the clean chain; with
     * it, the record that does not describe its own file. */
    {
        /* Assert the reason, not the refusal. Without the digest compare this record is refused anyway - by the
         * chain step, with HB_ERR_CHAIN_BROKEN and "the chain does not recompute" - so a case that only asked
         * whether the verifier refuses it was green on the broken file and green on the fixed one, and the defect
         * hid behind the right outcome. The two checks below name the verdict and the sentence, and they are what
         * went red on 40e92e24's hb_evidence.c: 141 passed, 2 failed there, 143 and 0 here. */
        check("a case for a forged record begins", hb_evidence_case_begin("CASE-9012", "forged digest") == HB_OK);
        char sfr[65] = "";
        const char *fbody = "a record whose own digest will disagree with the artifact\n";
        check("the record lands",
              hb_evidence_write("forged.txt", fbody, strlen(fbody), "test", sfr, sizeof sfr) == HB_OK);
        char mnames[512];
        check("one metadata file", listdir("CASE-9012", "metadata", mnames, sizeof mnames) == 1);
        char mp[600];
        snprintf(mp, sizeof mp, "%s/cases/CASE-9012/metadata/%.200s", root, mnames);
        check("its metadata is there", exists(mp));
        static uint8_t sealed[8192], plain[8192], resealed[8192];
        FILE *f = fopen(mp, "rb");
        const size_t slen = f ? fread(sealed, 1, sizeof sealed, f) : 0;
        if (f) fclose(f);
        size_t plen = 0;
        uint32_t kid = 0;
        const hb_record_result_t ar = hb_record_accept(sealed, slen, plain, sizeof plain - 1, &plen, &kid);
        check("the record opens through the record path", ar == HB_RECORD_OK && plen > 0);
        if (ar == HB_RECORD_OK) {
            plain[plen] = 0;
            char *d = strstr((char *)plain, "\"sha256\":\"");
            check("the record names a digest", d != NULL);
            if (d) {
                char *hex = d + 10;
                hex[0] = (hex[0] == '0') ? '1' : '0';
                const hb_record_result_t sr = hb_record_seal(kid, plain, plen, resealed, sizeof resealed);
                check("it seals again through the record path", sr == HB_RECORD_OK);
                if (sr == HB_RECORD_OK) {
                    FILE *w = fopen(mp, "wb");
                    const size_t wl = hb_record_size(plen);
                    if (w) { fwrite(resealed, 1, wl, w); fclose(w); }
                    char whyf[256] = "";
                    const hb_result_t vf = hb_evidence_verify(whyf, sizeof whyf);
                    printf("  verify with a record that names another digest: %d (%s) - %s\n",
                           (int)vf, hb_result_name(vf), whyf);
                    check("the verifier refuses it", vf == HB_ERR_IMAGE_HASH);
                    check("and says the record does not match its own digest",
                          strstr(whyf, "digest its own record names") != NULL);
                }
            }
        }
    }

    /* One open of index.jsonl, counted. The unlisted-artifact scan used to call a line scan of the index for every
     * entry in captures/, so with n records one verify opened index.jsonl n+1 times. The count is the proof; a
     * duration would read as one and not be one. */
    {
        check("a case for the index-open count begins",
              hb_evidence_case_begin("CASE-9016", "index opens") == HB_OK);
        for (int i = 0; i < 8; i++) {
            char body[64], s[65];
            snprintf(body, sizeof body, "record %d for the index-open count\n", i);
            if (hb_evidence_write("opens.txt", body, strlen(body), "test", s, sizeof s) != HB_OK)
                printf("  index opens: record %d did not land\n", i);
        }
        char l[2048];
        const int nrec = listdir("CASE-9016", "captures", l, sizeof l);
        char whyo[256] = "";
        hb_evidence_index_opens_test = 0;
        const hb_result_t vo = hb_evidence_verify(whyo, sizeof whyo);
        printf("  index opens: %d record(s) on the card, %u open(s) of index.jsonl for one verify: %d (%s) - %s\n",
               nrec, hb_evidence_index_opens_test, (int)vo, hb_result_name(vo), whyo);
        check("the eight records agree with each other", vo == HB_ERR_CHAIN_UNSIGNED);
        check("and one verify opened the index once, whatever the record count",
              hb_evidence_index_opens_test == 1);
    }

    snprintf(cmd, sizeof cmd, "rm -rf %s", root);
    if (system(cmd) != 0) printf("  (could not remove %s)\n", root);
    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
