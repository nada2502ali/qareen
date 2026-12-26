#include "hb_record.h"
#include <string.h>
#include "mbedtls/sha256.h"
#include "hb_seal.h"

static hb_seal_result_t s_last_seal;

const char *hb_record_result_name(hb_record_result_t r)
{
    switch (r) {
    case HB_RECORD_OK: return "the record is sealed";
    case HB_RECORD_ERR_MAGIC: return "not a sealed record";
    case HB_RECORD_ERR_VERSION: return "a record format this build does not read";
    case HB_RECORD_ERR_LENGTH: return "the record's lengths and the bytes present disagree";
    case HB_RECORD_ERR_DIGEST: return "the record header's digest and the body disagree";
    case HB_RECORD_ERR_SEAL: return "the container refused the body";
    case HB_RECORD_ERR_PLAINTEXT: return "a plaintext record, which nothing vouches for";
    }
    return "unknown";
}

const char *hb_record_kind_name(hb_record_kind_t k)
{
    switch (k) {
    case HB_RECORD_KIND_SEALED: return "a sealed record";
    case HB_RECORD_KIND_PLAINTEXT: return "a plaintext record";
    case HB_RECORD_KIND_UNKNOWN: return "not a record";
    }
    return "unknown";
}

hb_record_kind_t hb_record_kind(const uint8_t *bytes, size_t len)
{
    if (!bytes || !len) return HB_RECORD_KIND_UNKNOWN;
    if (len >= 4 && memcmp(bytes, HB_RECORD_MAGIC, 4) == 0) return HB_RECORD_KIND_SEALED;
    size_t i = 0;
    while (i < len && (bytes[i] == ' ' || bytes[i] == '\t' || bytes[i] == '\r' || bytes[i] == '\n')) i++;
    if (i < len && (bytes[i] == '{' || bytes[i] == '[')) return HB_RECORD_KIND_PLAINTEXT;
    return HB_RECORD_KIND_UNKNOWN;
}

/* Q652 part 3: a record nothing sealed is still a record when it says so in its own bytes. The rule is "this record
 * says what it is", not "this file is JSON": the fragment is the one meta_format() writes, and a plaintext body without
 * it is refused by name exactly as before. Nothing here vouches for the bytes - the caller gets the kind with them and
 * every surface says NOT SEALED - and a plaintext record can never be mistaken for a sealed one, because the sealed
 * kind is decided by the magic and not by this field. */
static bool says_unsealed(const uint8_t *b, size_t n)
{
    static const char frag[] = "\"seal\":\"none\"";
    const size_t fl = sizeof frag - 1;
    if (!b || n < fl) return false;
    for (size_t i = 0; i + fl <= n; i++) if (memcmp(b + i, frag, fl) == 0) return true;
    return false;
}

hb_record_result_t hb_record_accept(const uint8_t *bytes, size_t len, uint8_t *body, size_t body_cap,
                                    size_t *body_len, uint32_t *key_id_out)
{
    switch (hb_record_kind(bytes, len)) {
    case HB_RECORD_KIND_SEALED: return hb_record_open(bytes, len, body, body_cap, body_len, key_id_out);
    case HB_RECORD_KIND_PLAINTEXT:
        if (!says_unsealed(bytes, len) || !body || body_cap < len) {
            if (body_len) *body_len = 0;
            return HB_RECORD_ERR_PLAINTEXT;
        }
        memcpy(body, bytes, len);
        if (body_len) *body_len = len;
        if (key_id_out) *key_id_out = 0;   /* no key id: nothing was sealed */
        return HB_RECORD_OK;
    case HB_RECORD_KIND_UNKNOWN: break;
    }
    if (body_len) *body_len = 0;
    return HB_RECORD_ERR_MAGIC;
}

const char *hb_record_seal_reason(void) { return hb_seal_result_name(s_last_seal); }

