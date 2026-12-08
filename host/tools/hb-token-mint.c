/* Mint a scope token, signed off the device with the repository's development key.
 *
 * This is the operator's tool, run on a workstation: it writes the file the device
 * verifies through hb_scope_install_token_file(). Nothing here runs on a device, and
 * the device never holds the private key - it holds only the public half, and only in
 * the host build today.
 *
 * Why it exists for tests as well as for an operator: until there was a way to produce
 * a token that verifies, the ALLOW branch of every gated effect had no host coverage at
 * all. The app-layer cases could press Read (which is not gated) but never Drive, so a
 * drive that silently did nothing, or one that flipped the row before the gate decided,
 * looked identical to a correct one.
 *
 * Usage: hb-token-mint <key.pem> <out.bin> [effects-hex] [minutes] [monotonic-seconds]
 *   effects default 0x200 (HB_EFFECT_GPIO_DRIVE), minutes default 60.
 *   With monotonic-seconds the token is a session cap and needs no clock; otherwise it
 *   is a wall window from now-60s to now+minutes.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "hb_token.h"
#include "hb_keys.h"
#include "hb_crypto.h"

static void put16(uint8_t *b, size_t at, uint16_t v) { b[at] = (uint8_t)(v & 0xff); b[at+1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *b, size_t at, uint32_t v) { for (int i=0;i<4;i++) b[at+i]=(uint8_t)((v>>(8*i))&0xff); }
static void put64(uint8_t *b, size_t at, long long v) { for (int i=0;i<8;i++) b[at+i]=(uint8_t)(((unsigned long long)v>>(8*i))&0xff); }

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "short read on %s\n", path); exit(2); }
    buf[n] = 0; fclose(f);
    return buf;
}

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <key.pem> <out.bin> [effects-hex] [minutes] [monotonic-seconds]\n", argv[0]);
        return 2;
    }
    const uint32_t effects = argc > 3 ? (uint32_t)strtoul(argv[3], NULL, 16) : (1u << HB_EFFECT_GPIO_DRIVE);
    const long minutes = argc > 4 ? strtol(argv[4], NULL, 10) : 60;
    const long mono = argc > 5 ? strtol(argv[5], NULL, 10) : 0;
    const long long now = (long long)time(NULL);

    /* The device refuses a window longer than HB_TOKEN_MAX_WINDOW_S, so the minter refuses to make one: an
     * operator should learn the ceiling here, with the number, rather than on a device that prints
     * "authorised by token" and then refuses every effect. A minter that can produce a token the device
     * will never accept produces evidence of nothing. The window is now-60s to now+minutes, so the ceiling
     * on minutes is one minute below HB_TOKEN_MAX_WINDOW_S / 60. */
    if (!mono && (minutes < 1 || minutes > (HB_TOKEN_MAX_WINDOW_S - 60) / 60)) {
        fprintf(stderr, "%s: minutes must be 1..%d for a wall token; the device refuses a longer window "
                        "(HB_TOKEN_MAX_WINDOW_S is %d seconds)\n",
                argv[0], (HB_TOKEN_MAX_WINDOW_S - 60) / 60, HB_TOKEN_MAX_WINDOW_S);
        return 2;
    }

    uint8_t b[HB_TOKEN_MAX_LEN];
    memset(b, 0, sizeof b);
    memcpy(b, HB_TOKEN_MAGIC, 4);
    b[4] = HB_TOKEN_VERSION;
    b[5] = mono ? HB_TOKEN_FLAG_MONOTONIC_ONLY : 0u;
    put16(b, 6, HB_TOKEN_BODY_LEN);
    for (int i = 0; i < 8; i++) b[8+i] = (uint8_t)(now >> (8*i));   // token id: the mint second
    snprintf((char *)b + 16, 25, "harness operator");
    snprintf((char *)b + 40, 25, "harness scope");
    snprintf((char *)b + 64, 21, "192.0.2.0/24");
    snprintf((char *)b + 84, 17, "HARNESS");
    put32(b, 100, effects);
    // A monotonic-only token carries no wall window at all (both instants zero) and
    // must carry a session cap; a wall-window token carries a window and may also
    // carry a cap. hb_token_verify refuses either mode half-filled.
    put64(b, 104, mono ? 0 : now - 60);
    put64(b, 112, mono ? 0 : now + minutes * 60);
    put32(b, 120, mono ? (uint32_t)mono : 0u);
    put32(b, 124, HB_KEY_MANIFEST_DEV);

    char *key = slurp(argv[1]);
    uint8_t sig[HB_TOKEN_MAX_SIG];
    size_t sl = sizeof sig;
    const hb_result_t r = hb_crypto_sign(b, HB_TOKEN_HDR_LEN, key, sig, &sl);
    free(key);
    if (r != HB_OK) { fprintf(stderr, "signing failed (%d)\n", (int)r); return 1; }
    put16(b, 128, (uint16_t)sl);
    memcpy(b + 130, sig, sl);

    const size_t len = HB_TOKEN_HDR_LEN + 2 + sl;
    FILE *f = fopen(argv[2], "wb");
    if (!f) { perror(argv[2]); return 1; }
    if (fwrite(b, 1, len, f) != len) { perror("write"); fclose(f); return 1; }
    fclose(f);
    printf("token written: %s, %zu bytes, effects 0x%08x, sig %zu bytes, %s\n",
           argv[2], len, effects, sl, mono ? "session cap" : "wall window");
    return 0;
}
