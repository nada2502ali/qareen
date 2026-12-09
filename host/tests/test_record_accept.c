// deps: ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal.c
// libs: mbedcrypto
// defines: -DHB_SEAL_TEST_KEY
/* D137: the reader decides from the bytes, and a plaintext record is refused by name.
 *
 * The three plants this suite exists for are the three ways a reader stops checking: it accepts a plaintext record
 * because the writer no longer produces one, it accepts a payload that changed, and it accepts a record under the
 * wrong key. Each is a named check here so each can be made to fail on purpose.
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

static const char PLAINTEXT[] = "{\"file\":\"cap.bin\",\"len\":12,\"sha\":\"00\"}";
static const uint8_t BODY[] = "{\"effect\":\"lock_set\",\"unit\":\"QR-000000000001\"}";

int main(void)
{
    uint8_t rec[512], body[512];
    size_t body_len = 0;
    uint32_t key_id = 0;

    /* 1. The bytes decide, and each kind is named. */
    check("a plaintext body is named as plaintext",
          hb_record_kind((const uint8_t *)PLAINTEXT, sizeof PLAINTEXT) == HB_RECORD_KIND_PLAINTEXT);
    check("and leading whitespace does not hide it",
          hb_record_kind((const uint8_t *)"  \n{\"a\":1}", 9) == HB_RECORD_KIND_PLAINTEXT);
    check("a bare word is not a record",
          hb_record_kind((const uint8_t *)"hello", 5) == HB_RECORD_KIND_UNKNOWN);
    check("nothing at all is not a record", hb_record_kind(NULL, 0) == HB_RECORD_KIND_UNKNOWN);

    hb_record_result_t r = hb_record_seal(1, BODY, sizeof BODY, rec, sizeof rec);
    check("a sealed record is named as sealed", r == HB_RECORD_OK &&
          hb_record_kind(rec, hb_record_size(sizeof BODY)) == HB_RECORD_KIND_SEALED);

    /* 2. The reader refuses a plaintext record by name, and hands back no body. */
    r = hb_record_accept((const uint8_t *)PLAINTEXT, sizeof PLAINTEXT, body, sizeof body, &body_len, &key_id);
    check("a plaintext record is refused", r == HB_RECORD_ERR_PLAINTEXT);
    check("and it is named as plaintext",
          strcmp(hb_record_result_name(r), "a plaintext record, which nothing vouches for") == 0);
    check("a plaintext record yields no body", body_len == 0);

    /* 3. A sealed record opens through the same entry point. */
    r = hb_record_accept(rec, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
    check("a sealed record opens", r == HB_RECORD_OK);
    check("and the body comes back byte for byte", body_len == sizeof BODY && memcmp(body, BODY, sizeof BODY) == 0);

    /* 4. Plant target: a payload that changed is refused with the tag. */
    {
        uint8_t t[512];
        memcpy(t, rec, hb_record_size(sizeof BODY));
        t[HB_RECORD_HEADER_LEN + 48 + 12 + 2] ^= 0x01;
        r = hb_record_accept(t, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
        check("a changed payload is refused", r == HB_RECORD_ERR_SEAL);
        check("and the container names the tag", strcmp(hb_record_seal_reason(),
              "the tag failed: the payload or an authenticated header field was changed") == 0);
    }

    /* 5. Plant target: a record under a key this build does not hold is refused, not opened. */
    {
        uint8_t t[512];
        memcpy(t, rec, hb_record_size(sizeof BODY));
        t[HB_RECORD_HEADER_LEN + 8] = 9;   /* the container's key id, inside the tag */
        r = hb_record_accept(t, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
        check("a record under an unknown key id is refused", r == HB_RECORD_ERR_SEAL);
        check("and it is named as no key for that id", strcmp(hb_record_seal_reason(),
              "no key for that id on this device") == 0);
    }

    /* 5b. The realistic attack: change the payload AND rewrite the digest to match it, in both places a reader looks.
     *     The digest is not keyed, so an attacker can always recompute it - the tag is the only thing they cannot
     *     forge, and this is the case that proves the tag is doing the work rather than the digest standing in for it. */
    {
        uint8_t t[512];
        const size_t body_at = HB_RECORD_HEADER_LEN + 48 + 12;
        memcpy(t, rec, hb_record_size(sizeof BODY));
        t[body_at + 2] ^= 0x01;
        uint8_t forged[32];
        const int hashed = mbedtls_sha256(t + body_at, sizeof BODY, forged, 0) == 0;
        check("the attacker can recompute the digest", hashed);
        memcpy(t + 12, forged, 32);                                   /* the record header's digest */
        memcpy(t + HB_RECORD_HEADER_LEN + 16, forged, 32);            /* the container header's digest */
        r = hb_record_accept(t, hb_record_size(sizeof BODY), body, sizeof body, &body_len, &key_id);
        check("a payload changed with its digest rewritten is refused", r == HB_RECORD_ERR_SEAL);
        check("and it is refused on the tag, not on the digest", strcmp(hb_record_seal_reason(),
              "the tag failed: the payload or an authenticated header field was changed") == 0);
        check("and no body comes back", body_len == 0);
    }

    /* 6. Something that is neither is refused as not a record. */
    {
        r = hb_record_accept((const uint8_t *)"hello", 5, body, sizeof body, &body_len, &key_id);
        check("bytes that are not a record are refused", r == HB_RECORD_ERR_MAGIC);
    }

    printf("test_record_accept: %d passed, %d failed\n", checks - failures, failures);
    return failures ? 1 : 0;
}
