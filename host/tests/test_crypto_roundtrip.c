#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// deps: ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_log.c
// libs: mbedcrypto
// The signer and the verifier must agree, and until this suite existed nothing checked that they do: the fixture's
// signature was the first one ever made for this device, and it failed verification - which is exactly the class of
// defect a fixture finds only if something asks the question directly.
//
// The key below is a TEST KEY, generated for this suite and used for nothing else. It is in the file, in this comment,
// and its name says so, because a key that looks like a real one is a footgun for whoever ships firmware later.
#include <stdio.h>
#include <string.h>
#include "hb_crypto.h"
#include "hb_types.h"

/* hb_log.c takes a mutex; the suite needs the four calls it makes and nothing else, and pulling the render harness's
 * whole stub set in would drag lvgl into a crypto test. */
typedef void *SemaphoreHandle_t;
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return (SemaphoreHandle_t)1; }
int xSemaphoreTake(SemaphoreHandle_t s, unsigned t) { (void)s; (void)t; return 1; }
int xSemaphoreGive(SemaphoreHandle_t s) { (void)s; return 1; }

/* The rest of what hb_log.c asks the platform for, answered flat: this suite is about the crypto agreeing with itself,
 * and a log that writes nowhere is the right log for it. */
hb_result_t hb_config_set_i32(const char *k, int32_t v) { (void)k; (void)v; return HB_OK; }
hb_result_t hb_config_get_i32(const char *k, int32_t *out, int32_t d) { (void)k; if (out) *out = d; return HB_OK; }
uint64_t hb_hal_storage_usage(void) { return 0; }
const char *hb_hal_storage_root(void) { return "/tmp/hb-crypto-roundtrip-card"; }

static int s_fail;

/* Q764: the key is the one the tree already carries and that test_crypto signs with, read from the fixtures
 * directory rather than typed into this file. The first version embedded a PEM by hand and the signer refused it, and
 * because hb_crypto_sign answered one code for "the key will not parse" and "the signature will not be made" there was
 * no way to tell which. Reading the file removes the transcription; the public half is the development key the build
 * carries, which is the pair test_crypto already proves agrees. */
#include "hb_keys.h"

static char s_priv[2048];
static const char *TEST_KEY_PRIVATE = s_priv;

static const char *TEST_KEY_PUBLIC = HB_KEY_MANIFEST_DEV_PEM;

#define TEST_KEY_ID 1u

static const char *test_key_source(uint32_t *key_id)
{
    if (key_id) *key_id = TEST_KEY_ID;
    return TEST_KEY_PUBLIC;
}

int main(void)
{
    {
        /* The suite runs from host/render, so the fixtures are "../tests/fixtures" (what test_crypto uses);
         * the tree-relative path is tried second so the same binary works from either directory. */
        const char *dir = getenv("HB_FIXTURES");
        char path[512];
        FILE *f = NULL;
        if (dir && dir[0]) {
            snprintf(path, sizeof path, "%s/test-only-manifest-signing.key.pem", dir);
            f = fopen(path, "rb");
        }
        if (f == NULL) {
            snprintf(path, sizeof path, "../tests/fixtures/test-only-manifest-signing.key.pem");
            f = fopen(path, "rb");
        }
        if (f == NULL) {
            snprintf(path, sizeof path, "host/tests/fixtures/test-only-manifest-signing.key.pem");
            f = fopen(path, "rb");
        }
        size_t n = f ? fread(s_priv, 1, sizeof s_priv - 1, f) : 0;
        if (f) fclose(f);
        if (n == 0) {
            printf("FAIL could not read %s: the suite will not invent a key\n", path);
            printf("test_crypto_roundtrip: 1 failed\n");
            return 1;
        }
        s_priv[n] = 0;
    }
    const char *msg = "a manifest, in bytes, signed once and verified once";
    const size_t len = strlen(msg);
    uint8_t sig[128];
    /* mbedtls_pk_sign reads *siglen as the size of the buffer it is given, so it is the capacity on the way in and
     * the length on the way out. Starting at 0 told the signer it had nowhere to write, and the signer said so as
     * "the signature could not be made" - which is the code doing its job, on a bug in this file. */
    size_t siglen = sizeof sig;

    hb_crypto_set_key_source(test_key_source);

    const hb_result_t sr = hb_crypto_sign(msg, len, TEST_KEY_PRIVATE, sig, &siglen);
    if (sr != HB_OK) {
        printf("FAIL the signer refused its own test key: %s\n", hb_crypto_strerror(sr));
        printf("test_crypto_roundtrip: 1 failed\n");
        return 1;
    }
    printf("ok   signed: %zu bytes\n", siglen);

    const hb_result_t vr = hb_crypto_verify_msg(msg, len, sig, siglen, TEST_KEY_ID);
    if (vr != HB_OK) {
        printf("FAIL the verifier refused a signature the signer just made: %s - the two halves of the crypto disagree, "
               "and that is the defect this suite exists for\n", hb_crypto_strerror(vr));
        s_fail++;
    } else {
        printf("ok   the signature verifies\n");
    }

    /* The control: a changed message must not verify. Without it a verifier that answers yes to everything passes. */
    const char *other = "a manifest, in bytes, signed once and verified twice";
    if (hb_crypto_verify_msg(other, strlen(other), sig, siglen, TEST_KEY_ID) == HB_OK) {
        printf("FAIL the verifier accepted a signature over a different message\n");
        s_fail++;
    } else {
        printf("ok   a different message does not verify\n");
    }

    /* And a key id the store does not hold is a missing key, not a bad signature. */
    if (hb_crypto_verify_msg(msg, len, sig, siglen, 99u) != HB_ERR_MANIFEST_KEY) {
        printf("FAIL an unknown key id did not read as a missing key\n");
        s_fail++;
    } else {
        printf("ok   an unknown key id reads as a missing key\n");
    }

    printf("test_crypto_roundtrip: %d failed\n", s_fail);
    return s_fail ? 1 : 0;
}
