/* The other end's parser, compiled from the firmware tree, run over what the station writes.
 *
 * The checkpoint format belongs to the firmware: hb_ckpt.h defines it and hb_ckpt_parse
 * reads it. A test that checks the station against the station proves only that the
 * station agrees with itself, which is what the review found. So this harness links the
 * firmware's own parser and does two things with it:
 *
 *   parse <file>                  read a blob with hb_ckpt_parse and print what it is
 *   write <out> <headhex> <keyid> lay a blob out to hb_ckpt.h with a zero signature, so the
 *                                 station can be asked to read a file this tree defined
 *
 * Build: cc -I<tree>/components/qareen/src/core tests/ckpt_xcheck.c \
 *          <tree>/components/qareen/src/core/hb_ckpt.c -o ckpt_xcheck
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hb_ckpt.h"

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "parse") == 0) {
        FILE *f = fopen(argv[2], "rb");
        if (!f) { perror(argv[2]); return 2; }
        uint8_t blob[4096];
        size_t n = fread(blob, 1, sizeof blob, f);
        fclose(f);
        hb_ckpt_t ck;
        char why[256];
        hb_ckpt_verdict_t v = hb_ckpt_parse(blob, n, &ck, why, sizeof why);
        printf("verdict=%s", hb_ckpt_verdict_name(v));
        if (v == HB_CKPT_OK) {
            printf(" key_id=%u alg=%u sig_len=%u head=", (unsigned)ck.key_id,
                   (unsigned)ck.algorithm, (unsigned)ck.sig_len);
            for (int i = 0; i < HB_CKPT_HEAD_LEN; i++) printf("%02x", ck.head[i]);
            printf(" total=%u", (unsigned)ck.total);
        }
        printf(" why=%s\n", why);
        return v == HB_CKPT_OK ? 0 : 1;
    }

    if (argc >= 5 && strcmp(argv[1], "write") == 0) {
        if (strlen(argv[3]) != HB_CKPT_HEAD_LEN * 2) {
            fprintf(stderr, "a head is %d hex characters\n", HB_CKPT_HEAD_LEN * 2);
            return 2;
        }
        uint8_t blob[HB_CKPT_ALG1_TOTAL];
        memset(blob, 0, sizeof blob);
        memcpy(blob + HB_CKPT_OFF_MAGIC, "QRCK", HB_CKPT_MAGIC_LEN);
        blob[HB_CKPT_OFF_VERSION] = HB_CKPT_VERSION;
        uint32_t key_id = (uint32_t)strtoul(argv[4], NULL, 10);
        blob[HB_CKPT_OFF_KEY_ID + 0] = (uint8_t)(key_id & 0xFF);
        blob[HB_CKPT_OFF_KEY_ID + 1] = (uint8_t)((key_id >> 8) & 0xFF);
        blob[HB_CKPT_OFF_KEY_ID + 2] = (uint8_t)((key_id >> 16) & 0xFF);
        blob[HB_CKPT_OFF_KEY_ID + 3] = (uint8_t)((key_id >> 24) & 0xFF);
        blob[HB_CKPT_OFF_ALG] = HB_CKPT_ALG_RSA3072_SHA256;
        blob[HB_CKPT_OFF_SIGLEN + 0] = (uint8_t)(HB_CKPT_ALG1_SIG_LEN & 0xFF);
        blob[HB_CKPT_OFF_SIGLEN + 1] = (uint8_t)((HB_CKPT_ALG1_SIG_LEN >> 8) & 0xFF);
        for (int i = 0; i < HB_CKPT_HEAD_LEN; i++) {
            int hi = hexval(argv[3][2 * i]), lo = hexval(argv[3][2 * i + 1]);
            if (hi < 0 || lo < 0) { fprintf(stderr, "not hex: %s\n", argv[3]); return 2; }
            blob[HB_CKPT_OFF_HEAD + i] = (uint8_t)((hi << 4) | lo);
        }
        FILE *f = fopen(argv[2], "wb");
        if (!f) { perror(argv[2]); return 2; }
        fwrite(blob, 1, sizeof blob, f);
        fclose(f);
        printf("wrote %s to the hb_ckpt.h layout, %d bytes, signature left zero\n",
               argv[2], (int)sizeof blob);
        return 0;
    }

    fprintf(stderr, "usage: %s parse <file> | write <out> <headhex> <keyid>\n", argv[0]);
    return 2;
}
