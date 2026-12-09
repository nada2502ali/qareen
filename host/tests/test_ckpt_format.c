// deps: ../../components/qareen/src/core/hb_ckpt.c
// The checkpoint format's parser, driven through every branch it has.
//
// Which half is green, stated here so the next reader knows: this suite proves the FORMAT AND FRAMING - where each
// field sits, what the signature covers, and that every malformed shape is refused by a sentence that says what was
// read. It does not prove that a real signature verifies: there is no esp_ds call in this tree and the DS key is
// behind the fuse decision, so the verifier's answer is an input wherever a verdict depends on it. A green line here
// is not a claim that RSA-3072 was exercised.
//
// The truncation sweep is the test that matters most. A signature over the wrong range still verifies, and a reader
// that reads past a short file still returns something; both failures are silent, and the sweep is what turns them
// into a failing assertion instead.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include "hb_ckpt.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* A version 1 checkpoint built field by field, the way a station would write it. */
static void build(uint8_t *b, uint8_t version, uint8_t alg, uint16_t sig_len, uint32_t key_id, uint8_t head_fill,
                  uint8_t sig_fill)
{
    memcpy(b + HB_CKPT_OFF_MAGIC, "QRCK", HB_CKPT_MAGIC_LEN);
    b[HB_CKPT_OFF_VERSION] = version;
    b[HB_CKPT_OFF_KEY_ID + 0] = (uint8_t)(key_id & 0xff);
    b[HB_CKPT_OFF_KEY_ID + 1] = (uint8_t)((key_id >> 8) & 0xff);
    b[HB_CKPT_OFF_KEY_ID + 2] = (uint8_t)((key_id >> 16) & 0xff);
    b[HB_CKPT_OFF_KEY_ID + 3] = (uint8_t)((key_id >> 24) & 0xff);
    b[HB_CKPT_OFF_ALG] = alg;
    b[HB_CKPT_OFF_SIGLEN + 0] = (uint8_t)(sig_len & 0xff);
    b[HB_CKPT_OFF_SIGLEN + 1] = (uint8_t)((sig_len >> 8) & 0xff);
    memset(b + HB_CKPT_OFF_HEAD, head_fill, HB_CKPT_HEAD_LEN);
    memset(b + HB_CKPT_OFF_SIG, sig_fill, sig_len);
}