size_t hb_record_size(size_t body_len) { return HB_RECORD_HEADER_LEN + hb_seal_size(body_len); }
size_t hb_record_body_size(size_t record_len)
{
    return record_len > HB_RECORD_HEADER_LEN ? hb_seal_plain_size(record_len - HB_RECORD_HEADER_LEN) : 0;
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}
static uint32_t get_u32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

hb_record_result_t hb_record_seal(uint32_t key_id, const uint8_t *body, size_t len, uint8_t *out, size_t out_cap)
{
    if (!out || (!body && len)) return HB_RECORD_ERR_LENGTH;
    if (out_cap < hb_record_size(len)) return HB_RECORD_ERR_LENGTH;
    memcpy(out, HB_RECORD_MAGIC, 4);
    out[4] = (uint8_t)HB_RECORD_VERSION;
    out[5] = out[6] = out[7] = 0;
    put_u32(out + 8, (uint32_t)len);
    if (mbedtls_sha256(body, len, out + 12, 0) != 0) { memset(out, 0, 4); return HB_RECORD_ERR_DIGEST; }

    const uint8_t *c = out + HB_RECORD_HEADER_LEN;
    const hb_seal_result_t s = hb_seal(key_id, body, len, out + HB_RECORD_HEADER_LEN,
                                       out_cap - HB_RECORD_HEADER_LEN);
    s_last_seal = s;
    if (s != HB_SEAL_OK) { memset(out, 0, 4); return HB_RECORD_ERR_SEAL; }

    /* D136: one number in two places. The container has just hashed the body it sealed; if that number is not the
     * one this header carries, the writer is wrong and the record is not emitted. */
    if (memcmp(out + 12, c + 16, HB_SEAL_DIGEST_LEN) != 0 || get_u32(c + 12) != (uint32_t)len) {
        memset(out, 0, 4);
        return HB_RECORD_ERR_DIGEST;
    }
    return HB_RECORD_OK;
}

hb_record_result_t hb_record_open(const uint8_t *record, size_t record_len, uint8_t *body, size_t body_cap,
                                  size_t *body_len, uint32_t *key_id_out)
{
    if (!record || !body || !body_len) return HB_RECORD_ERR_LENGTH;
    *body_len = 0;
    if (record_len < HB_RECORD_HEADER_LEN + HB_SEAL_HEADER_LEN + HB_SEAL_NONCE_LEN + HB_SEAL_TAG_LEN)
        return HB_RECORD_ERR_LENGTH;
    if (memcmp(record, HB_RECORD_MAGIC, 4) != 0) return HB_RECORD_ERR_MAGIC;
    /* D136: the version is decided here, before any crypto. An old record is refused by name, not parsed as this
     * one; a build that reads this format and a build that does not can both say what they met. */
    if (record[4] != (uint8_t)HB_RECORD_VERSION) return HB_RECORD_ERR_VERSION;

    const uint32_t len = get_u32(record + 8);
    const uint8_t *c = record + HB_RECORD_HEADER_LEN;
    const size_t clen = record_len - HB_RECORD_HEADER_LEN;
    if (hb_record_size(len) != record_len || get_u32(c + 12) != len) return HB_RECORD_ERR_LENGTH;
    if (body_cap < len) return HB_RECORD_ERR_LENGTH;

    size_t got = 0;
    const hb_seal_result_t s = hb_seal_open(c, clen, body, body_cap, &got, key_id_out);
    s_last_seal = s;
    if (s != HB_SEAL_OK) return HB_RECORD_ERR_SEAL;

    /* The tag passed, so the body is the one the container sealed; the header's digest must be that same number. A
     * record header digest that was changed is not authenticated and cannot be, so it is refused by name here
     * rather than reported as a good record. */
    uint8_t digest[HB_SEAL_DIGEST_LEN];
    if (mbedtls_sha256(body, got, digest, 0) != 0 || memcmp(digest, record + 12, HB_SEAL_DIGEST_LEN) != 0) {
        memset(body, 0, got);
        return HB_RECORD_ERR_DIGEST;
    }
    *body_len = got;
    return HB_RECORD_OK;
}
