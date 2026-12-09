// deps: ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
/* D136: the sealed record, and the two things that make it a compatibility surface rather than a guess.
 *
 * The digest in the record header and the digest in the container header are the same number: the writer refuses a
 * record where they differ, and this suite reads both places and compares them rather than trusting the writer's
 * word. An unknown version is refused by name before any crypto runs, so a record from a build this one does not
 * know is refused and never parsed as this one.
 */
#include <stdio.h>
#include <string.h>
#include "../../components/qareen/src/core/hb_record.h"
#include "mbedtls/sha256.h"

static int failures, checks;

static void check(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

static const uint8_t BODY[] = "{\"effect\":\"lock_set\",\"unit\":\"QR-000000000001\",\"case\":\"c1\"}";

int main(void)
{
    uint8_t rec[512], body[512];
    size_t body_len = 0;
    uint32_t key_id = 0;

    /* 1. Both directions: seal then open returns the body byte for byte. */
    hb_record_result_t r = hb_record_seal(1, BODY, sizeof BODY, rec, sizeof rec);
    check("sealing a record succeeds", r == HB_RECORD_OK);
    check("the record is the header plus the container", hb_record_size(sizeof BODY) == HB_RECORD_HEADER_LEN + 48 + 12 + sizeof BODY + 16);
    check("the body length a record holds is the one it was given", hb_record_body_size(hb_record_size(sizeof BODY)) == sizeof BODY);
    r = hb_record_open(rec, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
    check("opening the record succeeds", r == HB_RECORD_OK);
    check("the body comes back byte for byte", body_len == sizeof BODY && memcmp(body, BODY, sizeof BODY) == 0);
    check("the key id comes back", key_id == 1);

    /* 2. One number in two places: the record header's digest is the container header's digest. */
    {
        const uint8_t *container = rec + HB_RECORD_HEADER_LEN;
        check("the record header's digest is the container header's digest",
              memcmp(rec + 12, container + 16, 32) == 0);
        uint8_t want[32];
        const int hashed = mbedtls_sha256(BODY, sizeof BODY, want, 0) == 0;
        check("and that number is the body's SHA-256", hashed && memcmp(rec + 12, want, 32) == 0);
    }

    /* 3. An unknown version is refused by name, before any crypto. */
    {
        uint8_t t[512];
        memcpy(t, rec, hb_record_size(sizeof BODY));
        t[4] = 2;
        r = hb_record_open(t, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
        check("a version this build does not read is refused", r == HB_RECORD_ERR_VERSION);
        check("and it is named as the version, not as a bad record",
              strcmp(hb_record_result_name(r), "a record format this build does not read") == 0);
        check("the version is decided before the key is used", body_len == 0);
    }

    /* 4. Something that is not a record is refused by name. */
    {
        uint8_t t[512];
        memcpy(t, rec, hb_record_size(sizeof BODY));
        t[0] = 'X';
        r = hb_record_open(t, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
        check("a bad magic is refused", r == HB_RECORD_ERR_MAGIC);
    }

    /* 5. A length the record does not have is refused before any crypto. */
    {
        r = hb_record_open(rec, hb_record_size(sizeof BODY) - 1, body, sizeof body, &body_len, &key_id);
        check("a truncated record is refused as a length", r == HB_RECORD_ERR_LENGTH);
    }

    /* 6. A changed body byte is the container's tag failure, reported with the container's own reason. */
    {
        uint8_t t[512];
        memcpy(t, rec, hb_record_size(sizeof BODY));
        t[HB_RECORD_HEADER_LEN + 48 + 12 + 3] ^= 0x01;
        r = hb_record_open(t, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
        check("a changed body byte is refused", r == HB_RECORD_ERR_SEAL);
        check("and the container's own reason is available",
              strcmp(hb_record_seal_reason(), "the tag failed: the payload or an authenticated header field was changed") == 0);
        check("a failed open leaves no body behind", body_len == 0);
    }

    /* 7. A changed record-header digest is refused by name rather than reported as a good record. */
    {
        uint8_t t[512];
        memcpy(t, rec, hb_record_size(sizeof BODY));
        t[12] ^= 0x01;
        r = hb_record_open(t, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
        check("a changed record digest is refused as a digest", r == HB_RECORD_ERR_DIGEST);
    }

    /* 8. A writer that is given no room does not emit a record at all. */
    {
        uint8_t t[64];
        memset(t, 0xAA, sizeof t);
        r = hb_record_seal(1, BODY, sizeof BODY, t, sizeof t);
        check("a buffer too small for the record is refused", r == HB_RECORD_ERR_LENGTH);
    }

    printf("test_record: %d passed, %d failed\n", checks - failures, failures);
    return failures ? 1 : 0;
}
