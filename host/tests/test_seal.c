// deps: ../../components/qareen/src/core/hb_seal.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
/* D134: the sealed container, both directions and every way it must refuse.
 *
 * Each failure is asserted by name, not merely by "it failed": a tampered payload, a tampered header field and a
 * truncated file are three different events, and a container that reported all of them as one would hide which of
 * them a device actually hit. The digest and the key id are authenticated as AAD, so changing either fails the tag;
 * the magic and the length are structural and fail before any crypto runs.
 */
#include <stdio.h>
#include <string.h>
#include "../../components/qareen/src/core/hb_seal.h"

static int failures, checks;

static void check(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

static const uint8_t PLAIN[] = "the record this container holds, and a few bytes after it";

int main(void)
{
    uint8_t sealed[512], plain[512];
    size_t sealed_len = hb_seal_size(sizeof PLAIN), plain_len = 0;
    uint32_t key_id = 0;

    /* 1. Seal then open returns the plaintext, byte for byte. */
    hb_seal_result_t r = hb_seal(1, PLAIN, sizeof PLAIN, sealed, sizeof sealed);
    check("sealing succeeds", r == HB_SEAL_OK);
    check("the sealed size is the header, nonce, payload and tag", sealed_len == hb_seal_size(sizeof PLAIN));
    r = hb_seal_open(sealed, sealed_len, plain, sizeof plain, &plain_len, &key_id);
    check("opening succeeds", r == HB_SEAL_OK);
    check("the plaintext comes back byte for byte", plain_len == sizeof PLAIN && memcmp(plain, PLAIN, sizeof PLAIN) == 0);
    check("the key id comes back", key_id == 1);

    /* 2. A changed payload byte fails the tag. */
    {
        uint8_t t[512];
        memcpy(t, sealed, sealed_len);
        t[HB_SEAL_HEADER_LEN + HB_SEAL_NONCE_LEN + 3] ^= 0x01;
        memset(plain, 0xAA, sizeof plain);
        r = hb_seal_open(t, sealed_len, plain, sizeof plain, &plain_len, &key_id);
        check("a changed payload byte fails the tag", r == HB_SEAL_ERR_TAG);
        check("and it is reported as the tag, not as a digest", strcmp(hb_seal_result_name(r),
              "the tag failed: the payload or an authenticated header field was changed") == 0);
        check("a failed open leaves no plaintext behind", plain[0] == 0 && plain_len == 0);
    }

    /* 3. The header is authenticated: a changed digest fails the tag, because the digest is in the AAD. */
    {
        uint8_t t[512];
        memcpy(t, sealed, sealed_len);
        t[16] ^= 0x01;
        r = hb_seal_open(t, sealed_len, plain, sizeof plain, &plain_len, &key_id);
        check("a changed digest fails the tag", r == HB_SEAL_ERR_TAG);
    }

    /* 4. A changed key id is refused by name: no key for that id. */
    {
        uint8_t t[512];
        memcpy(t, sealed, sealed_len);
        t[11] = 9;      /* key id, low byte */
        r = hb_seal_open(t, sealed_len, plain, sizeof plain, &plain_len, &key_id);
        check("a changed key id is refused as an unknown key", r == HB_SEAL_ERR_KEY);
        check("and the refusal names the key", strcmp(hb_seal_result_name(r),
              "no key for that id on this device") == 0);
    }

    /* 5. A changed length is a structural failure, before any crypto, and says so. */
    {
        uint8_t t[512];
        memcpy(t, sealed, sealed_len);
        t[15] ^= 0x01;
        r = hb_seal_open(t, sealed_len, plain, sizeof plain, &plain_len, &key_id);
        check("a changed length fails as a length, not as a tag", r == HB_SEAL_ERR_LENGTH);
        check("and the length refusal names itself", strcmp(hb_seal_result_name(r),
              "the header's length and the bytes present disagree") == 0);
    }

    /* 6. Not a container at all, and a version this build does not read. */
    {
        uint8_t t[512];
        memcpy(t, sealed, sealed_len);
        t[0] ^= 0x01;
        r = hb_seal_open(t, sealed_len, plain, sizeof plain, &plain_len, &key_id);
        check("a changed magic fails as a magic", r == HB_SEAL_ERR_MAGIC);
        memcpy(t, sealed, sealed_len);
        t[4] = (uint8_t)(HB_SEAL_VERSION + 1);
        r = hb_seal_open(t, sealed_len, plain, sizeof plain, &plain_len, &key_id);
        check("a version this build does not read fails as a magic", r == HB_SEAL_ERR_MAGIC);
    }

    /* 7. Truncation, and a buffer too small for the plaintext. */
    r = hb_seal_open(sealed, sealed_len - 1, plain, sizeof plain, &plain_len, &key_id);
    check("a truncated container fails as a length", r == HB_SEAL_ERR_LENGTH);
    r = hb_seal_open(sealed, sealed_len, plain, sizeof PLAIN - 1, &plain_len, &key_id);
    check("a plaintext buffer too small fails as a length", r == HB_SEAL_ERR_LENGTH);

    /* 8. Sealing into a buffer that cannot hold the container is refused rather than written short. */
    {
        uint8_t small[64];
        r = hb_seal(1, PLAIN, sizeof PLAIN, small, sizeof small);
        check("sealing into a short buffer fails as a length", r == HB_SEAL_ERR_LENGTH);
    }

    /* 9. A key id with no key cannot seal either: the container is never written under a key the device lacks. */
    {
        uint8_t out[512];
        r = hb_seal(9, PLAIN, sizeof PLAIN, out, sizeof out);
        check("sealing under an unknown key id is refused", r == HB_SEAL_ERR_KEY);
    }

    /* 10. Two seals of the same plaintext differ: the nonce is fresh each time. */
    {
        uint8_t a[512], b[512];
        check("a first seal succeeds", hb_seal(1, PLAIN, sizeof PLAIN, a, sizeof a) == HB_SEAL_OK);
        check("a second seal succeeds", hb_seal(1, PLAIN, sizeof PLAIN, b, sizeof b) == HB_SEAL_OK);
        check("two seals of the same plaintext differ", memcmp(a, b, hb_seal_size(sizeof PLAIN)) != 0);
    }

    printf("test_seal: %d passed, %d failed\n", checks - failures, failures);
    return failures != 0;
}
