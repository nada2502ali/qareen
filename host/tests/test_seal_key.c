// deps: ../../components/qareen/src/core/hb_seal.c ../../components/qareen/src/core/hb_record.c ../../components/qareen/src/core/hb_seal_key_names.c
// libs: mbedcrypto
/* The key source, proved without an eFuse.
 *
 * The device read lives in hb_efuse_key.c, which a host cannot run. This suite defines hb_seal_key_read itself - the
 * same function the device file defines - and answers it on purpose, so the mapping from a key refusal to a container
 * refusal is asserted rather than assumed. What a board alone can prove was written up outside this repository, in the
 * eFuse key study: that this chip carries the purpose, that a provisioned part reads back what was burned, and that a
 * read-protected block fails the way the header says. That study is not kept in the tree, so it is a note about where
 * the numbers came from and not evidence anyone can open. The predicate that refuses an all-zero block is host code and
 * is asserted here directly.
 */
#include <stdio.h>
#include <string.h>
#include "../../components/qareen/src/core/hb_seal.h"
#include "../../components/qareen/src/core/hb_record.h"
#include "../../components/qareen/interfaces/hb_seal_key.h"

static int failures, checks;

static void check(const char *what, int ok)
{
    checks++;
    if (!ok) { failures++; printf("FAIL %s\n", what); }
}

/* The stub the container and the record layer call in place of the eFuse. */
static hb_seal_key_result_t s_answer = HB_SEAL_KEY_UNPROVISIONED;
static uint8_t s_key[HB_SEAL_KEY_BYTES];
static int s_reads;

hb_seal_key_result_t hb_seal_key_read(uint32_t key_id, uint8_t out[HB_SEAL_KEY_BYTES])
{
    s_reads++;
    if (key_id != HB_SEAL_KEY_ID) return HB_SEAL_KEY_UNPROVISIONED;
    if (s_answer != HB_SEAL_KEY_OK) return s_answer;
    memcpy(out, s_key, HB_SEAL_KEY_BYTES);
    return HB_SEAL_KEY_OK;
}

static void key_a(void)
{
    for (size_t i = 0; i < HB_SEAL_KEY_BYTES; i++) s_key[i] = (uint8_t)(0x30 + i);
    s_answer = HB_SEAL_KEY_OK;
}
static void key_b(void)
{
    for (size_t i = 0; i < HB_SEAL_KEY_BYTES; i++) s_key[i] = (uint8_t)(0x90 + i);
    s_answer = HB_SEAL_KEY_OK;
}

static const uint8_t BODY[] = "{\"effect\":\"lock_set\",\"unit\":\"QR-000000000001\"}";

int main(void)
{
    uint8_t sealed[512], plain[512], back[512];
    size_t plain_len = 0, back_len = 0;
    uint32_t key_id = 0;

    /* 1. An unprovisioned device seals nothing, and says which kind of nothing. */
    s_answer = HB_SEAL_KEY_UNPROVISIONED;
    s_reads = 0;
    hb_seal_result_t r = hb_seal(1, BODY, sizeof BODY, sealed, sizeof sealed);
    check("an unprovisioned key seals nothing", r == HB_SEAL_ERR_KEY);
    check("and the key source was asked", s_reads == 1);
    check("the refusal is named as unprovisioned",
          strcmp(hb_seal_key_result_name(HB_SEAL_KEY_UNPROVISIONED),
                 "no HMAC key block carries that purpose on this device") == 0);

    /* 2. A read-protected block is a different refusal with its own sentence. */
    s_answer = HB_SEAL_KEY_READ_PROTECTED;
    r = hb_seal(1, BODY, sizeof BODY, sealed, sizeof sealed);
    check("a read-protected key seals nothing", r == HB_SEAL_ERR_KEY);
    check("and it is named as read-protected, not as unprovisioned",
          strcmp(hb_seal_key_result_name(HB_SEAL_KEY_READ_PROTECTED),
                 "the HMAC key block is read-protected on this device") == 0 &&
          strcmp(hb_seal_key_result_name(HB_SEAL_KEY_READ_PROTECTED),
                 hb_seal_key_result_name(HB_SEAL_KEY_UNPROVISIONED)) != 0);

    /* 3. The all-zero predicate: a block of zeros is not a key. */
    {
        uint8_t zeros[HB_SEAL_KEY_BYTES];
        memset(zeros, 0, sizeof zeros);
        check("an all-zero key is refused by the predicate", hb_seal_key_all_zero(zeros, sizeof zeros));
        key_a();
        check("and a key with one bit set is not", !hb_seal_key_all_zero(s_key, sizeof s_key));
        check("no bytes at all is not a key either", hb_seal_key_all_zero(NULL, 0));
    }

    /* 4. A key seals and opens. */
    key_a();
    r = hb_seal(1, BODY, sizeof BODY, sealed, sizeof sealed);
    check("a provisioned key seals", r == HB_SEAL_OK);
    r = hb_seal_open(sealed, hb_seal_size(sizeof BODY), plain, sizeof plain, &plain_len, &key_id);
    check("and opens with the same key", r == HB_SEAL_OK && plain_len == sizeof BODY &&
          memcmp(plain, BODY, sizeof BODY) == 0);

    /* 5. The plant the parent asked for: change the key and the existing record stops opening, with the container's
     *    own reason rather than a generic failure. */
    {
        uint8_t record[512];
        hb_record_result_t rr = hb_record_seal(1, BODY, sizeof BODY, record, sizeof record);
        check("a record seals under the first key", rr == HB_RECORD_OK);
        key_b();
        rr = hb_record_open(record, hb_record_size(sizeof BODY), back, sizeof back, &back_len, &key_id);
        check("the same record does not open under a different key", rr == HB_RECORD_ERR_SEAL);
        check("and the reason is the container's tag failure",
              strcmp(hb_record_seal_reason(),
                     "the tag failed: the payload or an authenticated header field was changed") == 0);
        check("a failed open leaves no body behind", back_len == 0);
        key_a();
        rr = hb_record_open(record, hb_record_size(sizeof BODY), back, sizeof back, &back_len, &key_id);
        check("and it opens again under the key that wrote it", rr == HB_RECORD_OK && back_len == sizeof BODY);
    }

    printf("test_seal_key: %d passed, %d failed\n", checks - failures, failures);
    return failures ? 1 : 0;
}
