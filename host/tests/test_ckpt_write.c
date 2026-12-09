// deps: ../../components/qareen/src/core/hb_evidence.c ../../components/qareen/src/core/hb_ckpt.c ../tests/stub_sys_date.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c ../tests/stub_sys_delay.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
// The checkpoint writer: what it writes, what it refuses, and that a refusal leaves the card as it found it.
//
// The device does not sign its own head, so the blob is an input here, exactly as a station would hand it over. What
// this suite can prove is the writer's own behaviour: a blob this build cannot read is not written, no case means no
// checkpoint, the bytes on the card are the bytes handed over, and a refusal does not damage the checkpoint that was
// already there. What it cannot prove is a real signature verifying - see test_ckpt_format's header.
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include "hb_evidence.h"
#include "hb_ckpt.h"
#include "hb_chain.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

static const char *s_root = "/tmp/hb-ckptwrite";

static void build(uint8_t *b, uint8_t version)
{
    memcpy(b + HB_CKPT_OFF_MAGIC, "QRCK", HB_CKPT_MAGIC_LEN);
    b[HB_CKPT_OFF_VERSION] = version;
    b[HB_CKPT_OFF_KEY_ID + 0] = 7;
    b[HB_CKPT_OFF_KEY_ID + 1] = 0;
    b[HB_CKPT_OFF_KEY_ID + 2] = 0;
    b[HB_CKPT_OFF_KEY_ID + 3] = 0;
    b[HB_CKPT_OFF_ALG] = HB_CKPT_ALG_RSA3072_SHA256;
    b[HB_CKPT_OFF_SIGLEN + 0] = (uint8_t)(HB_CKPT_ALG1_SIG_LEN & 0xff);
    b[HB_CKPT_OFF_SIGLEN + 1] = (uint8_t)(HB_CKPT_ALG1_SIG_LEN >> 8);
    memset(b + HB_CKPT_OFF_HEAD, 0x5A, HB_CKPT_HEAD_LEN);
    memset(b + HB_CKPT_OFF_SIG, 0xC3, HB_CKPT_ALG1_SIG_LEN);
}

/* The blob's head field set to the head this device holds for the open case: what a station signs. */
static void head_of_chain(uint8_t *b)
{
    uint8_t head[HB_CHAIN_HASH_LEN];
    uint32_t cnt = 0;
    hb_evidence_chain_head(head, &cnt);
    memcpy(b + HB_CKPT_OFF_HEAD, head, HB_CHAIN_HASH_LEN);
}

/* The bytes on the card, or -1 when there are none. */
static long read_back(uint8_t *out, size_t cap)
{
    char p[256];
    snprintf(p, sizeof p, "%s/cases/%s/chain.sig", s_root, hb_evidence_case());
    FILE *f = fopen(p, "rb");
    if (!f) return -1;
    const size_t got = fread(out, 1, cap, f);
    fclose(f);
    return (long)got;
}

