/* Fresh-signing test: the signature length a key produces is a range, not a constant.
 *
 * Why it exists: Q97's guard demanded exactly 72 bytes for the manifest key, and the key
 * signs to 70, 71 or 72 depending on the nonce it draws. 32 of 40 signatures with the
 * repo's own fixture key were refused as forgeries, non-deterministically. A test that
 * pins one signing's length cannot see that - it has to sign fresh, many times, and
 * assert that whatever came out is accepted.
 *
 * Built and run by host/tests/Makefile's `crypto` target, which links mbedcrypto.
 * Usage: test_signfresh <fixtures-dir>
 */
// deps: ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_manifest.c ../../components/qareen/src/core/hb_boottrust.c ../tests/stub_log.c
// libs: mbedcrypto
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hb_crypto.h"
#include "hb_keys.h"
#include "hb_boottrust.h"

static int checks, failures;

static void check(const char *what, bool ok)
{
    checks++;
    if (!ok) { failures++; printf("  FAIL %s\n", what); }
}

static char *read_file(const char *dir, const char *name)
{
    char path[600];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "short read\n"); exit(2); }
    buf[n] = 0;
    fclose(f);
    return buf;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : (getenv("HB_FIXTURES") ? getenv("HB_FIXTURES") : "../tests/fixtures");
    char *key = read_file(dir, "test-only-manifest-signing.key.pem");
    /* A distinct message each run: with MBEDTLS_ECDSA_DETERMINISTIC the nonce is derived
     * from key and hash, so re-signing one message 40 times would produce one length 40
     * times and pin a constant again. Varying the message is what varies (r, s). */
    char msg[64];
    memcpy(msg, "qareen fresh-signing test message, run 00", 42);
    const size_t max = hb_crypto_sig_len_for_key(HB_KEY_MANIFEST_DEV);
    check("the manifest key's maximum signature is 72 bytes", max == 72);

    int seen[128] = { 0 };
    int refused_verify = 0, refused_len = 0, distinct = 0;
    for (int i = 0; i < 40; i++) {
        uint8_t sig[128];
        size_t sl = sizeof sig;   // in: capacity; out: the length this nonce produced
        msg[40] = (char)('0' + i / 10);
        msg[41] = (char)('0' + i % 10);
        if (hb_crypto_sign(msg, 42, key, sig, &sl) != HB_OK) {
            failures++; printf("  FAIL signing run %d\n", i);
            continue;
        }
        seen[sl]++;
        if (!hb_boot_sig_len_ok(sl, max)) refused_len++;
        if (hb_crypto_verify_msg(msg, 42, sig, sl, HB_KEY_MANIFEST_DEV) != HB_OK)
            refused_verify++;
    }
    for (int i = 0; i < 128; i++) if (seen[i]) distinct++;

    printf("  signature lengths over 40 fresh signings:");
    for (int i = 0; i < 128; i++) if (seen[i]) printf(" %d x%d", i, seen[i]);
    printf("\n");

    check("every fresh signature is a length the key could produce", refused_len == 0);
    check("every fresh signature verifies", refused_verify == 0);
    /* The reason the loop exists: if a signing run always produced the same length, this
     * test would be pinning a constant again and Q97 would come back unnoticed. */
    check("the signer does not produce one fixed length", distinct >= 2);
    check("a length below the DER floor is refused",
          !hb_boot_sig_len_ok(HB_SIG_DER_MIN - 1, max));
    check("a length above the key's maximum is refused", !hb_boot_sig_len_ok(max + 1, max));

    free(key);
    printf("signfresh: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