int main(void)
{
    static uint8_t blob[HB_CKPT_ALG1_TOTAL + 8];
    char why[256];
    hb_ckpt_t ck;

    /* The layout itself: the offsets are derived from the widths, so a change to one that does not move the other
     * is caught here rather than in a station's reader. */
    check("the signed region is the header and the head, 44 bytes", HB_CKPT_SIGNED_LEN == 44);
    check("the head starts where the signature length ends", HB_CKPT_OFF_HEAD == 12);
    check("the signature starts after the head", HB_CKPT_OFF_SIG == 44);
    check("algorithm 1's total is 428 bytes", HB_CKPT_ALG1_TOTAL == 428);

    build(blob, HB_CKPT_VERSION, HB_CKPT_ALG_RSA3072_SHA256, HB_CKPT_ALG1_SIG_LEN, 7, 0xAA, 0xBB);
    memset(&ck, 0, sizeof ck);
    check("a well formed version 1 checkpoint parses",
          hb_ckpt_parse(blob, HB_CKPT_ALG1_TOTAL, &ck, why, sizeof why) == HB_CKPT_OK);
    check("and its key id is the one written", ck.key_id == 7);
    check("and its algorithm is the one written", ck.algorithm == HB_CKPT_ALG_RSA3072_SHA256);
    check("and its signature length is the one written", ck.sig_len == HB_CKPT_ALG1_SIG_LEN);
    check("and its head points into the blob at offset 12", ck.head == blob + HB_CKPT_OFF_HEAD);
    check("and its head carries what was written", ck.head[0] == 0xAA && ck.head[31] == 0xAA);
    check("and its signature points into the blob at offset 44", ck.sig == blob + HB_CKPT_OFF_SIG);
    check("and its signature carries what was written", ck.sig[0] == 0xBB && ck.sig[383] == 0xBB);
    check("and the sentence says what it read", strstr(why, "version 1") != NULL && strstr(why, "key 7") != NULL);

    /* The sweep: every prefix of a valid checkpoint is refused with a sentence, and none of them is accepted. The
     * buffer is allocated at exactly the prefix length, so a read past the end is the allocator's problem too. */
    {
        int accepted = 0, silent = 0;
        for (size_t n = 0; n < HB_CKPT_ALG1_TOTAL; n++) {
            uint8_t *p = (uint8_t *)malloc(n ? n : 1);
            if (!p) { check("the sweep could allocate", false); break; }
            memcpy(p, blob, n);
            why[0] = '\0';
            hb_ckpt_t tmp;
            const hb_ckpt_verdict_t v = hb_ckpt_parse(p, n, &tmp, why, sizeof why);
            if (v == HB_CKPT_OK) accepted++;
            if (why[0] == '\0') silent++;
            free(p);
        }
        check("no truncated checkpoint is accepted", accepted == 0);
        check("and every one of them says what it read", silent == 0);
    }

    /* Each malformed field, and the sentence naming the value it read. */
    build(blob, 2, HB_CKPT_ALG_RSA3072_SHA256, HB_CKPT_ALG1_SIG_LEN, 7, 0xAA, 0xBB);
    check("a version this build does not have is refused",
          hb_ckpt_parse(blob, HB_CKPT_ALG1_TOTAL, NULL, why, sizeof why) == HB_CKPT_BAD_VERSION);
    check("and the sentence names the version it read", strstr(why, "version 2") != NULL);

    build(blob, HB_CKPT_VERSION, 2, HB_CKPT_ALG1_SIG_LEN, 7, 0xAA, 0xBB);
    check("an algorithm this build does not have is refused",
          hb_ckpt_parse(blob, HB_CKPT_ALG1_TOTAL, NULL, why, sizeof why) == HB_CKPT_BAD_ALGORITHM);
    check("and the sentence names the algorithm it read", strstr(why, "algorithm 2") != NULL);

    build(blob, HB_CKPT_VERSION, HB_CKPT_ALG_RSA3072_SHA256, 383, 7, 0xAA, 0xBB);
    check("a signature length the algorithm does not imply is refused",
          hb_ckpt_parse(blob, HB_CKPT_ALG1_TOTAL, NULL, why, sizeof why) == HB_CKPT_BAD_LENGTH);
    check("and the sentence names both lengths", strstr(why, "383") != NULL && strstr(why, "384") != NULL);

    build(blob, HB_CKPT_VERSION, HB_CKPT_ALG_RSA3072_SHA256, HB_CKPT_ALG1_SIG_LEN, 7, 0xAA, 0xBB);
    check("a checkpoint with bytes after the signature is refused",
          hb_ckpt_parse(blob, HB_CKPT_ALG1_TOTAL + 1, NULL, why, sizeof why) == HB_CKPT_TOO_LONG);
    check("and the sentence names both lengths", strstr(why, "428") != NULL && strstr(why, "429") != NULL);

    /* The old shape, which must be named rather than mistaken for a broken version 1. */
    {
        uint8_t old[HB_CKPT_KEY_ID_LEN + 64];
        memset(old, 0x11, sizeof old);
        check("the older shape is recognised and named",
              hb_ckpt_parse(old, sizeof old, NULL, why, sizeof why) == HB_CKPT_OLD_SHAPE);
        check("and the sentence says it is the older shape", strstr(why, "older shape") != NULL);
        check("a file too short to be either shape is truncated",
              hb_ckpt_parse(old, 3, NULL, why, sizeof why) == HB_CKPT_TRUNCATED);
    }

    /* Nothing at all, and nothing usable: two different sentences, because absence is proved by the caller. */
    check("a NULL blob is absent, not truncated",
          hb_ckpt_parse(NULL, 0, NULL, why, sizeof why) == HB_CKPT_ABSENT);
    check("a present empty file is truncated, not absent",
          hb_ckpt_parse(blob, 0, NULL, why, sizeof why) == HB_CKPT_TRUNCATED);

    /* A magic that is not QRCK is the old shape whatever else it holds: nothing here guesses. */
    {
        uint8_t other[HB_CKPT_ALG1_TOTAL];
        build(other, HB_CKPT_VERSION, HB_CKPT_ALG_RSA3072_SHA256, HB_CKPT_ALG1_SIG_LEN, 7, 0xAA, 0xBB);
        other[0] = 'X';
        check("a blob whose magic is not QRCK is read as the older shape",
              hb_ckpt_parse(other, sizeof other, NULL, why, sizeof why) == HB_CKPT_OLD_SHAPE);
    }

    /* The verdict names, so a record or a test can key on them. */
    {
        const hb_ckpt_verdict_t all[] = {
            HB_CKPT_OK, HB_CKPT_OLD_SHAPE, HB_CKPT_ABSENT, HB_CKPT_TRUNCATED,
            HB_CKPT_TOO_LONG, HB_CKPT_BAD_VERSION, HB_CKPT_BAD_ALGORITHM, HB_CKPT_BAD_LENGTH,
        };
        const unsigned n = (unsigned)(sizeof all / sizeof all[0]);
        for (unsigned a = 0; a < n; a++) {
            check("every verdict has a name", hb_ckpt_verdict_name(all[a])[0] != '\0');
            for (unsigned b = a + 1; b < n; b++) {
                check("and no two verdicts share one", strcmp(hb_ckpt_verdict_name(all[a]),
                                                             hb_ckpt_verdict_name(all[b])) != 0);
            }
        }
    }

    printf("test_ckpt_format: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail == 0 ? 0 : 1;
}