static bool file_exists(const char *suffix)
{
    char p[256];
    snprintf(p, sizeof p, "%s/cases/%s/%s", s_root, hb_evidence_case(), suffix);
    FILE *f = fopen(p, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

int main(void)
{
    uint8_t good[HB_CKPT_ALG1_TOTAL];
    uint8_t bad[HB_CKPT_ALG1_TOTAL];
    char why[256];

    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/cases %s/chain", s_root, s_root, s_root);
    if (system(cmd) != 0) { printf("cannot prepare %s\n", s_root); return 1; }
    setenv("HB_CARD_ROOT", s_root, 1);

    check("init", hb_evidence_init() == HB_OK);
    build(good, HB_CKPT_VERSION);

    /* No case: there is no head to attest, so there is nothing to write, and the sentence says which. */
    why[0] = '\0';
    check("with no case open the writer refuses", hb_evidence_checkpoint_write(good, sizeof good, why, sizeof why)
          == HB_ERR_NOCASE);
    check("and says there is no case", strstr(why, "no case") != NULL);

    check("a case begins", hb_evidence_case_begin("00000000-0001", "write test") == HB_OK);

    /* Q523 closed: a blob over a head this device does not hold is not filed. The head in the blob is 0x5A throughout and
     * the case's head is not. Filing it would put a signature over some other chain in this case's chain.sig. */
    why[0] = '\0';
    check("a blob over a different head is refused",
          hb_evidence_checkpoint_write(good, sizeof good, why, sizeof why) == HB_ERR_UNRECORDED);
    check("and the sentence names the head", strstr(why, "head") != NULL);
    check("and nothing was created for it", !file_exists("chain.sig"));
    head_of_chain(good);

    /* A blob this build cannot read is a blob it does not write, and the sentence is the parser's. */
    build(bad, 2);
    why[0] = '\0';
    check("a version this build does not have is not written",
          hb_evidence_checkpoint_write(bad, sizeof bad, why, sizeof why) == HB_ERR_STATE);
    check("and the sentence names the version", strstr(why, "version 2") != NULL);
    check("and nothing was created", !file_exists("chain.sig"));

    /* The good blob lands, byte for byte, and the temporary name does not survive. */
    why[0] = '\0';
    check("a well formed checkpoint is written",
          hb_evidence_checkpoint_write(good, sizeof good, why, sizeof why) == HB_OK);
    {
        uint8_t back[HB_CKPT_ALG1_TOTAL + 8];
        const long n = read_back(back, sizeof back);
        check("the card carries the whole checkpoint", n == (long)sizeof good);
        check("and the bytes are the bytes handed over", n > 0 && memcmp(back, good, sizeof good) == 0);
    }
    check("and the temporary name is gone", !file_exists("chain.sig.tmp"));

    /* A refusal after a good write leaves the good checkpoint alone: the writer refuses before it opens anything. */
    why[0] = '\0';
    check("a second bad blob is refused",
          hb_evidence_checkpoint_write(bad, sizeof bad, why, sizeof why) == HB_ERR_STATE);
    {
        uint8_t back[HB_CKPT_ALG1_TOTAL + 8];
        const long n = read_back(back, sizeof back);
        check("and the checkpoint that was there is untouched", n == (long)sizeof good &&
              memcmp(back, good, sizeof good) == 0);
    }

    /* Nothing handed over is a refusal, not a zero-length checkpoint on the card. */
    why[0] = '\0';
    check("a NULL blob is refused", hb_evidence_checkpoint_write(NULL, 0, why, sizeof why) == HB_ERR_STATE);
    {
        uint8_t back[HB_CKPT_ALG1_TOTAL + 8];
        const long n = read_back(back, sizeof back);
        check("and it did not truncate the checkpoint that was there", n == (long)sizeof good);
    }

    /* The round trip: a record in the chain, a version 1 checkpoint over that head, then the verifier. This is the
     * assertion that proves the writer and the reader agree about where the signature starts - if they disagreed, the
     * verifier would call a checkpoint this writer produced either the older shape or a signature that does not
     * verify, and both are loud here. */
    check("a record is written", hb_evidence_write("probe.bin", "x", 1, NULL, NULL, 0) == HB_OK);
    why[0] = '\0';
    check("the old head no longer matches the chain", hb_evidence_checkpoint_write(good, sizeof good, why, sizeof why) == HB_ERR_UNRECORDED);
    head_of_chain(good);
    why[0] = '\0';
    check("a checkpoint over the new head is written",
          hb_evidence_checkpoint_write(good, sizeof good, why, sizeof why) == HB_OK);
    why[0] = '\0';
    {
        const hb_result_t vr = hb_evidence_verify(why, sizeof why);
        printf("  verify: %d %s\n", (int)vr, why);
        check("the verifier reads the version 1 checkpoint as one it cannot check",
              vr == HB_ERR_CHAIN_UNCHECKED);
        check("and the sentence names the key this device holds no copy of", strstr(why, "key 7") != NULL);
        check("and it does not call this checkpoint the older shape", strstr(why, "older shape") == NULL);
        check("and it does not call it a signature that failed", strstr(why, "does not verify") == NULL);
    }

    printf("test_ckpt_write: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail == 0 ? 0 : 1;
}
